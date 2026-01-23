/**
 * @file qwt_splot_benchmark.cpp
 * @brief Comprehensive benchmark comparing Qwt and Splot performance
 *
 * Features:
 * - Side-by-side comparison with streaming sinusoidal data
 * - Toggle decimation for Splot (D key)
 * - Adjust point count (UP/DOWN arrows)
 * - Multiple point count profiles (1-9 keys for 100K-900K)
 * - Detailed timing breakdown
 *
 * Build: cmake -DSPLOT_WITH_QT=ON ..
 */

#include "splot/qsplot_widget.h"
#include "splot/color.h"
#include "splot/line_renderer.h"
#include "splot/m4_decimation.h"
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
#include <QPen>
#include <QSurfaceFormat>
#include <QTimer>
#include <QVBoxLayout>

#include <qwt_plot.h>
#include <qwt_plot_curve.h>
#include <qwt_plot_glcanvas.h>

#include "sokol_gfx.h"

#include <chrono>
#include <cmath>
#include <iomanip>
#include <random>
#include <sstream>
#include <vector>

namespace {

// Shared data buffer
std::vector<double> x_data;
std::vector<double> y_data;

// Splot-specific float buffers for M4 decimation
std::vector<float> x_float_data;
std::vector<float> y_float_data;
bool decimation_enabled = false;

// Splot components
std::unique_ptr<splot::PlotAxis> left_axis;
std::unique_ptr<splot::PlotAxis> bottom_axis;
std::unique_ptr<splot::PlotGrid> grid;

// Visual settings
constexpr float LINE_R = 0.2F;
constexpr float LINE_G = 0.6F;
constexpr float LINE_B = 0.9F;
constexpr float LINE_WIDTH = 2.0F;
constexpr size_t BATCH_SIZE = 140000;

float pixelToNdcX(float px, int width) {
  return (px / static_cast<float>(width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py, int height) {
  return 1.0F - (py / static_cast<float>(height)) * 2.0F;
}

void renderSplotCurveRaw(const std::vector<double>& xs, const std::vector<double>& ys,
                         const splot::Color& color, float line_width, splot::PlotArea& area,
                         splot::LineRenderer& lines, int canvas_width, int canvas_height) {
  size_t segments_in_batch = 0;

  for (size_t i = 0; i + 1 < xs.size(); ++i) {
    auto px0 = static_cast<float>(area.dataToPixelX(xs[i]));
    auto py0 = static_cast<float>(area.dataToPixelY(ys[i]));
    auto px1 = static_cast<float>(area.dataToPixelX(xs[i + 1]));
    auto py1 = static_cast<float>(area.dataToPixelY(ys[i + 1]));

    lines.addSegment(
        splot::Point2F(pixelToNdcX(px0, canvas_width), pixelToNdcY(py0, canvas_height)),
        splot::Point2F(pixelToNdcX(px1, canvas_width), pixelToNdcY(py1, canvas_height)), color,
        line_width);

    ++segments_in_batch;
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
  if (plot_width <= 0 || x_float_data.empty()) {
    return;
  }

  splot::RangeF x_range(static_cast<float>(area.xScaleMap().dataRange().min),
                        static_cast<float>(area.xScaleMap().dataRange().max));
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
      lines.addSegment(splot::Point2F(prev_last_ndc_x, prev_last_ndc_y),
                       splot::Point2F(ndc_x_first, ndc_first), color, line_width);
    }

    // Within-column path: first -> min -> max -> last
    if (ndc_first != ndc_min) {
      lines.addSegment(splot::Point2F(ndc_x_first, ndc_first), splot::Point2F(ndc_x_first, ndc_min),
                       color, line_width);
    }
    if (ndc_min != ndc_max) {
      lines.addSegment(splot::Point2F(ndc_x_first, ndc_min), splot::Point2F(ndc_x_first, ndc_max),
                       color, line_width);
    }
    if (ndc_max != ndc_last) {
      lines.addSegment(splot::Point2F(ndc_x_first, ndc_max), splot::Point2F(ndc_x_first, ndc_last),
                       color, line_width);
    }

    auto px_last = static_cast<float>(area.dataToPixelX(static_cast<double>(line.x_last)));
    prev_last_ndc_x = pixelToNdcX(px_last, canvas_width);
    prev_last_ndc_y = ndc_last;
    have_prev = true;
  }
}

void renderSplot(splot::PlotArea& area, splot::LineRenderer& lines, splot::TextRenderer& text,
                 splot::MarkerRenderer& /*markers*/, int width, int height) {
  area.setCanvasSize(width, height);

  if (!left_axis) {
    left_axis = std::make_unique<splot::PlotAxis>(splot::AxisPosition::LEFT, &area.yScaleMap());
    bottom_axis = std::make_unique<splot::PlotAxis>(splot::AxisPosition::BOTTOM, &area.xScaleMap());
    grid = std::make_unique<splot::PlotGrid>(&area.xScaleMap(), &area.yScaleMap());
  }

  // Axes
  lines.beginBatch();
  left_axis->render(lines, text, area, width, height);
  bottom_axis->render(lines, text, area, width, height);
  lines.draw(width, height);

  // Clip to plot area
  sg_apply_scissor_rect(area.left(), area.top(), area.width(), area.height(), true);

  // Grid
  lines.beginBatch();
  grid->render(lines, area, width, height);
  lines.draw(width, height);

  // Curve
  lines.beginBatch();
  if (decimation_enabled) {
    renderSplotCurveDecimated(area, lines, width, height, splot::Color::rgb(LINE_R, LINE_G, LINE_B),
                              LINE_WIDTH);
  } else {
    renderSplotCurveRaw(x_data, y_data, splot::Color::rgb(LINE_R, LINE_G, LINE_B), LINE_WIDTH, area,
                        lines, width, height);
  }
  lines.draw(width, height);

  // Clear scissor
  sg_apply_scissor_rect(0, 0, width, height, true);
  text.flush(width, height);
}

}  // namespace

class BenchmarkWindow : public QMainWindow {
  Q_OBJECT

public:
  BenchmarkWindow() {
    setWindowTitle("Qwt vs Splot Benchmark");
    resize(1400, 1000);

    setupUi();
    generateData();
    setupQwt();
    setupSplot();
    startAnimationLoop();
  }

protected:
  void keyPressEvent(QKeyEvent* e) override {
    switch (e->key()) {
      case Qt::Key_Up:
        num_points_ += 100000;
        updatePointsLabel();
        break;
      case Qt::Key_Down:
        num_points_ = std::max(size_t(100000), num_points_ - 100000);
        updatePointsLabel();
        break;
      case Qt::Key_D:
        decimation_enabled = !decimation_enabled;
        updatePointsLabel();
        break;
      case Qt::Key_1:
      case Qt::Key_2:
      case Qt::Key_3:
      case Qt::Key_4:
      case Qt::Key_5:
      case Qt::Key_6:
      case Qt::Key_7:
      case Qt::Key_8:
      case Qt::Key_9:
        num_points_ = static_cast<size_t>(e->key() - Qt::Key_0) * 100000;
        updatePointsLabel();
        break;
      case Qt::Key_Space:
        running_ = !running_;
        updatePointsLabel();
        break;
      default:
        break;
    }
    QMainWindow::keyPressEvent(e);
  }

private:
  void setupUi() {
    auto* central = new QWidget();
    auto* layout = new QVBoxLayout(central);
    layout->setSpacing(2);
    layout->setContentsMargins(5, 5, 5, 5);

    // Controls
    points_label_ = new QLabel();
    points_label_->setAlignment(Qt::AlignCenter);
    points_label_->setStyleSheet("font-weight: bold; font-size: 14px; font-family: monospace;");
    updatePointsLabel();
    layout->addWidget(points_label_);

    // Instructions
    auto* help = new QLabel(
        "Keys: UP/DOWN=adjust points | 1-9=set 100K-900K | D=toggle decimation | SPACE=pause");
    help->setAlignment(Qt::AlignCenter);
    help->setStyleSheet("color: #666; font-size: 11px;");
    layout->addWidget(help);

    // Qwt section
    auto* qwt_header = new QLabel("Qwt (OpenGL Canvas)");
    qwt_header->setAlignment(Qt::AlignCenter);
    qwt_header->setStyleSheet("background-color: #e0e0e0; padding: 2px;");
    layout->addWidget(qwt_header);

    qwt_plot_ = new QwtPlot();
    layout->addWidget(qwt_plot_, 1);

    qwt_fps_label_ = new QLabel("FPS: --");
    qwt_fps_label_->setAlignment(Qt::AlignCenter);
    qwt_fps_label_->setStyleSheet("color: #0066cc; font-family: monospace;");
    layout->addWidget(qwt_fps_label_);

    // Splot section
    splot_header_ = new QLabel("Splot (GPU Accelerated - Raw Mode)");
    splot_header_->setAlignment(Qt::AlignCenter);
    splot_header_->setStyleSheet("background-color: #e0e0e0; padding: 2px;");
    layout->addWidget(splot_header_);

    splot_widget_ = new splot::QSplotWidget();
    splot_widget_->setMinimumSize(400, 300);
    layout->addWidget(splot_widget_, 1);

    splot_fps_label_ = new QLabel("FPS: --");
    splot_fps_label_->setAlignment(Qt::AlignCenter);
    splot_fps_label_->setStyleSheet("color: #0066cc; font-family: monospace;");
    layout->addWidget(splot_fps_label_);

    setCentralWidget(central);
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

    qwt_curve_->setSamples(x_data.data(), y_data.data(), static_cast<int>(x_data.size()));
  }

