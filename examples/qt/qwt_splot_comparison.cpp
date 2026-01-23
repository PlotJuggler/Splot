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
#include <QPen>
#include <QSurfaceFormat>
#include <QTimer>
#include <QVBoxLayout>

// Qwt includes
#include <qwt_plot.h>
#include <qwt_plot_curve.h>
#include <qwt_plot_glcanvas.h>

#include "sokol_gfx.h"

#include <algorithm>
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

// Render callback timing (measured inside paintGL)
double g_last_render_ms = 0.0;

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

    lines.addSegment(
        splot::Point2F(pixelToNdcX(px0, canvas_width), pixelToNdcY(py0, canvas_height)),
        splot::Point2F(pixelToNdcX(px1, canvas_width), pixelToNdcY(py1, canvas_height)), color,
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

  splot::RangeF x_range(static_cast<float>(area.xScaleMap().dataRange().min),
                        static_cast<float>(area.xScaleMap().dataRange().max));
  auto m4_lines =
      splot::computeM4Lines(x_float_data.data(), y_float_data.data(), x_float_data.size(),
                            static_cast<size_t>(plot_width), x_range);

  if (m4_lines.empty()) {
    return;
  }

  // Build a single continuous polyline with trend-aware point ordering
  // (matching Qwt's FilterPointsAggressive rendering)
  static std::vector<float> ndc_points;
  ndc_points.clear();
  ndc_points.reserve(m4_lines.size() * 10);

  for (const auto& line : m4_lines) {
    float ndc_x_first = pixelToNdcX(
        static_cast<float>(area.dataToPixelX(static_cast<double>(line.x_first))), canvas_width);
    float ndc_x_last = pixelToNdcX(
        static_cast<float>(area.dataToPixelX(static_cast<double>(line.x_last))), canvas_width);
    float ndc_first = pixelToNdcY(
        static_cast<float>(area.dataToPixelY(static_cast<double>(line.first))), canvas_height);
    float ndc_min = pixelToNdcY(
        static_cast<float>(area.dataToPixelY(static_cast<double>(line.min))), canvas_height);
    float ndc_max = pixelToNdcY(
        static_cast<float>(area.dataToPixelY(static_cast<double>(line.max))), canvas_height);
    float ndc_last = pixelToNdcY(
        static_cast<float>(area.dataToPixelY(static_cast<double>(line.last))), canvas_height);

    // Trend-aware ordering:
    //   Ascending  (last >= first): first -> min -> max -> last
    //   Descending (last <  first): first -> max -> min -> last
    float ndc_second = (line.last >= line.first) ? ndc_min : ndc_max;
    float ndc_third = (line.last >= line.first) ? ndc_max : ndc_min;

    ndc_points.push_back(ndc_x_first);
    ndc_points.push_back(ndc_first);

    if (ndc_second != ndc_first) {
      ndc_points.push_back(ndc_x_first);
      ndc_points.push_back(ndc_second);
    }
    if (ndc_third != ndc_second) {
      ndc_points.push_back(ndc_x_first);
      ndc_points.push_back(ndc_third);
    }
    if (ndc_last != ndc_third || ndc_x_last != ndc_x_first) {
      ndc_points.push_back(ndc_x_last);
      ndc_points.push_back(ndc_last);
    }
  }

  if (ndc_points.size() >= 4) {
    lines.addLineStrip(ndc_points.data(), static_cast<uint32_t>(ndc_points.size() / 2), color,
                       line_width);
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
  double x_min = area.xScaleMap().dataRange().min;
  double x_max = area.xScaleMap().dataRange().max;
  if (x_min >= x_max) {
    return;
  }

  double span = x_max - x_min;
  size_t pixel_count = static_cast<size_t>(plot_width);
  double scale = static_cast<double>(pixel_count) / span;
  int max_pixel = static_cast<int>(pixel_count) - 1;

  // Binary search for first data point in visible range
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

  // Find end of visible range
  size_t end_idx = start_idx;
  while (end_idx < n && data.sample(end_idx).x <= x_max) {
    ++end_idx;
  }

  if (start_idx >= end_idx) {
    return;
  }

  // Qwt-style: group consecutive points mapping to the same pixel x,
  // render as a single polyline with trend-aware ordering.
  // Use rounding (matching Qwt's qRound behavior).
  static std::vector<float> ndc_points;
  ndc_points.clear();
  ndc_points.reserve(pixel_count * 10);

  auto toPixel = [&](double data_x) -> int {
    return std::clamp(static_cast<int>(std::lround((data_x - x_min) * scale)), 0, max_pixel);
  };

  size_t i = start_idx;
  while (i < end_idx) {
    splot::Point2D pt = data.sample(i);
    int current_pixel = toPixel(pt.x);

    double first = pt.y;
    double y_min_val = first;
    double y_max_val = first;
    double last = first;
    double x_first = pt.x;

    ++i;

    // Accumulate consecutive points in same pixel
    while (i < end_idx) {
      pt = data.sample(i);
      if (toPixel(pt.x) != current_pixel) {
        break;
      }
      if (pt.y < y_min_val) {
        y_min_val = pt.y;
      }
      if (pt.y > y_max_val) {
        y_max_val = pt.y;
      }
      last = pt.y;
      ++i;
    }

    float ndc_x = pixelToNdcX(static_cast<float>(area.dataToPixelX(x_first)), canvas_width);
    float ndc_first = pixelToNdcY(static_cast<float>(area.dataToPixelY(first)), canvas_height);
    float ndc_min = pixelToNdcY(static_cast<float>(area.dataToPixelY(y_min_val)), canvas_height);
    float ndc_max = pixelToNdcY(static_cast<float>(area.dataToPixelY(y_max_val)), canvas_height);
    float ndc_last = pixelToNdcY(static_cast<float>(area.dataToPixelY(last)), canvas_height);

    // Trend-aware ordering
    float ndc_second = (last >= first) ? ndc_min : ndc_max;
    float ndc_third = (last >= first) ? ndc_max : ndc_min;

    ndc_points.push_back(ndc_x);
    ndc_points.push_back(ndc_first);

    if (ndc_second != ndc_first) {
      ndc_points.push_back(ndc_x);
      ndc_points.push_back(ndc_second);
    }
    if (ndc_third != ndc_second) {
      ndc_points.push_back(ndc_x);
      ndc_points.push_back(ndc_third);
    }
    if (ndc_last != ndc_third) {
      ndc_points.push_back(ndc_x);
      ndc_points.push_back(ndc_last);
    }
  }

  if (ndc_points.size() >= 4) {
    lines.addLineStrip(ndc_points.data(), static_cast<uint32_t>(ndc_points.size() / 2), color,
                       line_width);
  }
}

void renderSplot(splot::PlotArea& area, splot::LineRenderer& lines, splot::TextRenderer& text,
                 splot::MarkerRenderer& /*markers*/, int width, int height) {
  auto render_start = std::chrono::high_resolution_clock::now();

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

  auto render_end = std::chrono::high_resolution_clock::now();
  g_last_render_ms = std::chrono::duration<double, std::milli>(render_end - render_start).count();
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
    qwt_header_ = new QLabel("Qwt");
    qwt_header_->setAlignment(Qt::AlignCenter);
    qwt_header_->setStyleSheet("background-color: #e0e0e0; padding: 2px;");
    layout->addWidget(qwt_header_);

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
    auto* gl_canvas = new QwtPlotGLCanvas(qwt_plot_);
    gl_canvas->setFrameStyle(QFrame::NoFrame);
    qwt_plot_->setCanvas(gl_canvas);
    qwt_plot_->setCanvasBackground(Qt::white);

    qwt_curve_ = new QwtPlotCurve();
    QColor line_color(static_cast<int>(LINE_R * 255), static_cast<int>(LINE_G * 255),
                      static_cast<int>(LINE_B * 255));
    qwt_curve_->setPen(QPen(line_color, LINE_WIDTH));
    qwt_curve_->setRenderHint(QwtPlotItem::RenderAntialiased, true);
    qwt_curve_->attach(qwt_plot_);
  }

  void setupSplot() {
    splot_widget_->plotArea().setYRange(splot::RangeD(-2.0, 2.0));
    splot_widget_->plotArea().setMargins(splot::Margins{ 60, 20, 20, 40 });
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

    // Update Splot - timing is measured inside the render callback
    // renderFrame() bypasses Qt's internal paint scheduling
    g_last_render_ms = 0.0;
    splot_widget_->renderFrame();
    updateSplotFps(g_last_render_ms, gen_ms, build_ms);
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
    qwt_header_->setText("Qwt (OpenGL Canvas)");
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
  QLabel* qwt_header_ = nullptr;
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
