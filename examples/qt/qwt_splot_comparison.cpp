/**
 * @file qwt_splot_comparison.cpp
 * @brief Side-by-side comparison of Qwt and Splot rendering performance
 *
 * Shows streaming sinusoidal data with noise in two stacked widgets:
 * - Qwt (top) using OpenGL canvas
 * - Splot (bottom) using GPU-accelerated rendering
 *
 * Controls:
 * - UP/DOWN arrows: Adjust number of points by +/-100,000 (min 100,000)
 * - D key: Toggle decimation mode for Splot
 *
 * Build with: cmake -DSPLOT_WITH_QT=ON .. (requires Qwt installed)
 */

#include "splot/qsplot_widget.h"

#include "splot/color.h"
#include "splot/line_renderer.h"
#include "splot/m4_decimation.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_axis.h"
#include "splot/plot_grid.h"
#include "splot/plot_series_data.h"
#include "splot/text_renderer.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QLabel>
#include <QMainWindow>
#include <QSurfaceFormat>
#include <QTimer>
#include <QVBoxLayout>

// Qwt includes
#include <qwt_plot.h>
#include <qwt_plot_canvas.h>
#include <qwt_plot_curve.h>
#include <qwt_plot_glcanvas.h>

#include "sokol_gfx.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

namespace {

// Command-line options
bool g_verbose = false;
size_t g_initial_points = 100000;

// Decimation mode enum
enum class DecimationMode { M4, ON_THE_FLY, OFF };
DecimationMode g_decimation_mode = DecimationMode::M4;

// Primary data store (streaming push/pop)
splot::VectorSeriesData series_data;

// Contiguous buffers for Qwt (which requires double* arrays)
std::vector<double> x_qwt;
std::vector<double> y_qwt;

// Reusable float buffers for M4 decimation
std::vector<float> x_float_data;
std::vector<float> y_float_data;

// Streaming config: points pushed per frame (= x spacing * scroll speed)
// With x_step=1/1000 and scroll=0.1, we get 100 new points/frame
constexpr double X_STEP = 1.0 / 1000.0;
constexpr double SCROLL_SPEED = 0.1;
constexpr size_t POINTS_PER_FRAME = static_cast<size_t>(SCROLL_SPEED / X_STEP);  // 100

// Splot components
std::unique_ptr<splot::PlotAxis> left_axis;
std::unique_ptr<splot::PlotAxis> bottom_axis;
std::unique_ptr<splot::PlotGrid> grid;

// Line color matching both Qwt and Splot (blue)
constexpr float LINE_R = 0.2F;
constexpr float LINE_G = 0.6F;
constexpr float LINE_B = 0.9F;
constexpr float LINE_WIDTH = 2.0F;

// LineRenderer has MAX_SEGMENTS = 150000, batch before hitting limit
constexpr size_t BATCH_SIZE = 140000;

// Convert pixel to NDC
float pixelToNdcX(float px, int width) {
  return (px / static_cast<float>(width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py, int height) {
  return 1.0F - (py / static_cast<float>(height)) * 2.0F;
}

void renderSplotCurveBatched(const splot::PlotSeriesData& data, const splot::Color& color,
                             float line_width, splot::PlotArea& area, splot::LineRenderer& lines,
                             int canvas_width, int canvas_height) {
  size_t count = data.size();
  if (count < 2) {
    return;
  }

  size_t segments_in_batch = 0;
  splot::Point2D prev = data.sample(0);

  for (size_t i = 1; i < count; ++i) {
    splot::Point2D cur = data.sample(i);
    auto px0 = static_cast<float>(area.dataToPixelX(prev.x));
    auto py0 = static_cast<float>(area.dataToPixelY(prev.y));
    auto px1 = static_cast<float>(area.dataToPixelX(cur.x));
    auto py1 = static_cast<float>(area.dataToPixelY(cur.y));

    lines.addSegment(pixelToNdcX(px0, canvas_width), pixelToNdcY(py0, canvas_height),
                     pixelToNdcX(px1, canvas_width), pixelToNdcY(py1, canvas_height), color,
                     line_width);

    prev = cur;
    ++segments_in_batch;

    // Flush batch before hitting LineRenderer's MAX_SEGMENTS limit
    if (segments_in_batch >= BATCH_SIZE) {
      lines.draw(canvas_width, canvas_height);
      lines.beginBatch();
      segments_in_batch = 0;
    }
  }
}

void renderSplotCurveM4(splot::PlotArea& area, splot::LineRenderer& lines, int canvas_width,
                        int canvas_height, const splot::Color& color, float line_width) {
  int plot_width = area.width();
  if (plot_width <= 0 || x_float_data.empty()) {
    return;
  }

  splot::RangeF x_range(static_cast<float>(area.xScaleMap().dataMin()),
                        static_cast<float>(area.xScaleMap().dataMax()));
  auto m4_lines =
      splot::computeM4Lines(x_float_data.data(), y_float_data.data(), x_float_data.size(),
                            static_cast<size_t>(plot_width), x_range);

  float prev_last_ndc_x = 0.0F;
  float prev_last_ndc_y = 0.0F;
  bool have_prev = false;

  for (const auto& line : m4_lines) {
    auto px_first = static_cast<float>(area.dataToPixelX(static_cast<double>(line.x_first)));
    auto py_first = static_cast<float>(area.dataToPixelY(static_cast<double>(line.first)));
    auto py_min = static_cast<float>(area.dataToPixelY(static_cast<double>(line.min)));
    auto py_max = static_cast<float>(area.dataToPixelY(static_cast<double>(line.max)));
    auto py_last = static_cast<float>(area.dataToPixelY(static_cast<double>(line.last)));

    float ndc_x_first = pixelToNdcX(px_first, canvas_width);
    float ndc_first = pixelToNdcY(py_first, canvas_height);
    float ndc_min = pixelToNdcY(py_min, canvas_height);
    float ndc_max = pixelToNdcY(py_max, canvas_height);
    float ndc_last = pixelToNdcY(py_last, canvas_height);

    // Connect to previous column
    if (have_prev) {
      lines.addSegment(prev_last_ndc_x, prev_last_ndc_y, ndc_x_first, ndc_first, color, line_width);
    }

    // Within-column path: first -> min -> max -> last
    if (ndc_first != ndc_min) {
      lines.addSegment(ndc_x_first, ndc_first, ndc_x_first, ndc_min, color, line_width);
    }
    if (ndc_min != ndc_max) {
      lines.addSegment(ndc_x_first, ndc_min, ndc_x_first, ndc_max, color, line_width);
    }
    if (ndc_max != ndc_last) {
      lines.addSegment(ndc_x_first, ndc_max, ndc_x_first, ndc_last, color, line_width);
    }

    auto px_last = static_cast<float>(area.dataToPixelX(static_cast<double>(line.x_last)));
    prev_last_ndc_x = pixelToNdcX(px_last, canvas_width);
    prev_last_ndc_y = ndc_last;
    have_prev = true;
  }
}

void renderSplotCurveOnTheFlyM4(const splot::PlotSeriesData& data, splot::PlotArea& area,
                                splot::LineRenderer& lines, int canvas_width, int canvas_height,
                                const splot::Color& color, float line_width) {
  int plot_width = area.width();
  size_t n = data.size();
  if (plot_width <= 0 || n == 0) {
    return;
  }

  // Visible data range
  double x_min = area.xScaleMap().dataMin();
  double x_max = area.xScaleMap().dataMax();
  if (x_min >= x_max) {
    return;
  }

  size_t pixel_count = static_cast<size_t>(plot_width);
  double col_width = (x_max - x_min) / static_cast<double>(pixel_count);

  // Binary search for first data point in visible range
  // (data is monotonic in x for streaming)
  size_t lo = 0;
  size_t hi = n;
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2;
    if (data.sample(mid).x < x_min) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  size_t start_idx = lo;

  // Single linear scan: compute M4 values per pixel column
  double prev_x_last = 0.0;
  double prev_last = 0.0;
  bool has_prev = false;

  size_t i = start_idx;
  for (size_t col = 0; col < pixel_count && i < n; ++col) {
    double col_x_min = x_min + static_cast<double>(col) * col_width;
    double col_x_max = col_x_min + col_width;

    // Skip columns with no data
    if (i >= n || data.sample(i).x >= col_x_max) {
      continue;
    }

    // First point in this column
    splot::Point2D pt = data.sample(i);
    double x_first = pt.x;
    double first = pt.y;
    double y_min_val = first;
    double y_max_val = first;
    double x_last_val = x_first;
    double last = first;

    ++i;

    // Scan remaining points in this column
    while (i < n) {
      pt = data.sample(i);
      if (pt.x >= col_x_max) {
        break;
      }
      if (pt.y < y_min_val) {
        y_min_val = pt.y;
      }
      if (pt.y > y_max_val) {
        y_max_val = pt.y;
      }
      x_last_val = pt.x;
      last = pt.y;
      ++i;
    }

    // Render M4 pattern for this column
    float ndc_x_first = pixelToNdcX(static_cast<float>(area.dataToPixelX(x_first)), canvas_width);
    float ndc_first = pixelToNdcY(static_cast<float>(area.dataToPixelY(first)), canvas_height);
    float ndc_min = pixelToNdcY(static_cast<float>(area.dataToPixelY(y_min_val)), canvas_height);
    float ndc_max = pixelToNdcY(static_cast<float>(area.dataToPixelY(y_max_val)), canvas_height);
    float ndc_last = pixelToNdcY(static_cast<float>(area.dataToPixelY(last)), canvas_height);

    // Inter-column connection: previous last -> current first
    if (has_prev) {
      float ndc_prev_x =
          pixelToNdcX(static_cast<float>(area.dataToPixelX(prev_x_last)), canvas_width);
      float ndc_prev_last =
          pixelToNdcY(static_cast<float>(area.dataToPixelY(prev_last)), canvas_height);
      lines.addSegment(ndc_prev_x, ndc_prev_last, ndc_x_first, ndc_first, color, line_width);
    }

    // Within-column path: first -> min -> max -> last
    if (ndc_first != ndc_min) {
      lines.addSegment(ndc_x_first, ndc_first, ndc_x_first, ndc_min, color, line_width);
    }
    if (ndc_min != ndc_max) {
      lines.addSegment(ndc_x_first, ndc_min, ndc_x_first, ndc_max, color, line_width);
    }
    if (ndc_max != ndc_last) {
      lines.addSegment(ndc_x_first, ndc_max, ndc_x_first, ndc_last, color, line_width);
    }

    prev_x_last = x_last_val;
    prev_last = last;
    has_prev = true;
  }
}

void renderSplot(splot::PlotArea& area, splot::LineRenderer& lines, splot::TextRenderer& text,
                 splot::MarkerRenderer& /*markers*/, int width, int height) {
  area.setCanvasSize(width, height);

  // Initialize axes and grid on first call
  if (!left_axis) {
    left_axis = std::make_unique<splot::PlotAxis>(splot::AxisPosition::LEFT, &area.yScaleMap());
    bottom_axis = std::make_unique<splot::PlotAxis>(splot::AxisPosition::BOTTOM, &area.xScaleMap());
    grid = std::make_unique<splot::PlotGrid>(&area.xScaleMap(), &area.yScaleMap());
  }

  // 1. Render axes (no clipping)
  lines.beginBatch();
  left_axis->render(lines, text, area, width, height);
  bottom_axis->render(lines, text, area, width, height);
  lines.draw(width, height);

  // 2. Apply scissor clipping to plot area
  int plot_x = area.left();
  int plot_y = area.top();
  int plot_w = area.width();
  int plot_h = area.height();
  sg_apply_scissor_rect(plot_x, plot_y, plot_w, plot_h, true);

  // 3. Render grid
  lines.beginBatch();
  grid->render(lines, area, width, height);
  lines.draw(width, height);

  // 4. Render curve based on decimation mode
  lines.beginBatch();
  switch (g_decimation_mode) {
    case DecimationMode::M4:
      renderSplotCurveM4(area, lines, width, height, splot::Color::rgb(LINE_R, LINE_G, LINE_B),
                         LINE_WIDTH);
      break;
    case DecimationMode::ON_THE_FLY:
      renderSplotCurveOnTheFlyM4(series_data, area, lines, width, height,
                                 splot::Color::rgb(LINE_R, LINE_G, LINE_B), LINE_WIDTH);
      break;
    case DecimationMode::OFF:
      renderSplotCurveBatched(series_data, splot::Color::rgb(LINE_R, LINE_G, LINE_B), LINE_WIDTH,
                              area, lines, width, height);
      break;
  }
  lines.draw(width, height);

  // 5. Clear scissor
  sg_apply_scissor_rect(0, 0, width, height, true);

  // 6. Flush text
  text.flush(width, height);
}

}  // namespace

class ComparisonWindow : public QMainWindow {
  Q_OBJECT

public:
  ComparisonWindow() {
    setWindowTitle("Qwt vs Splot Performance Comparison");
    resize(1280, 900);

    setupUi();
    generateInitialData();
    setupQwt();
    setupSplot();
    startAnimationLoop();
  }

protected:
  void keyPressEvent(QKeyEvent* e) override {
    if (e->key() == Qt::Key_Up) {
      num_points_ += 100000;
      updatePointsLabel();
    } else if (e->key() == Qt::Key_Down) {
      num_points_ = std::max(size_t(100000), num_points_ - 100000);
      updatePointsLabel();
    } else if (e->key() == Qt::Key_D) {
      // Cycle through modes: M4 -> ON_THE_FLY -> OFF -> M4
      if (g_decimation_mode == DecimationMode::M4) {
        g_decimation_mode = DecimationMode::ON_THE_FLY;
      } else if (g_decimation_mode == DecimationMode::ON_THE_FLY) {
        g_decimation_mode = DecimationMode::OFF;
      } else {
        g_decimation_mode = DecimationMode::M4;
      }
      updatePointsLabel();
    }
    QMainWindow::keyPressEvent(e);
  }

private:
  void setupUi() {
    auto* central = new QWidget();
    auto* layout = new QVBoxLayout(central);
    layout->setSpacing(2);
    layout->setContentsMargins(5, 5, 5, 5);

    // Points label with instructions
    points_label_ = new QLabel();
    points_label_->setAlignment(Qt::AlignCenter);
    points_label_->setStyleSheet("font-weight: bold; font-size: 14px;");
    layout->addWidget(points_label_);

    // Qwt section
    auto* qwt_header = new QLabel("Qwt (OpenGL Canvas)");
    qwt_header->setAlignment(Qt::AlignCenter);
    qwt_header->setStyleSheet("background-color: #e0e0e0; padding: 2px;");
    layout->addWidget(qwt_header);

    qwt_plot_ = new QwtPlot();
    qwt_plot_->setMinimumHeight(300);
    qwt_plot_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    layout->addWidget(qwt_plot_, 1);

    qwt_fps_label_ = new QLabel("FPS: --");
    qwt_fps_label_->setAlignment(Qt::AlignCenter);
    qwt_fps_label_->setStyleSheet("color: #0066cc;");
    layout->addWidget(qwt_fps_label_);

    // Splot section
    splot_header_ = new QLabel("Splot (GPU Accelerated - Raw)");
    splot_header_->setAlignment(Qt::AlignCenter);
    splot_header_->setStyleSheet("background-color: #e0e0e0; padding: 2px;");
    layout->addWidget(splot_header_);

    splot_widget_ = new splot::QSplotWidget();
    splot_widget_->setMinimumHeight(300);
    splot_widget_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    layout->addWidget(splot_widget_, 1);

    splot_fps_label_ = new QLabel("FPS: --");
    splot_fps_label_->setAlignment(Qt::AlignCenter);
    splot_fps_label_->setStyleSheet("color: #0066cc;");
    layout->addWidget(splot_fps_label_);

    setCentralWidget(central);

    // Update points label now that all widgets are created
    updatePointsLabel();
  }

  void setupQwt() {
    // Use OpenGL canvas for fair comparison
    auto* gl_canvas = new QwtPlotGLCanvas(qwt_plot_);
    gl_canvas->setFrameStyle(QFrame::NoFrame);
    qwt_plot_->setCanvas(gl_canvas);

    // Set background
    qwt_plot_->setCanvasBackground(Qt::white);

    // Create curve with matching style
    qwt_curve_ = new QwtPlotCurve();
    QColor line_color(static_cast<int>(LINE_R * 255), static_cast<int>(LINE_G * 255),
                      static_cast<int>(LINE_B * 255));
    qwt_curve_->setPen(QPen(line_color, LINE_WIDTH));
    qwt_curve_->setRenderHint(QwtPlotItem::RenderAntialiased, true);
    qwt_curve_->attach(qwt_plot_);
  }

  void setupSplot() {
    splot_widget_->plotArea().setYRange(splot::RangeD(-2.0, 2.0));
    splot_widget_->plotArea().setMargins(60, 20, 20, 40);
    splot_widget_->setRenderCallback(renderSplot);
    splot_widget_->setBackgroundColor(1.0F, 1.0F, 1.0F);
    splot_widget_->setZoomEnabled(false);
    splot_widget_->setPanEnabled(false);
    splot_widget_->setTargetFps(0);
  }

  void generateInitialData() {
    // Fill the series with initial points (one-time)
    series_data.clear();
    rng_.seed(42);

    for (size_t i = 0; i < num_points_; ++i) {
      double t = static_cast<double>(i) * X_STEP;
      series_data.pushBack(t, std::sin(t) + noise_dist_(rng_));
    }
    next_x_ = static_cast<double>(num_points_) * X_STEP;

    updateAxes();
  }

  void streamData() {
    // Push new points at the back, pop old from front (constant buffer size)
    for (size_t i = 0; i < POINTS_PER_FRAME; ++i) {
      series_data.pushBack(next_x_, std::sin(next_x_) + noise_dist_(rng_));
      next_x_ += X_STEP;
    }
    series_data.popFront(POINTS_PER_FRAME);
  }

  void rebuildFloatBuffers() {
    if (g_decimation_mode != DecimationMode::M4) {
      last_build_ms_ = 0.0;
      return;
    }

    // Convert to float buffers for computeM4Lines
    size_t n = series_data.size();
    x_float_data.resize(n);
    y_float_data.resize(n);
    for (size_t i = 0; i < n; ++i) {
      splot::Point2D pt = series_data.sample(i);
      x_float_data[i] = static_cast<float>(pt.x);
      y_float_data[i] = static_cast<float>(pt.y);
    }

    auto build_start = std::chrono::high_resolution_clock::now();
    // No tree build needed - computeM4Lines works directly on float arrays
    auto build_end = std::chrono::high_resolution_clock::now();
    last_build_ms_ = std::chrono::duration<double, std::milli>(build_end - build_start).count();
  }

  void updateAxes() {
    if (series_data.size() == 0) {
      return;
    }
    double x_first = series_data.sample(0).x;
    double x_last = series_data.sample(series_data.size() - 1).x;
    qwt_plot_->setAxisScale(QwtPlot::xBottom, x_first, x_last);
    qwt_plot_->setAxisScale(QwtPlot::yLeft, -2.0, 2.0);
    splot_widget_->plotArea().setXRange(splot::RangeD(x_first, x_last));
  }

  void copyToQwtBuffers() {
    // Qwt requires contiguous double* arrays
    size_t n = series_data.size();
    x_qwt.resize(n);
    y_qwt.resize(n);
    for (size_t i = 0; i < n; ++i) {
      splot::Point2D pt = series_data.sample(i);
      x_qwt[i] = pt.x;
      y_qwt[i] = pt.y;
    }
  }

  void startAnimationLoop() {
    data_timer_ = new QTimer(this);
    connect(data_timer_, &QTimer::timeout, this, &ComparisonWindow::updateFrame);
    data_timer_->start(16);  // ~60 FPS target
  }

  void updateFrame() {
    auto gen_start = std::chrono::high_resolution_clock::now();

    // Handle point count changes (up/down keys)
    if (series_data.size() != num_points_) {
      generateInitialData();
    } else {
      streamData();
    }

    rebuildFloatBuffers();
    updateAxes();
    copyToQwtBuffers();

    auto gen_end = std::chrono::high_resolution_clock::now();
    double gen_ms = std::chrono::duration<double, std::milli>(gen_end - gen_start).count();
    double build_ms = last_build_ms_;

    // Update Qwt and measure time
    auto qwt_start = std::chrono::high_resolution_clock::now();
    qwt_curve_->setSamples(x_qwt.data(), y_qwt.data(), static_cast<int>(x_qwt.size()));
    qwt_plot_->replot();
    auto qwt_end = std::chrono::high_resolution_clock::now();
    double qwt_ms = std::chrono::duration<double, std::milli>(qwt_end - qwt_start).count();
    updateQwtFps(qwt_ms);

    // Update Splot and measure time
    auto splot_start = std::chrono::high_resolution_clock::now();
    splot_widget_->repaint();
    auto splot_end = std::chrono::high_resolution_clock::now();
    double splot_ms = std::chrono::duration<double, std::milli>(splot_end - splot_start).count();
    updateSplotFps(splot_ms, gen_ms, build_ms);
  }

  void updateQwtFps(double frame_ms) {
    qwt_frame_times_.push_back(frame_ms);
    if (qwt_frame_times_.size() > 30) {
      qwt_frame_times_.erase(qwt_frame_times_.begin());
    }

    double avg_ms = 0;
    for (double t : qwt_frame_times_) {
      avg_ms += t;
    }
    avg_ms /= static_cast<double>(qwt_frame_times_.size());

    double fps = avg_ms > 0 ? 1000.0 / avg_ms : 0;
    qwt_fps_label_->setText(
        QString("Qwt: %1 ms/frame (%2 FPS)").arg(avg_ms, 0, 'f', 1).arg(fps, 0, 'f', 1));
  }

  void updateSplotFps(double frame_ms, double gen_ms = 0.0, double build_ms = 0.0) {
    splot_frame_times_.push_back(frame_ms);
    if (splot_frame_times_.size() > 30) {
      splot_frame_times_.erase(splot_frame_times_.begin());
    }

    double avg_ms = 0;
    for (double t : splot_frame_times_) {
      avg_ms += t;
    }
    avg_ms /= static_cast<double>(splot_frame_times_.size());

    double fps = avg_ms > 0 ? 1000.0 / avg_ms : 0;
    splot_fps_label_->setText(
        QString("Splot: %1 ms/frame (%2 FPS)").arg(avg_ms, 0, 'f', 1).arg(fps, 0, 'f', 1));

    if (g_verbose) {
      double qwt_avg = 0;
      for (double t : qwt_frame_times_) {
        qwt_avg += t;
      }
      if (!qwt_frame_times_.empty()) {
        qwt_avg /= static_cast<double>(qwt_frame_times_.size());
      }
      std::printf(
          "[frame] gen=%.2f ms (build=%.2f)  qwt=%.2f ms  splot=%.2f ms (instant: %.2f ms)\n",
          gen_ms, build_ms, qwt_avg, avg_ms, frame_ms);
    }
  }

  void updatePointsLabel() {
    const char* mode_str = "M4";
    if (g_decimation_mode == DecimationMode::ON_THE_FLY) {
      mode_str = "OnTheFly";
    } else if (g_decimation_mode == DecimationMode::OFF) {
      mode_str = "Off";
    }
    points_label_->setText(QString("Points: %1  |  UP/DOWN: +/-100K  |  D: cycle decimation (%2)")
                               .arg(num_points_)
                               .arg(mode_str));
    splot_header_->setText(QString("Splot (GPU Accelerated - %1)").arg(mode_str));
  }

  // Data
  size_t num_points_ = g_initial_points;
  double last_build_ms_ = 0.0;
  double next_x_ = 0.0;
  std::mt19937 rng_{ 42 };
  std::uniform_real_distribution<double> noise_dist_{ -0.4, 0.4 };

  // Widgets
  QwtPlot* qwt_plot_ = nullptr;
  QwtPlotCurve* qwt_curve_ = nullptr;
  splot::QSplotWidget* splot_widget_ = nullptr;
  QLabel* qwt_fps_label_ = nullptr;
  QLabel* splot_fps_label_ = nullptr;
  QLabel* points_label_ = nullptr;
  QLabel* splot_header_ = nullptr;

  // Animation
  QTimer* data_timer_ = nullptr;

  // FPS tracking
  std::vector<double> qwt_frame_times_;
  std::vector<double> splot_frame_times_;
};

int main(int argc, char* argv[]) {
  // Parse custom arguments before Qt consumes them
  for (int i = 1; i < argc; ++i) {
    if (std::strcmp(argv[i], "--verbose") == 0) {
      g_verbose = true;
    } else if (std::strcmp(argv[i], "--points") == 0 && i + 1 < argc) {
      g_initial_points = static_cast<size_t>(std::atol(argv[i + 1]));
      if (g_initial_points < 1000) {
        g_initial_points = 1000;
      }
      ++i;  // skip value
    } else if (std::strcmp(argv[i], "--mode") == 0 && i + 1 < argc) {
      ++i;
      if (std::strcmp(argv[i], "m4") == 0) {
        g_decimation_mode = DecimationMode::M4;
      } else if (std::strcmp(argv[i], "fly") == 0) {
        g_decimation_mode = DecimationMode::ON_THE_FLY;
      } else if (std::strcmp(argv[i], "off") == 0) {
        g_decimation_mode = DecimationMode::OFF;
      }
    } else if (std::strcmp(argv[i], "--help") == 0) {
      std::printf("Usage: %s [--verbose] [--points N] [--mode m4|fly|off]\n", argv[0]);
      std::printf("  --verbose        Print per-frame timing to stdout\n");
      std::printf("  --points N       Initial number of points (default: 100000)\n");
      std::printf("  --mode m4|fly|off  Decimation mode (default: m4)\n");
      return 0;
    }
  }

  // Set OpenGL version before creating QApplication
  QSurfaceFormat format;
  format.setVersion(3, 3);
  format.setProfile(QSurfaceFormat::CoreProfile);
  format.setDepthBufferSize(24);
  format.setStencilBufferSize(8);
  QSurfaceFormat::setDefaultFormat(format);

  QApplication app(argc, argv);

  ComparisonWindow window;
  window.show();

  return app.exec();
}

#include "qwt_splot_comparison.moc"
