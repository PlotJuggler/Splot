/**
 * @file qwt_splot_comparison.cpp
 * @brief Side-by-side comparison of Qwt and Splot rendering performance
 *
 * Shows streaming sinusoidal data with noise in two stacked widgets:
 * - Qwt (top) using OpenGL canvas
 * - Splot (bottom) using GPU-accelerated rendering
 *
 * Controls:
 * - UP/DOWN arrows: Adjust number of points by ±100,000 (min 100,000)
 * - D key: Toggle decimation mode for Splot
 *
 * Build with: cmake -DSPLOT_WITH_QT=ON .. (requires Qwt installed)
 */

#include "splot/qsplot_widget.h"

#include "splot/color.h"
#include "splot/decimated_series.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_axis.h"
#include "splot/plot_grid.h"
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
enum class DecimationMode { TREE, ON_THE_FLY, OFF };
DecimationMode g_decimation_mode = DecimationMode::TREE;

// Shared data buffer for both plots
std::vector<double> x_data;
std::vector<double> y_data;

// Reusable float buffers to avoid allocation every frame
std::vector<float> x_float;
std::vector<float> y_float;

// Decimation support
splot::DecimatedSeries decimated_series;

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

void renderSplotCurveBatched(const std::vector<double>& xs, const std::vector<double>& ys,
                             const splot::Color& color, float line_width, splot::PlotArea& area,
                             splot::LineRenderer& lines, int canvas_width, int canvas_height) {
  size_t segments_in_batch = 0;

  for (size_t i = 0; i + 1 < xs.size(); ++i) {
    auto px0 = static_cast<float>(area.dataToPixelX(xs[i]));
    auto py0 = static_cast<float>(area.dataToPixelY(ys[i]));
    auto px1 = static_cast<float>(area.dataToPixelX(xs[i + 1]));
    auto py1 = static_cast<float>(area.dataToPixelY(ys[i + 1]));

    lines.addSegment(pixelToNdcX(px0, canvas_width), pixelToNdcY(py0, canvas_height),
                     pixelToNdcX(px1, canvas_width), pixelToNdcY(py1, canvas_height), color,
                     line_width);

    ++segments_in_batch;

    // Flush batch before hitting LineRenderer's MAX_SEGMENTS limit
    if (segments_in_batch >= BATCH_SIZE) {
      lines.draw(canvas_width, canvas_height);
      lines.beginBatch();
      segments_in_batch = 0;
    }
  }
}

void renderSplotCurveDecimated(splot::PlotArea& area, splot::LineRenderer& lines, int canvas_width,
                               int canvas_height, const splot::Color& color, float line_width) {
  int plot_width = area.width();
  if (plot_width <= 0) {
    return;
  }

  splot::RangeF x_range(static_cast<float>(area.xScaleMap().dataMin()),
                        static_cast<float>(area.xScaleMap().dataMax()));
  auto vertical_lines = decimated_series.getVerticalLines(static_cast<size_t>(plot_width), x_range);

  for (const auto& vline : vertical_lines) {
    auto px = static_cast<float>(area.dataToPixelX(vline.x));
    auto py_min = static_cast<float>(area.dataToPixelY(vline.y_min));
    auto py_max = static_cast<float>(area.dataToPixelY(vline.y_max));

    lines.addSegment(pixelToNdcX(px, canvas_width), pixelToNdcY(py_min, canvas_height),
                     pixelToNdcX(px, canvas_width), pixelToNdcY(py_max, canvas_height), color,
                     line_width);
  }
}

