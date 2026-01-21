/**
 * @file main.cpp
 * @brief Qt5 application demonstrating QSplotWidget with full plotting
 *
 * This example shows how to embed Splot's GPU-accelerated rendering
 * inside a Qt5 application using QSplotWidget.
 *
 * Build with: cmake -DSPLOT_WITH_QT=ON ..
 */

#include "splot/qsplot_widget.h"

#include "splot/color.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_axis.h"
#include "splot/plot_grid.h"
#include "splot/text_renderer.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QPushButton>
#include <QSurfaceFormat>
#include <QVBoxLayout>

#include <cmath>
#include <vector>

// Sokol for scissor clipping (included via splot_qt)
#include "sokol_gfx.h"

namespace {

// Curve data
std::vector<double> curve1_x, curve1_y;
std::vector<double> curve2_x, curve2_y;
std::vector<double> curve3_x, curve3_y;

// Plot components (created after GL init)
std::unique_ptr<splot::PlotAxis> left_axis;
std::unique_ptr<splot::PlotAxis> bottom_axis;
std::unique_ptr<splot::PlotGrid> grid;

// Convert pixel to NDC
float pixelToNdcX(float px, int width) {
    return (px / static_cast<float>(width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py, int height) {
    return 1.0F - (py / static_cast<float>(height)) * 2.0F;
}

void generateData() {
    const size_t num_points = 500;

    curve1_x.resize(num_points);
    curve1_y.resize(num_points);
    curve2_x.resize(num_points);
    curve2_y.resize(num_points);
    curve3_x.resize(num_points);
    curve3_y.resize(num_points);

    for (size_t i = 0; i < num_points; ++i) {
        double t =
            static_cast<double>(i) / static_cast<double>(num_points - 1) * 10.0;
        curve1_x[i] = t;
        curve1_y[i] = std::sin(t);

        curve2_x[i] = t;
        curve2_y[i] = std::cos(t) * 0.8;

        curve3_x[i] = t;
        curve3_y[i] = std::sin(t * 2.0) * 0.5 + std::cos(t * 0.5) * 0.3;
    }
}

void renderCurve(const std::vector<double>& xs, const std::vector<double>& ys,
                 const splot::Color& color, float line_width,
                 splot::PlotArea& area, splot::LineRenderer& lines,
                 int canvas_width, int canvas_height) {
    for (size_t i = 0; i + 1 < xs.size(); ++i) {
        auto px0 = static_cast<float>(area.dataToPixelX(xs[i]));
        auto py0 = static_cast<float>(area.dataToPixelY(ys[i]));
        auto px1 = static_cast<float>(area.dataToPixelX(xs[i + 1]));
        auto py1 = static_cast<float>(area.dataToPixelY(ys[i + 1]));

        lines.addSegment(pixelToNdcX(px0, canvas_width),
                         pixelToNdcY(py0, canvas_height),
                         pixelToNdcX(px1, canvas_width),
                         pixelToNdcY(py1, canvas_height), color, line_width);
    }
}

void renderPlot(splot::PlotArea& area, splot::LineRenderer& lines,
                splot::TextRenderer& text, splot::MarkerRenderer& /*markers*/,
                int width, int height) {
    area.setCanvasSize(width, height);

    // Initialize axes and grid on first call
    if (!left_axis) {
        left_axis = std::make_unique<splot::PlotAxis>(splot::AxisPosition::LEFT,
                                                      &area.yScaleMap());
        bottom_axis = std::make_unique<splot::PlotAxis>(
            splot::AxisPosition::BOTTOM, &area.xScaleMap());
        grid = std::make_unique<splot::PlotGrid>(&area.xScaleMap(),
                                                 &area.yScaleMap());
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

    // 4. Render curves
    lines.beginBatch();
    renderCurve(curve1_x, curve1_y, splot::Color::rgb(0.2F, 0.6F, 0.9F), 2.5F,
                area, lines, width, height);
    renderCurve(curve2_x, curve2_y, splot::Color::rgb(0.9F, 0.3F, 0.3F), 2.5F,
                area, lines, width, height);
    renderCurve(curve3_x, curve3_y, splot::Color::rgb(0.3F, 0.8F, 0.3F), 2.5F,
                area, lines, width, height);
    lines.draw(width, height);

    // 5. Clear scissor
    sg_apply_scissor_rect(0, 0, width, height, true);

    // 6. Flush text
    text.flush(width, height);
}

}  // namespace

int main(int argc, char* argv[]) {
    // Set OpenGL version before creating QApplication
    QSurfaceFormat format;
    format.setVersion(3, 3);
    format.setProfile(QSurfaceFormat::CoreProfile);
    format.setDepthBufferSize(24);
    format.setStencilBufferSize(8);
    QSurfaceFormat::setDefaultFormat(format);

    QApplication app(argc, argv);

    // Generate curve data
    generateData();

    // Create main window
    QMainWindow window;
    window.setWindowTitle("Splot + Qt5 Integration (M5.1)");
    window.resize(1280, 720);

    // Central widget with layout
    auto* central = new QWidget();
    auto* layout = new QVBoxLayout(central);

    // Info label
    auto* label = new QLabel(
        "QSplotWidget Demo - GPU-accelerated plotting in Qt5\n"
        "Mouse wheel: Zoom | Middle mouse drag: Pan | R: Reset view");
    label->setAlignment(Qt::AlignCenter);
    layout->addWidget(label);

    // Splot rendering widget
    auto* splotWidget = new splot::QSplotWidget();
    splotWidget->setMinimumSize(800, 600);

    // Configure the plot area
    splotWidget->plotArea().setXRange(0.0, 10.0);
    splotWidget->plotArea().setYRange(-2.0, 2.0);
    splotWidget->plotArea().setMargins(60, 20, 20, 40);

    // Set the render callback
    splotWidget->setRenderCallback(renderPlot);

    // Set background color
    splotWidget->setBackgroundColor(1.0F, 1.0F, 1.0F);

    // Start rendering at 60fps
    splotWidget->setTargetFps(60);

    layout->addWidget(splotWidget, 1);

    // Status label for mouse position
    auto* statusLabel = new QLabel("Mouse: -");
    statusLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(statusLabel);

    // Connect signals
    QObject::connect(splotWidget, &splot::QSplotWidget::mouseMoved,
                     [statusLabel](double x, double y) {
                         statusLabel->setText(
                             QString("Mouse: X=%1  Y=%2").arg(x, 0, 'f', 3).arg(y, 0, 'f', 3));
                     });

    QObject::connect(splotWidget, &splot::QSplotWidget::rangeChanged,
                     [](double xMin, double xMax, double yMin, double yMax) {
                         qDebug("Range: X[%f, %f] Y[%f, %f]", xMin, xMax, yMin,
                                yMax);
                     });

    // Control buttons
    auto* buttonLayout = new QHBoxLayout();

    auto* resetBtn = new QPushButton("Reset View");
    QObject::connect(resetBtn, &QPushButton::clicked,
                     [splotWidget]() { splotWidget->resetView(); });
    buttonLayout->addWidget(resetBtn);

    auto* pauseBtn = new QPushButton("Pause");
    QObject::connect(pauseBtn, &QPushButton::clicked,
                     [splotWidget, pauseBtn]() {
                         static bool paused = false;
                         paused = !paused;
                         splotWidget->setTargetFps(paused ? 0 : 60);
                         pauseBtn->setText(paused ? "Resume" : "Pause");
                     });
    buttonLayout->addWidget(pauseBtn);

    auto* closeBtn = new QPushButton("Close");
    QObject::connect(closeBtn, &QPushButton::clicked, &app, &QApplication::quit);
    buttonLayout->addWidget(closeBtn);

    layout->addLayout(buttonLayout);

    window.setCentralWidget(central);
    window.show();

    return app.exec();
}