  void setupSplot() {
    splot_widget_->plotArea().setXRange(splot::RangeD(0.0, x_data.back()));
    splot_widget_->plotArea().setYRange(splot::RangeD(-2.0, 2.0));
    splot_widget_->plotArea().setMargins(splot::Margins{ 60, 20, 20, 40 });
    splot_widget_->setRenderCallback(renderSplot);
    splot_widget_->setBackgroundColor(1.0F, 1.0F, 1.0F);
    splot_widget_->setZoomEnabled(false);
    splot_widget_->setPanEnabled(false);
    splot_widget_->setTargetFps(0);
  }

  void generateData() {
    x_data.resize(num_points_);
    y_data.resize(num_points_);

    std::mt19937 rng(42);
    std::uniform_real_distribution<double> noise(-0.4, 0.4);

    for (size_t i = 0; i < num_points_; ++i) {
      double t = static_cast<double>(i) / 1000.0 + time_offset_;
      x_data[i] = t;
      y_data[i] = std::sin(t) + noise(rng);
    }

    // Update float buffers for M4 decimation
    x_float_data.resize(num_points_);
    y_float_data.resize(num_points_);
    for (size_t i = 0; i < num_points_; ++i) {
      x_float_data[i] = static_cast<float>(x_data[i]);
      y_float_data[i] = static_cast<float>(y_data[i]);
    }

    if (!x_data.empty()) {
      qwt_plot_->setAxisScale(QwtPlot::xBottom, x_data.front(), x_data.back());
      qwt_plot_->setAxisScale(QwtPlot::yLeft, -2.0, 2.0);
      splot_widget_->plotArea().setXRange(splot::RangeD(x_data.front(), x_data.back()));
    }
  }

