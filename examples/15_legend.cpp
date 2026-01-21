/**
 * @file 15_legend.cpp
 * @brief Legend demo - Milestone M4.1
 *
 * Demonstrates:
 * - PlotLegend: In-canvas legend with color swatches
 * - LegendItem: Click callback to toggle curve visibility
 * - Visual feedback: Gray text for hidden curves
 *
 * Controls:
 * - Click legend item: Toggle curve visibility
 * - Mouse wheel over legend: Increase/decrease font size
 * - Mouse wheel elsewhere: Zoom in/out centered on cursor
 * - Middle mouse drag: Pan the view
 * - L: Cycle legend position (TopRight/TopLeft/BottomRight/BottomLeft/Floating)
 * - D: Toggle draggable mode (Floating position)
 * - R: Reset to original view
 * - Escape: Quit
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/legend_item.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_axis.h"
#include "splot/plot_grid.h"
#include "splot/plot_legend.h"
#include "splot/plot_magnifier.h"
#include "splot/plot_panner.h"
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
splot::PlotLegend legend;

// Curve data
struct CurveData {
    std::vector<double> x;
    std::vector<double> y;
    splot::Color color;
    std::string name;
    bool visible = true;
};

std::vector<CurveData> curves;
std::vector<std::shared_ptr<splot::LegendItem>> legend_items;

// Original view for reset
double orig_x_min = 0.0;
double orig_x_max = 0.0;
double orig_y_min = 0.0;
double orig_y_max = 0.0;

int g_fb_width = 800;
int g_fb_height = 600;

// Legend position cycling
int position_idx = 0;
const char* position_names[] = {"TopRight", "TopLeft", "BottomRight", "BottomLeft", "Floating"};
splot::LegendPosition positions[] = {
    splot::LegendPosition::TopRight,
    splot::LegendPosition::TopLeft,
    splot::LegendPosition::BottomRight,
    splot::LegendPosition::BottomLeft,
    splot::LegendPosition::Floating
};

float pixelToNdcX(float px) {
    return (px / static_cast<float>(g_fb_width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py) {
    return 1.0F - (py / static_cast<float>(g_fb_height)) * 2.0F;
}

void generateData() {
    const size_t num_points = 500;
    const double pi = 3.14159265359;

    // Curve 1: sin(x)
    CurveData sin_curve;
    sin_curve.name = "sin(x)";
    sin_curve.color = splot::Color::rgb(1.0F, 0.4F, 0.2F);  // Orange-red
    sin_curve.x.resize(num_points);
    sin_curve.y.resize(num_points);
    for (size_t i = 0; i < num_points; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(num_points - 1) * 4.0 * pi;
        sin_curve.x[i] = t;
        sin_curve.y[i] = std::sin(t);
    }
    curves.push_back(std::move(sin_curve));

    // Curve 2: cos(x)
    CurveData cos_curve;
    cos_curve.name = "cos(x)";
    cos_curve.color = splot::Color::rgb(0.2F, 0.6F, 1.0F);  // Blue
    cos_curve.x.resize(num_points);
    cos_curve.y.resize(num_points);
    for (size_t i = 0; i < num_points; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(num_points - 1) * 4.0 * pi;
        cos_curve.x[i] = t;
        cos_curve.y[i] = std::cos(t);
    }
    curves.push_back(std::move(cos_curve));

    // Curve 3: sin(2x) * 0.5
    CurveData harmonic_curve;
    harmonic_curve.name = "sin(2x)*0.5";
    harmonic_curve.color = splot::Color::rgb(0.2F, 0.8F, 0.4F);  // Green
    harmonic_curve.x.resize(num_points);
    harmonic_curve.y.resize(num_points);
    for (size_t i = 0; i < num_points; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(num_points - 1) * 4.0 * pi;
        harmonic_curve.x[i] = t;
        harmonic_curve.y[i] = std::sin(2.0 * t) * 0.5;
    }
    curves.push_back(std::move(harmonic_curve));

    orig_x_min = 0.0;
    orig_x_max = 4.0 * pi;
    orig_y_min = -1.2;
    orig_y_max = 1.2;
}

void resetView() {
    plot_area.setXRange(orig_x_min, orig_x_max);
    plot_area.setYRange(orig_y_min, orig_y_max);
}

void printControls() {
    printf("\n=== Legend Demo (M4.1) ===\n");
    printf("Demonstrating in-canvas legend with click-to-hide functionality\n");
    printf("\nControls:\n");
    printf("  Click legend item:       Toggle curve visibility\n");
    printf("  Mouse wheel over legend: Increase/decrease font size\n");
    printf("  Mouse wheel elsewhere:   Zoom in/out centered on cursor\n");
    printf("  Middle mouse drag:       Pan the view\n");
    printf("  L:                       Cycle legend position (%s)\n", position_names[position_idx]);
    printf("  D:                       Toggle draggable mode (Floating)\n");
    printf("  R:                       Reset to original view\n");
    printf("  Escape:                  Quit\n\n");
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

    // Setup legend
    legend.setPosition(splot::LegendPosition::TopRight);
    legend.setVisible(true);

    // Add curves to legend with click callbacks
    for (size_t i = 0; i < curves.size(); ++i) {
        auto& curve = curves[i];
        auto item = legend.addItem(curve.name, curve.color);

        // Click callback: toggle visibility and update text color
        item->setOnClicked([i, item]() {
            curves[i].visible = !curves[i].visible;
            if (curves[i].visible) {
                item->setTextColor(splot::Color::black());
                printf("Curve '%s' shown\n", curves[i].name.c_str());
            } else {
                item->setTextColor(splot::Color::gray());
                printf("Curve '%s' hidden\n", curves[i].name.c_str());
            }
        });

        legend_items.push_back(item);
    }

    printControls();
}

static void frame() {
    g_fb_width = sapp_width();
    g_fb_height = sapp_height();

    plot_area.setCanvasSize(g_fb_width, g_fb_height);

    renderer.setClearColor(splot::Color::white());
    renderer.beginFrame();

    // 1. Render axes first (no clipping - they render in margin areas)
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

    // 4. Render curves (clipped to plot area)
    line_renderer.beginBatch();
    marker_renderer.beginBatch();

    for (const auto& curve : curves) {
        if (!curve.visible) {
            continue;
        }

        for (size_t i = 0; i + 1 < curve.x.size(); ++i) {
            auto px0 = static_cast<float>(plot_area.dataToPixelX(curve.x[i]));
            auto py0 = static_cast<float>(plot_area.dataToPixelY(curve.y[i]));
            auto px1 = static_cast<float>(plot_area.dataToPixelX(curve.x[i + 1]));
            auto py1 = static_cast<float>(plot_area.dataToPixelY(curve.y[i + 1]));

            line_renderer.addSegment(
                pixelToNdcX(px0), pixelToNdcY(py0),
                pixelToNdcX(px1), pixelToNdcY(py1),
                curve.color, 2.0F);
        }
    }

    line_renderer.draw(g_fb_width, g_fb_height);
    marker_renderer.draw(g_fb_width, g_fb_height);

    // 5. Reset scissor to full canvas
    splot::adapters::clearPlotAreaClip(g_fb_width, g_fb_height);

    // 6. Render legend (on top of everything)
    line_renderer.beginBatch();
    marker_renderer.beginBatch();
    legend.render(line_renderer, marker_renderer, text_renderer, plot_area, g_fb_width, g_fb_height);
    line_renderer.draw(g_fb_width, g_fb_height);
    marker_renderer.draw(g_fb_width, g_fb_height);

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
                case SAPP_KEYCODE_L:
                    position_idx = (position_idx + 1) % 5;
                    legend.setPosition(positions[position_idx]);
                    printf("Legend position: %s\n", position_names[position_idx]);
                    break;
                case SAPP_KEYCODE_D:
                    legend.setPosition(splot::LegendPosition::Floating);
                    position_idx = 4;
                    printf("Legend position: Floating (drag to move)\n");
                    break;
                default:
                    break;
            }
            break;

        case SAPP_EVENTTYPE_MOUSE_SCROLL: {
            splot::ScrollEvent scroll_evt = splot::adapters::fromSokol(e);
            // Try legend first (font size), then magnifier (zoom)
            if (!legend.onScroll(scroll_evt)) {
                magnifier->onScroll(scroll_evt);
            }
            break;
        }

        case SAPP_EVENTTYPE_MOUSE_DOWN:
        case SAPP_EVENTTYPE_MOUSE_UP: {
            splot::MouseButtonEvent btn_evt = splot::adapters::mouseButtonFromSokol(e);
            // Try legend first, then panner
            if (!legend.onMouseButton(btn_evt)) {
                panner->onMouseButton(btn_evt);
            }
            break;
        }

        case SAPP_EVENTTYPE_MOUSE_MOVE: {
            splot::MouseMoveEvent move_evt = splot::adapters::mouseMoveFromSokol(e);
            if (!legend.onMouseMove(move_evt)) {
                panner->onMouseMove(move_evt);
            }
            break;
        }

        default:
            break;
    }
}

static void cleanup() {
    legend_items.clear();
    legend.clear();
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
    desc.window_title = "Splot - Legend Demo (M4.1)";
    desc.high_dpi = true;
    desc.logger.func = slog_func;
    return desc;
}
