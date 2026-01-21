/**
 * @file 17_curve_tracker.cpp
 * @brief Curve Tracker demo - Find nearest point on curve and show tooltip
 *
 * Demonstrates:
 * - Mouse tracking to find closest point on curve
 * - Dynamic PlotMarker at tracked point
 * - Dynamic PlotText tooltip showing curve name, time, and value
 * - Binary search for efficient point lookup
 *
 * Controls:
 * - Mouse move: Track nearest point on curve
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

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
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

// Curve data
struct Curve {
    std::string name;
    std::vector<double> x;
    std::vector<double> y;
    splot::Color color;
};

std::vector<Curve> curves;

// Tracker state
bool tracker_active = false;
double tracked_x = 0.0;
double tracked_y = 0.0;
std::string tracked_curve_name;
splot::Color tracked_curve_color;
float mouse_x = 0.0F;
float mouse_y = 0.0F;

// Original view for reset
double orig_x_min = 0.0;
double orig_x_max = 10.0;
double orig_y_min = -1.5;
double orig_y_max = 1.5;

int g_fb_width = 800;
int g_fb_height = 600;

float pixelToNdcX(float px) {
    return (px / static_cast<float>(g_fb_width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py) {
    return 1.0F - (py / static_cast<float>(g_fb_height)) * 2.0F;
}

void generateData() {
    // Create a cosine curve
    Curve cos_curve;
    cos_curve.name = "_cos";
    cos_curve.color = splot::Color::rgb(0.2F, 0.5F, 1.0F);

    const size_t num_points = 500;
    cos_curve.x.resize(num_points);
    cos_curve.y.resize(num_points);

    for (size_t i = 0; i < num_points; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(num_points - 1) * 10.0;
        cos_curve.x[i] = t;
        cos_curve.y[i] = std::cos(t);
    }

    curves.push_back(std::move(cos_curve));

    // Create a sine curve
    Curve sin_curve;
    sin_curve.name = "_sin";
    sin_curve.color = splot::Color::rgb(1.0F, 0.4F, 0.2F);

    sin_curve.x.resize(num_points);
    sin_curve.y.resize(num_points);

    for (size_t i = 0; i < num_points; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(num_points - 1) * 10.0;
        sin_curve.x[i] = t;
        sin_curve.y[i] = std::sin(t);
    }

    curves.push_back(std::move(sin_curve));
}

// Find the closest point on a curve to the given X data coordinate
// Returns the index, or -1 if curve is empty
size_t findClosestPointByX(const Curve& curve, double data_x) {
    if (curve.x.empty()) {
        return 0;
    }

    // Binary search for the closest X value
    auto it = std::lower_bound(curve.x.begin(), curve.x.end(), data_x);

    if (it == curve.x.begin()) {
        return 0;
    }
    if (it == curve.x.end()) {
        return curve.x.size() - 1;
    }

    // Check which neighbor is closer
    size_t idx = static_cast<size_t>(it - curve.x.begin());
    double diff_right = std::abs(curve.x[idx] - data_x);
    double diff_left = std::abs(curve.x[idx - 1] - data_x);

    return (diff_left <= diff_right) ? (idx - 1) : idx;
}

// Find the closest curve and point to the mouse position
void updateTracker(float px, float py) {
    // Check if mouse is within plot area
    if (px < static_cast<float>(plot_area.left()) ||
        px > static_cast<float>(plot_area.right()) ||
        py < static_cast<float>(plot_area.top()) ||
        py > static_cast<float>(plot_area.bottom())) {
        tracker_active = false;
        return;
    }

    // Convert pixel to data coordinates
    double data_x = plot_area.pixelToDataX(static_cast<double>(px));

    // Find the closest point across all curves
    double min_dist_sq = 1e30;
    const Curve* closest_curve = nullptr;
    size_t closest_idx = 0;

    for (const auto& curve : curves) {
        size_t idx = findClosestPointByX(curve, data_x);
        if (idx < curve.x.size()) {
            // Calculate distance in pixel space for fair comparison
            double px_curve = plot_area.dataToPixelX(curve.x[idx]);
            double py_curve = plot_area.dataToPixelY(curve.y[idx]);
            double dx = px_curve - static_cast<double>(px);
            double dy = py_curve - static_cast<double>(py);
            double dist_sq = dx * dx + dy * dy;

            if (dist_sq < min_dist_sq) {
                min_dist_sq = dist_sq;
                closest_curve = &curve;
                closest_idx = idx;
            }
        }
    }

    // Only track if within reasonable distance (50 pixels)
    if (closest_curve != nullptr && min_dist_sq < 50.0 * 50.0) {
        tracker_active = true;
        tracked_x = closest_curve->x[closest_idx];
        tracked_y = closest_curve->y[closest_idx];
        tracked_curve_name = closest_curve->name;
        tracked_curve_color = closest_curve->color;
    } else {
        tracker_active = false;
    }
}

void resetView() {
    plot_area.setXRange(orig_x_min, orig_x_max);
    plot_area.setYRange(orig_y_min, orig_y_max);
}

void printControls() {
    std::printf("\n=== Curve Tracker Demo ===\n");
    std::printf("Move mouse over curves to see tracking tooltip\n\n");
    std::printf("Controls:\n");
    std::printf("  Mouse move:        Track nearest point on curve\n");
    std::printf("  Mouse wheel:       Zoom in/out centered on cursor\n");
    std::printf("  Middle mouse drag: Pan the view\n");
    std::printf("  R:                 Reset to original view\n");
    std::printf("  Escape:            Quit\n\n");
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

    // 4. Render curves (clipped to plot area)
    line_renderer.beginBatch();
    for (const auto& curve : curves) {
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

    // 5. Render tracker marker and tooltip (clipped to plot area)
    if (tracker_active) {
        // Draw marker at tracked point
        marker_renderer.beginBatch();
        auto px = static_cast<float>(plot_area.dataToPixelX(tracked_x));
        auto py = static_cast<float>(plot_area.dataToPixelY(tracked_y));
        float ndc_x = pixelToNdcX(px);
        float ndc_y = pixelToNdcY(py);
        marker_renderer.addMarker(ndc_x, ndc_y, 10.0F,
                                  splot::Color::black(), splot::MarkerShape::Circle);
        marker_renderer.draw(g_fb_width, g_fb_height);

        // Draw tooltip text
        // Format: "name: _cos\ntime: 3.620\nvalue: 0.119"
        char buf[128];
        std::snprintf(buf, sizeof(buf), "name: %s", tracked_curve_name.c_str());
        std::string name_line = buf;
        std::snprintf(buf, sizeof(buf), "time:%.3f", tracked_x);
        std::string time_line = buf;
        std::snprintf(buf, sizeof(buf), "value: %.3f", tracked_y);
        std::string value_line = buf;

        // Position tooltip to the right and slightly above the point
        float tooltip_x = px + 15.0F;
        float tooltip_y = py - 10.0F;

        // Draw background box border
        line_renderer.beginBatch();
        float box_width = 120.0F;
        float box_height = 60.0F;
        float padding = 5.0F;

        // Box corners in pixel coords
        float bx0 = tooltip_x - padding;
        float by0 = tooltip_y - padding;
        float bx1 = tooltip_x + box_width + padding;
        float by1 = tooltip_y + box_height + padding;

        // Draw border rectangle
        splot::Color border_color = splot::Color::rgba(0.7F, 0.7F, 0.7F, 1.0F);
        line_renderer.addSegment(pixelToNdcX(bx0), pixelToNdcY(by0),
                                 pixelToNdcX(bx1), pixelToNdcY(by0), border_color, 1.0F);
        line_renderer.addSegment(pixelToNdcX(bx1), pixelToNdcY(by0),
                                 pixelToNdcX(bx1), pixelToNdcY(by1), border_color, 1.0F);
        line_renderer.addSegment(pixelToNdcX(bx1), pixelToNdcY(by1),
                                 pixelToNdcX(bx0), pixelToNdcY(by1), border_color, 1.0F);
        line_renderer.addSegment(pixelToNdcX(bx0), pixelToNdcY(by1),
                                 pixelToNdcX(bx0), pixelToNdcY(by0), border_color, 1.0F);
        line_renderer.draw(g_fb_width, g_fb_height);

        // Draw text lines
        float font_size = 18.0F;
        float line_height = 20.0F;
        uint32_t text_color = tracked_curve_color.toUint32();

        text_renderer.drawText(name_line.c_str(),
                               tooltip_x, tooltip_y,
                               font_size, text_color,
                               splot::TextAlign::LEFT, splot::TextBaseline::TOP);
        text_renderer.drawText(time_line.c_str(),
                               tooltip_x, tooltip_y + line_height,
                               font_size, text_color,
                               splot::TextAlign::LEFT, splot::TextBaseline::TOP);
        text_renderer.drawText(value_line.c_str(),
                               tooltip_x, tooltip_y + line_height * 2,
                               font_size, text_color,
                               splot::TextAlign::LEFT, splot::TextBaseline::TOP);
    }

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
                    std::printf("Reset to original view\n");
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

            // Update tracker
            mouse_x = e->mouse_x;
            mouse_y = e->mouse_y;
            updateTracker(mouse_x, mouse_y);
            break;
        }

        case SAPP_EVENTTYPE_MOUSE_LEAVE:
            tracker_active = false;
            break;

        default:
            break;
    }
}

static void cleanup() {
    curves.clear();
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
    desc.window_title = "Splot - Curve Tracker Demo";
    desc.high_dpi = true;
    desc.logger.func = slog_func;
    return desc;
}
