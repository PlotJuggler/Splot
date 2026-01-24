/**
 * @file qwt_splot_comparison.cpp
 * @brief Side-by-side comparison of Qwt and Splot rendering performance
 *
 * Shows streaming sinusoidal data with noise in two stacked widgets:
 * - Qwt (top) using OpenGL canvas
 * - Splot (bottom) using high-level Plot API with GPU-accelerated rendering
 *
 * Controls:
 * - UP/DOWN arrows: Adjust number of points by +/-100,000 (min 100,000)
 * - D key: Toggle M4 decimation on/off for Splot
 *
 * Build with: cmake -DSPLOT_WITH_QT=ON .. (requires Qwt installed)
 */

#include "splot/qsplot_widget.h"

#include "splot/plot.h"
#include "splot/plot_curve.h"
#include "splot/plot_series_data.h"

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
bool g_decimation_enabled = true;

// Render callback timing (measured inside paintGL)
double g_last_render_ms = 0.0;

// Primary data store (streaming push/pop) - owned by PlotCurve,
// accessed via raw pointer for streaming operations
splot::VectorSeriesData* g_series_data = nullptr;

// Contiguous buffers for Qwt (which requires double* arrays)
std::vector<double> x_qwt;
std::vector<double> y_qwt;

// Streaming config: points pushed per frame (= x spacing * scroll speed)
// With x_step=1/1000 and scroll=0.1, we get 100 new points/frame
constexpr double X_STEP = 1.0 / 1000.0;
constexpr double SCROLL_SPEED = 0.1;
constexpr size_t POINTS_PER_FRAME = static_cast<size_t>(SCROLL_SPEED / X_STEP);  // 100

// High-level Plot API objects
splot::Plot g_plot;
std::unique_ptr<splot::PlotCurve<>> g_curve;
bool g_plot_initialized = false;

// Line color matching both Qwt and Splot (blue)
constexpr float LINE_R = 0.2F;
constexpr float LINE_G = 0.6F;
constexpr float LINE_B = 0.9F;
constexpr float LINE_WIDTH = 2.0F;

void renderSplot(splot::PlotArea& /*area*/, splot::LineRenderer& /*lines*/,
                 splot::TextRenderer& /*text*/, splot::MarkerRenderer& /*markers*/, int width,
                 int height) {
  auto render_start = std::chrono::high_resolution_clock::now();

  // Lazy-init Plot (requires GL context to be current)
  if (!g_plot_initialized) {
    g_plot.init();
    g_plot.setAutoScaleEnabled(false);
    g_plot.attachCurve(g_curve.get());
    g_plot_initialized = true;
  }

  g_plot.render(width, height);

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
      g_decimation_enabled = !g_decimation_enabled;
      if (g_curve) {
        g_curve->setDecimationEnabled(g_decimation_enabled);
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
    splot_widget_->setRenderCallback(renderSplot);
    splot_widget_->setBackgroundColor(1.0F, 1.0F, 1.0F);
    splot_widget_->setZoomEnabled(false);
    splot_widget_->setPanEnabled(false);
    splot_widget_->setTargetFps(0);
  }

  void generateInitialData() {
    // Create data series owned by PlotCurve, keep raw pointer for streaming
    auto data = std::make_unique<splot::VectorSeriesData>();
    rng_.seed(42);

    for (size_t i = 0; i < num_points_; ++i) {
      double t = static_cast<double>(i) * X_STEP;
      data->pushBack(t, std::sin(t) + noise_dist_(rng_));
    }
    next_x_ = static_cast<double>(num_points_) * X_STEP;

    g_series_data = data.get();
    g_curve = std::make_unique<splot::PlotCurve<>>(std::move(data));
    g_curve->setColor(LINE_R, LINE_G, LINE_B);
    g_curve->setLineWidth(LINE_WIDTH);
    g_curve->setDecimationEnabled(g_decimation_enabled);

    // Reset plot state so it re-attaches on next render
    if (g_plot_initialized) {
      g_plot.detachAllCurves();
      g_plot.attachCurve(g_curve.get());
    }

    updateAxes();
  }

  void streamData() {
    // Push new points at the back, pop old from front (constant buffer size)
    for (size_t i = 0; i < POINTS_PER_FRAME; ++i) {
      g_series_data->pushBack(next_x_, std::sin(next_x_) + noise_dist_(rng_));
      next_x_ += X_STEP;
    }
    g_series_data->popFront(POINTS_PER_FRAME);
  }

  void updateAxes() {
    if (g_series_data == nullptr || g_series_data->size() == 0) {
      return;
    }
    double x_first = g_series_data->sample(0).x;
    double x_last = g_series_data->sample(g_series_data->size() - 1).x;
    qwt_plot_->setAxisScale(QwtPlot::xBottom, x_first, x_last);
    qwt_plot_->setAxisScale(QwtPlot::yLeft, -2.0, 2.0);
    g_plot.setXRange(splot::RangeD(x_first, x_last));
    g_plot.setYRange(splot::RangeD(-2.0, 2.0));
  }

  void copyToQwtBuffers() {
    // Qwt requires contiguous double* arrays
    size_t n = g_series_data->size();
    x_qwt.resize(n);
    y_qwt.resize(n);
    for (size_t i = 0; i < n; ++i) {
      splot::Point2D pt = g_series_data->sample(i);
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
    if (g_series_data == nullptr || g_series_data->size() != num_points_) {
      generateInitialData();
    } else {
      streamData();
    }

    updateAxes();
    copyToQwtBuffers();

    auto gen_end = std::chrono::high_resolution_clock::now();
    double gen_ms = std::chrono::duration<double, std::milli>(gen_end - gen_start).count();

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
    updateSplotFps(g_last_render_ms, gen_ms);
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

  void updateSplotFps(double frame_ms, double gen_ms = 0.0) {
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
      std::printf("[frame] gen=%.2f ms  qwt=%.2f ms  splot=%.2f ms (instant: %.2f ms)\n", gen_ms,
                  qwt_avg, avg_ms, frame_ms);
    }
  }

  void updatePointsLabel() {
    const char* mode_str = g_decimation_enabled ? "M4" : "Off";

    points_label_->setText(QString("Points: %1  |  UP/DOWN: +/-100K  |  D: toggle decimation (%2)")
                               .arg(num_points_)
                               .arg(mode_str));
    qwt_header_->setText("Qwt (OpenGL Canvas)");
    splot_header_->setText(QString("Splot (High-Level Plot API - %1)").arg(mode_str));
  }

  // Data
  size_t num_points_ = g_initial_points;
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
    } else if (std::strcmp(argv[i], "--no-decimation") == 0) {
      g_decimation_enabled = false;
    } else if (std::strcmp(argv[i], "--help") == 0) {
      std::printf("Usage: %s [--verbose] [--points N] [--no-decimation]\n", argv[0]);
      std::printf("  --verbose          Print per-frame timing to stdout\n");
      std::printf("  --points N         Initial number of points (default: 100000)\n");
      std::printf("  --no-decimation    Disable M4 decimation\n");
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
