/**
 * @file 16_annotations.cpp
 * @brief Annotations demo - Milestone M4.2
 *
 * Demonstrates:
 * - PlotMarker: Point markers, horizontal lines, vertical lines
 * - PlotText: Text labels with optional background
 * - Line styles: Solid, dashed, dotted
 * - Data coordinate anchoring (annotations move with pan/zoom)
 *
 * Controls:
 * - Mouse wheel: Zoom in/out centered on cursor
 * - Middle mouse drag: Pan the view
 * - R: Reset to original view
 * - Escape: Quit
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_axis.h"
#include "splot/plot_grid.h"
#include "splot/plot_magnifier.h"
#include "splot/plot_marker.h"
#include "splot/plot_panner.h"
#include "splot/plot_text.h"
#include "splot/renderer.h"
#include "splot/sokol_adapter.h"
#include "splot/text_renderer.h"

#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

namespace {

splot::Renderer renderer;
splot::LineRenderer line_renderer;
splot::TextRenderer text_renderer;
splot::MarkerRenderer marker_renderer;
splot::PlotArea plot_area;

std::unique_ptr<splot::PlotAxis> left_axis;
std::unique_ptr<splot::PlotAxis> bottom_axis;
std::unique_ptr<splot::PlotGrid> grid;
splot::PlotMagnifier* magnifier = nullptr;
splot::PlotPanner* panner = nullptr;

// Annotations
std::vector<std::unique_ptr<splot::PlotMarker>> markers;
std::vector<std::unique_ptr<splot::PlotText>> texts;

// Curve data
std::vector<double> curve_x;
std::vector<double> curve_y;

// Original view for reset
double orig_x_min = 0.0;
double orig_x_max = 0.0;
double orig_y_min = 0.0;
double orig_y_max = 0.0;

int g_fb_width = 800;
int g_fb_height = 600;

float pixelToNdcX(float px) {
    return (px / static_cast<float>(g_fb_width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py) {
    return 1.0F - (py / static_cast<float>(g_fb_height)) * 2.0F;
}

void generateData() {
    const size_t num_points = 500;
    const double pi = 3.14159265359;

    curve_x.resize(num_points);
    curve_y.resize(num_points);

    // Generate a noisy sine wave with some anomalies
    for (size_t i = 0; i < num_points; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(num_points - 1) * 4.0 * pi;
        curve_x[i] = t;
        curve_y[i] = std::sin(t);

        // Add a spike anomaly at t ≈ 5
        if (t > 4.9 && t < 5.1) {
            curve_y[i] = 2.5;
        }
    }

    orig_x_min = 0.0;
    orig_x_max = 4.0 * pi;
    orig_y_min = -1.5;
    orig_y_max = 3.0;
}

void createAnnotations() {
    // --- Point Markers ---

    // Mark the anomaly spike
    auto anomaly = std::make_unique<splot::PlotMarker>(splot::MarkerType::POINT, 5.0, 2.5);
    anomaly->setShape(splot::MarkerShape::Diamond);
    anomaly->setColor(splot::Color::red());
    anomaly->setSize(14.0F);
    anomaly->setLabel("anomaly");
    markers.push_back(std::move(anomaly));

    // Mark zero crossings
    const double pi = 3.14159265359;
    for (int i = 1; i <= 4; ++i) {
        auto crossing = std::make_unique<splot::PlotMarker>(
            splot::MarkerType::POINT, static_cast<double>(i) * pi, 0.0);
        crossing->setShape(splot::MarkerShape::Circle);
        crossing->setColor(splot::Color::rgb(0.2F, 0.6F, 1.0F));
        crossing->setSize(8.0F);
        markers.push_back(std::move(crossing));
    }

    // --- Horizontal Reference Lines ---

    // Upper threshold line
    auto upper_thresh = std::make_unique<splot::PlotMarker>(splot::MarkerType::HLINE, 0.0, 2.0);
    upper_thresh->setLineStyle(splot::LineStyle::DASHED);
    upper_thresh->setColor(splot::Color::rgba(1.0F, 0.0F, 0.0F, 0.6F));
    upper_thresh->setLineWidth(1.5F);
    upper_thresh->setLabel("upper_threshold");
    markers.push_back(std::move(upper_thresh));

    // Zero baseline
    auto baseline = std::make_unique<splot::PlotMarker>(splot::MarkerType::HLINE, 0.0, 0.0);
    baseline->setLineStyle(splot::LineStyle::SOLID);
    baseline->setColor(splot::Color::rgba(0.3F, 0.3F, 0.3F, 0.4F));
    baseline->setLineWidth(1.0F);
    markers.push_back(std::move(baseline));

    // --- Vertical Reference Lines ---

    // Event marker at t = 5 (anomaly location)
    auto event_line = std::make_unique<splot::PlotMarker>(splot::MarkerType::VLINE, 5.0, 0.0);
    event_line->setLineStyle(splot::LineStyle::DOTTED);
    event_line->setColor(splot::Color::rgba(1.0F, 0.5F, 0.0F, 0.7F));
    event_line->setLineWidth(1.5F);
    markers.push_back(std::move(event_line));

    // Period markers at pi intervals
    for (int i = 1; i <= 4; ++i) {
        auto period = std::make_unique<splot::PlotMarker>(
            splot::MarkerType::VLINE, static_cast<double>(i) * pi, 0.0);
        period->setLineStyle(splot::LineStyle::DOTTED);
        period->setColor(splot::Color::rgba(0.3F, 0.3F, 0.8F, 0.6F));  // Blue, more visible
        period->setLineWidth(1.5F);
        markers.push_back(std::move(period));
    }

    // --- Text Annotations ---

    // Label for the anomaly
    auto anomaly_label = std::make_unique<splot::PlotText>(5.0, 2.7, "Anomaly!");
    anomaly_label->setColor(splot::Color::red());
    anomaly_label->setFontSize(32.0F);
    anomaly_label->setAlign(splot::TextAlign::CENTER);
    anomaly_label->setBaseline(splot::TextBaseline::BOTTOM);
    anomaly_label->setBackgroundEnabled(true);
    anomaly_label->setBackgroundColor(splot::Color::rgba(1.0F, 1.0F, 0.9F, 0.9F));
    anomaly_label->setPadding(6.0F);
    texts.push_back(std::move(anomaly_label));

    // Label for the threshold
    auto thresh_label = std::make_unique<splot::PlotText>(0.3, 2.1, "Threshold");
    thresh_label->setColor(splot::Color::rgba(0.8F, 0.0F, 0.0F, 1.0F));
    thresh_label->setFontSize(24.0F);
    thresh_label->setAlign(splot::TextAlign::LEFT);
    thresh_label->setBaseline(splot::TextBaseline::BOTTOM);
    texts.push_back(std::move(thresh_label));

    // Period labels
    auto pi_label = std::make_unique<splot::PlotText>(pi, -1.3, "π");
    pi_label->setColor(splot::Color::gray());
    pi_label->setFontSize(28.0F);
    pi_label->setAlign(splot::TextAlign::CENTER);
    texts.push_back(std::move(pi_label));

    auto two_pi_label = std::make_unique<splot::PlotText>(2.0 * pi, -1.3, "2π");
    two_pi_label->setColor(splot::Color::gray());
    two_pi_label->setFontSize(28.0F);
    two_pi_label->setAlign(splot::TextAlign::CENTER);
    texts.push_back(std::move(two_pi_label));
}

void resetView() {
    plot_area.setXRange(orig_x_min, orig_x_max);
    plot_area.setYRange(orig_y_min, orig_y_max);
}

void printControls() {
    printf("\n=== Annotations Demo (M4.2) ===\n");
    printf("Demonstrating PlotMarker and PlotText annotations\n");
    printf("\nAnnotations shown:\n");
    printf("  - Red diamond: Anomaly point marker\n");
    printf("  - Blue circles: Zero crossing point markers\n");
    printf("  - Red dashed line: Upper threshold (Y=2.0)\n");
    printf("  - Orange dotted line: Event marker at anomaly\n");
    printf("  - Gray dotted lines: Period markers at π intervals\n");
    printf("  - Text labels: Anomaly and threshold annotations\n");
    printf("\nControls:\n");
    printf("  Mouse wheel:       Zoom in/out centered on cursor\n");
    printf("  Middle mouse drag: Pan the view\n");
    printf("  R:                 Reset to original view\n");
    printf("  Escape:            Quit\n\n");
}

}  // namespace

static void init() {
    sg_desc desc = {};
    desc.environment = sglue_environment();
    desc.logger.func = slog_func;
    sg_setup(&desc);

    renderer.init();
    line_renderer.init();
    text_renderer.init();
    marker_renderer.init();

    generateData();
    createAnnotations();

    // Setup plot area
    plot_area.setCanvasSize(800, 600);
    plot_area.setMargins(60, 20, 20, 40);
    plot_area.setXRange(orig_x_min, orig_x_max);
    plot_area.setYRange(orig_y_min, orig_y_max);

    // Create axes
    left_axis = std::make_unique<splot::PlotAxis>(splot::AxisPosition::LEFT, &plot_area.yScaleMap());
    bottom_axis = std::make_unique<splot::PlotAxis>(splot::AxisPosition::BOTTOM, &plot_area.xScaleMap());

    // Create grid
    grid = std::make_unique<splot::PlotGrid>(&plot_area.xScaleMap(), &plot_area.yScaleMap());

    // Create interaction handlers
    magnifier = new splot::PlotMagnifier(plot_area);
    panner = new splot::PlotPanner(plot_area);

    printControls();
}

static void frame() {
    g_fb_width = sapp_width();
    g_fb_height = sapp_height();

    plot_area.setCanvasSize(g_fb_width, g_fb_height);

    renderer.setClearColor(splot::Color::white());
    renderer.beginFrame();

    // 1. Render axes first (no clipping)
    line_renderer.beginBatch();
    left_axis->render(line_renderer, text_renderer, plot_area, g_fb_width, g_fb_height);
    bottom_axis->render(line_renderer, text_renderer, plot_area, g_fb_width, g_fb_height);
    line_renderer.draw(g_fb_width, g_fb_height);

    // 2. Apply scissor clipping to plot canvas
    splot::adapters::applyPlotAreaClip(plot_area);

    // 3. Render grid (clipped to plot area)
    line_renderer.beginBatch();
    grid->render(line_renderer, plot_area, g_fb_width, g_fb_height);
    line_renderer.draw(g_fb_width, g_fb_height);

    // 4. Render curve (clipped to plot area)
    line_renderer.beginBatch();
    splot::Color curve_color = splot::Color::rgb(0.2F, 0.6F, 0.2F);
    for (size_t i = 0; i + 1 < curve_x.size(); ++i) {
        auto px0 = static_cast<float>(plot_area.dataToPixelX(curve_x[i]));
        auto py0 = static_cast<float>(plot_area.dataToPixelY(curve_y[i]));
        auto px1 = static_cast<float>(plot_area.dataToPixelX(curve_x[i + 1]));
        auto py1 = static_cast<float>(plot_area.dataToPixelY(curve_y[i + 1]));

        line_renderer.addSegment(
            pixelToNdcX(px0), pixelToNdcY(py0),
            pixelToNdcX(px1), pixelToNdcY(py1),
            curve_color, 2.0F);
    }
    line_renderer.draw(g_fb_width, g_fb_height);

    // 5. Render annotations (clipped to plot area)
    line_renderer.beginBatch();
    marker_renderer.beginBatch();

    // Render markers (lines and points)
    for (const auto& marker : markers) {
        marker->render(line_renderer, marker_renderer, plot_area, g_fb_width, g_fb_height);
    }

    line_renderer.draw(g_fb_width, g_fb_height);
    marker_renderer.draw(g_fb_width, g_fb_height);

    // Render text annotations
    line_renderer.beginBatch();
    for (const auto& text : texts) {
        text->render(line_renderer, text_renderer, plot_area, g_fb_width, g_fb_height);
    }
    line_renderer.draw(g_fb_width, g_fb_height);

    // 6. Reset scissor to full canvas
    splot::adapters::clearPlotAreaClip(g_fb_width, g_fb_height);

    text_renderer.flush(g_fb_width, g_fb_height);
    renderer.endFrame();
}

static void event(const sapp_event* e) {
    switch (e->type) {
        case SAPP_EVENTTYPE_KEY_DOWN:
            switch (e->key_code) {
                case SAPP_KEYCODE_ESCAPE:
                    sapp_quit();
                    break;
                case SAPP_KEYCODE_R:
                    resetView();
                    printf("Reset to original view\n");
                    break;
                default:
                    break;
            }
            break;

        case SAPP_EVENTTYPE_MOUSE_SCROLL: {
            splot::ScrollEvent scroll_evt = splot::adapters::fromSokol(e);
            magnifier->onScroll(scroll_evt);
            break;
        }

        case SAPP_EVENTTYPE_MOUSE_DOWN:
        case SAPP_EVENTTYPE_MOUSE_UP: {
            splot::MouseButtonEvent btn_evt = splot::adapters::mouseButtonFromSokol(e);
            panner->onMouseButton(btn_evt);
            break;
        }

        case SAPP_EVENTTYPE_MOUSE_MOVE: {
            splot::MouseMoveEvent move_evt = splot::adapters::mouseMoveFromSokol(e);
            panner->onMouseMove(move_evt);
            break;
        }

        default:
            break;
    }
}

static void cleanup() {
    texts.clear();
    markers.clear();
    delete panner;
    delete magnifier;
    grid.reset();
    left_axis.reset();
    bottom_axis.reset();
    marker_renderer.shutdown();
    text_renderer.shutdown();
    line_renderer.shutdown();
    renderer.shutdown();
    sg_shutdown();
}

sapp_desc sokol_main(int /*argc*/, char* /*argv*/[]) {
    sapp_desc desc = {};
    desc.init_cb = init;
    desc.frame_cb = frame;
    desc.cleanup_cb = cleanup;
    desc.event_cb = event;
    desc.width = 800;
    desc.height = 600;
    desc.window_title = "Splot - Annotations Demo (M4.2)";
    desc.high_dpi = true;
    desc.logger.func = slog_func;
    return desc;
}