  void startAnimationLoop() {
    data_timer_ = new QTimer(this);
    connect(data_timer_, &QTimer::timeout, this, &BenchmarkWindow::updateFrame);
    data_timer_->start(16);
  }

  void updateFrame() {
    if (!running_) {
      return;
    }

    time_offset_ += 0.1;
    generateData();

    // Measure Qwt
    auto qwt_start = std::chrono::high_resolution_clock::now();
    qwt_curve_->setSamples(x_data.data(), y_data.data(), static_cast<int>(x_data.size()));
    qwt_plot_->replot();
    auto qwt_end = std::chrono::high_resolution_clock::now();
    double qwt_ms = std::chrono::duration<double, std::milli>(qwt_end - qwt_start).count();
    updateQwtFps(qwt_ms);

    // Measure Splot
    auto splot_start = std::chrono::high_resolution_clock::now();
    splot_widget_->repaint();
    auto splot_end = std::chrono::high_resolution_clock::now();
    double splot_ms = std::chrono::duration<double, std::milli>(splot_end - splot_start).count();
    updateSplotFps(splot_ms);
  }

  void updateQwtFps(double frame_ms) {
    qwt_frame_times_.push_back(frame_ms);
    if (qwt_frame_times_.size() > 30) {
      qwt_frame_times_.erase(qwt_frame_times_.begin());
    }

    double avg_ms = 0;
    double min_ms = 1e9;
    double max_ms = 0;
    for (double t : qwt_frame_times_) {
      avg_ms += t;
      min_ms = std::min(min_ms, t);
      max_ms = std::max(max_ms, t);
    }
    avg_ms /= static_cast<double>(qwt_frame_times_.size());
    double fps = avg_ms > 0 ? 1000.0 / avg_ms : 0;

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1);
    oss << "Qwt: " << avg_ms << " ms/frame (" << fps << " FPS) | "
        << "min=" << min_ms << " max=" << max_ms;
    qwt_fps_label_->setText(QString::fromStdString(oss.str()));
  }

  void updateSplotFps(double frame_ms) {
    splot_frame_times_.push_back(frame_ms);
    if (splot_frame_times_.size() > 30) {
      splot_frame_times_.erase(splot_frame_times_.begin());
    }

    double avg_ms = 0;
    double min_ms = 1e9;
    double max_ms = 0;
    for (double t : splot_frame_times_) {
      avg_ms += t;
      min_ms = std::min(min_ms, t);
      max_ms = std::max(max_ms, t);
    }
    avg_ms /= static_cast<double>(splot_frame_times_.size());
    double fps = avg_ms > 0 ? 1000.0 / avg_ms : 0;

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1);
    oss << "Splot: " << avg_ms << " ms/frame (" << fps << " FPS) | "
        << "min=" << min_ms << " max=" << max_ms;
    splot_fps_label_->setText(QString::fromStdString(oss.str()));
  }

  void updatePointsLabel() {
    std::ostringstream oss;
    oss << "Points: " << num_points_ << " | Decimation: " << (decimation_enabled ? "ON" : "OFF")
        << " | " << (running_ ? "RUNNING" : "PAUSED");
    points_label_->setText(QString::fromStdString(oss.str()));

    splot_header_->setText(
        QString("Splot (GPU Accelerated - %1 Mode)").arg(decimation_enabled ? "Decimated" : "Raw"));
  }

  // Data
  size_t num_points_ = 100000;
  double time_offset_ = 0.0;
  bool running_ = true;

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
  QSurfaceFormat format;
  format.setVersion(3, 3);
  format.setProfile(QSurfaceFormat::CoreProfile);
  format.setDepthBufferSize(24);
  format.setStencilBufferSize(8);
  QSurfaceFormat::setDefaultFormat(format);

  QApplication app(argc, argv);

  BenchmarkWindow window;
  window.show();

  return app.exec();
}

#include "qwt_splot_benchmark.moc"