void renderSplotCurveOnTheFlyM4(splot::PlotArea& area, splot::LineRenderer& lines, int canvas_width,
                                int canvas_height, const splot::Color& color, float line_width) {
  int plot_width = area.width();
  if (plot_width <= 0 || x_float.empty()) {
    return;
  }

  // Visible data range
  float x_min = static_cast<float>(area.xScaleMap().dataMin());
  float x_max = static_cast<float>(area.xScaleMap().dataMax());
  if (x_min >= x_max) {
    return;
  }

  size_t n = x_float.size();
  size_t pixel_count = static_cast<size_t>(plot_width);
  float col_width = (x_max - x_min) / static_cast<float>(pixel_count);

  // Find first data point in visible range via binary search
  auto it = std::lower_bound(x_float.begin(), x_float.end(), x_min);
  size_t start_idx = static_cast<size_t>(it - x_float.begin());

  // Single linear scan: compute M4 values per pixel column
  // Previous column's last value for inter-column connections
  float prev_x_last = 0.0F;
  float prev_last = 0.0F;
  bool has_prev = false;

  size_t i = start_idx;
  for (size_t col = 0; col < pixel_count && i < n; ++col) {
    float col_x_min = x_min + static_cast<float>(col) * col_width;
    float col_x_max = col_x_min + col_width;

    // Skip columns with no data
    if (i >= n || x_float[i] >= col_x_max) {
      continue;
    }

    // First point in this column
    float x_first = x_float[i];
    float first = y_float[i];
    float y_min_val = first;
    float y_max_val = first;
    float x_last_val = x_first;
    float last = first;

    ++i;

    // Scan remaining points in this column
    while (i < n && x_float[i] < col_x_max) {
      float y = y_float[i];
      if (y < y_min_val) {
        y_min_val = y;
      }
      if (y > y_max_val) {
        y_max_val = y;
      }
      x_last_val = x_float[i];
      last = y;
      ++i;
    }

    // Render M4 pattern for this column
    float ndc_x_first = pixelToNdcX(static_cast<float>(area.dataToPixelX(x_first)), canvas_width);
    float ndc_first = pixelToNdcY(static_cast<float>(area.dataToPixelY(first)), canvas_height);
    float ndc_min = pixelToNdcY(static_cast<float>(area.dataToPixelY(y_min_val)), canvas_height);
    float ndc_max = pixelToNdcY(static_cast<float>(area.dataToPixelY(y_max_val)), canvas_height);
    float ndc_last = pixelToNdcY(static_cast<float>(area.dataToPixelY(last)), canvas_height);

    // Inter-column connection: previous last → current first
    if (has_prev) {
      float ndc_prev_x =
          pixelToNdcX(static_cast<float>(area.dataToPixelX(prev_x_last)), canvas_width);
      float ndc_prev_last =
          pixelToNdcY(static_cast<float>(area.dataToPixelY(prev_last)), canvas_height);
      lines.addSegment(ndc_prev_x, ndc_prev_last, ndc_x_first, ndc_first, color, line_width);
    }

    // Within-column path: first → min → max → last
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
    case DecimationMode::TREE:
      renderSplotCurveDecimated(area, lines, width, height,
                                splot::Color::rgb(LINE_R, LINE_G, LINE_B), LINE_WIDTH);
      break;
    case DecimationMode::ON_THE_FLY:
      renderSplotCurveOnTheFlyM4(area, lines, width, height,
                                 splot::Color::rgb(LINE_R, LINE_G, LINE_B), LINE_WIDTH);
      break;
    case DecimationMode::OFF:
      renderSplotCurveBatched(x_data, y_data, splot::Color::rgb(LINE_R, LINE_G, LINE_B), LINE_WIDTH,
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
    generateData();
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
      // Cycle through modes: TREE → ON_THE_FLY → OFF → TREE
      if (g_decimation_mode == DecimationMode::TREE) {
        g_decimation_mode = DecimationMode::ON_THE_FLY;
      } else if (g_decimation_mode == DecimationMode::ON_THE_FLY) {
        g_decimation_mode = DecimationMode::OFF;
      } else {
        g_decimation_mode = DecimationMode::TREE;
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

    // Initial data
    qwt_curve_->setSamples(x_data.data(), y_data.data(), static_cast<int>(x_data.size()));
  }

  void setupSplot() {
    // Configure plot area to match Qwt range
    splot_widget_->plotArea().setXRange(splot::RangeD(0.0, x_data.back()));
    splot_widget_->plotArea().setYRange(splot::RangeD(-2.0, 2.0));
    splot_widget_->plotArea().setMargins(60, 20, 20, 40);

    // Set render callback
    splot_widget_->setRenderCallback(renderSplot);

    // Set background color (white to match Qwt)
    splot_widget_->setBackgroundColor(1.0F, 1.0F, 1.0F);

    // Disable interaction for comparison (focus on rendering perf)
    splot_widget_->setZoomEnabled(false);
    splot_widget_->setPanEnabled(false);

    // Set FPS to 0 - we'll manually trigger updates
    splot_widget_->setTargetFps(0);
  }

  void generateData() {
    x_data.resize(num_points_);
    y_data.resize(num_points_);

    std::mt19937 rng(42);  // Fixed seed for reproducibility
    std::uniform_real_distribution<double> noise(-0.4, 0.4);

    for (size_t i = 0; i < num_points_; ++i) {
      double t = static_cast<double>(i) / 1000.0 + time_offset_;
      x_data[i] = t;
      y_data[i] = std::sin(t) + noise(rng);
    }

    // Convert to float for Splot (reuse float buffers)
    x_float.resize(num_points_);
    y_float.resize(num_points_);
    for (size_t i = 0; i < num_points_; ++i) {
      x_float[i] = static_cast<float>(x_data[i]);
      y_float[i] = static_cast<float>(y_data[i]);
    }

    // Only build the decimation tree when in TREE mode
    if (g_decimation_mode == DecimationMode::TREE) {
      auto tree_start = std::chrono::high_resolution_clock::now();
      decimated_series.setData(x_float.data(), y_float.data(), num_points_);
      decimated_series.setDecimationEnabled(true);
      auto tree_end = std::chrono::high_resolution_clock::now();
      last_tree_build_ms_ =
          std::chrono::duration<double, std::milli>(tree_end - tree_start).count();
    } else {
      last_tree_build_ms_ = 0.0;
    }

    // Update axis range based on data
    if (!x_data.empty()) {
      qwt_plot_->setAxisScale(QwtPlot::xBottom, x_data.front(), x_data.back());
      qwt_plot_->setAxisScale(QwtPlot::yLeft, -2.0, 2.0);
      splot_widget_->plotArea().setXRange(splot::RangeD(x_data.front(), x_data.back()));
    }
  }

  void startAnimationLoop() {
    data_timer_ = new QTimer(this);
    connect(data_timer_, &QTimer::timeout, this, &ComparisonWindow::updateFrame);
    data_timer_->start(16);  // ~60 FPS target
  }

  void updateFrame() {
    // Scroll the wave
    time_offset_ += 0.1;

    auto gen_start = std::chrono::high_resolution_clock::now();
    generateData();
    auto gen_end = std::chrono::high_resolution_clock::now();
    double gen_ms = std::chrono::duration<double, std::milli>(gen_end - gen_start).count();
    double tree_ms = last_tree_build_ms_;

    // Update Qwt and measure time
    auto qwt_start = std::chrono::high_resolution_clock::now();
    qwt_curve_->setSamples(x_data.data(), y_data.data(), static_cast<int>(x_data.size()));
    qwt_plot_->replot();
    auto qwt_end = std::chrono::high_resolution_clock::now();
    double qwt_ms = std::chrono::duration<double, std::milli>(qwt_end - qwt_start).count();
    updateQwtFps(qwt_ms);

    // Update Splot and measure time
    // Use repaint() instead of update() for synchronous rendering
    auto splot_start = std::chrono::high_resolution_clock::now();
    splot_widget_->repaint();
    auto splot_end = std::chrono::high_resolution_clock::now();
    double splot_ms = std::chrono::duration<double, std::milli>(splot_end - splot_start).count();
    updateSplotFps(splot_ms, gen_ms, tree_ms);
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

  void updateSplotFps(double frame_ms, double gen_ms = 0.0, double tree_ms = 0.0) {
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
          "[frame] gen=%.2f ms (tree=%.2f)  qwt=%.2f ms  splot=%.2f ms (instant: %.2f ms)\n",
          gen_ms, tree_ms, qwt_avg, avg_ms, frame_ms);
    }
  }

  void updatePointsLabel() {
    const char* mode_str = "Tree";
    if (g_decimation_mode == DecimationMode::ON_THE_FLY) {
      mode_str = "OnTheFly";
    } else if (g_decimation_mode == DecimationMode::OFF) {
      mode_str = "Off";
    }
    points_label_->setText(QString("Points: %1  |  UP/DOWN: ±100K  |  D: cycle decimation (%2)")
                               .arg(num_points_)
                               .arg(mode_str));
    splot_header_->setText(QString("Splot (GPU Accelerated - %1)").arg(mode_str));
  }

  // Data
  size_t num_points_ = g_initial_points;
  double time_offset_ = 0.0;
  double last_tree_build_ms_ = 0.0;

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
      if (std::strcmp(argv[i], "tree") == 0) {
        g_decimation_mode = DecimationMode::TREE;
      } else if (std::strcmp(argv[i], "fly") == 0) {
        g_decimation_mode = DecimationMode::ON_THE_FLY;
      } else if (std::strcmp(argv[i], "off") == 0) {
        g_decimation_mode = DecimationMode::OFF;
      }
    } else if (std::strcmp(argv[i], "--help") == 0) {
      std::printf("Usage: %s [--verbose] [--points N] [--mode tree|fly|off]\n", argv[0]);
      std::printf("  --verbose        Print per-frame timing to stdout\n");
      std::printf("  --points N       Initial number of points (default: 100000)\n");
      std::printf("  --mode tree|fly|off  Decimation mode (default: tree)\n");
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
