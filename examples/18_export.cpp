/**
 * @file 18_export.cpp
 * @brief Export demo - Milestone M4.3
 *
 * Demonstrates exporting plots to PNG and JPEG at arbitrary resolutions.
 *
 * Command-line usage:
 *   ./18_export                           # Interactive mode
 *   ./18_export -o output.png             # Export PNG and exit
 *   ./18_export -o output.jpg             # Export JPEG and exit
 *   ./18_export -o out.png -w 1920 -h 1080  # Export at specific resolution
 *   ./18_export -o out.jpg -q 85          # JPEG with quality 85
 *
 * Interactive controls:
 * - E: Export to PNG (1920x1080)
 * - J: Export to JPEG (1920x1080, quality 90)
 * - 1: Export to PNG (800x600 - window size)
 * - 2: Export to PNG (3840x2160 - 4K)
 * - Mouse wheel: Zoom in/out
 * - Middle mouse drag: Pan
 * - R: Reset view
 * - Escape: Quit
 */

// Include CLI11 BEFORE Sokol to avoid macro conflicts
// Suppress deprecation warning for std::wstring_convert used by CLI11
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#include <cli11/CLI11.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#define SOKOL_IMPL
#define SOKOL_NO_ENTRY  // We define our own main() to use CLI11
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_axis.h"
#include "splot/plot_exporter.h"
#include "splot/plot_grid.h"
#include "splot/plot_magnifier.h"
#include "splot/plot_panner.h"
#include "splot/renderer.h"
#include "splot/sokol_adapter.h"
#include "splot/text_renderer.h"

namespace {

struct AppState {
    splot::Renderer renderer;
    splot::LineRenderer line_renderer;
    splot::TextRenderer text_renderer;
    splot::MarkerRenderer marker_renderer;
    splot::PlotArea plot_area;
    splot::PlotExporter exporter;

    std::unique_ptr<splot::PlotAxis> left_axis;
    std::unique_ptr<splot::PlotAxis> bottom_axis;
    std::unique_ptr<splot::PlotGrid> grid;
    splot::PlotMagnifier* magnifier = nullptr;
    splot::PlotPanner* panner = nullptr;

    // Curve data
    std::vector<double> curve1_x, curve1_y;
    std::vector<double> curve2_x, curve2_y;
    std::vector<double> curve3_x, curve3_y;

    // View bounds
    double orig_x_min = 0.0;
    double orig_x_max = 10.0;
    double orig_y_min = -2.0;
    double orig_y_max = 2.0;

    int fb_width = 800;
    int fb_height = 600;
    int export_count = 0;
    int frame_count = 0;

    // CLI options
    std::string output_file;
    int export_width = 1920;
    int export_height = 1080;
    int jpeg_quality = 90;
    bool export_mode = false;
};

AppState state;

float pixelToNdcX(float px, int width) {
    return (px / static_cast<float>(width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py, int height) {
    return 1.0F - (py / static_cast<float>(height)) * 2.0F;
}

void generateData() {
    const size_t num_points = 500;

    state.curve1_x.resize(num_points);
    state.curve1_y.resize(num_points);
    state.curve2_x.resize(num_points);
    state.curve2_y.resize(num_points);
    state.curve3_x.resize(num_points);
    state.curve3_y.resize(num_points);

    for (size_t i = 0; i < num_points; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(num_points - 1) * 10.0;
        state.curve1_x[i] = t;
        state.curve1_y[i] = std::sin(t);

        state.curve2_x[i] = t;
        state.curve2_y[i] = std::cos(t) * 0.8;

        state.curve3_x[i] = t;
        state.curve3_y[i] = std::sin(t * 2.0) * 0.5 + std::cos(t * 0.5) * 0.3;
    }
}

void renderCurve(const std::vector<double>& xs, const std::vector<double>& ys,
                 const splot::Color& color, float line_width,
                 int canvas_width, int canvas_height) {
    for (size_t i = 0; i + 1 < xs.size(); ++i) {
        auto px0 = static_cast<float>(state.plot_area.dataToPixelX(xs[i]));
        auto py0 = static_cast<float>(state.plot_area.dataToPixelY(ys[i]));
        auto px1 = static_cast<float>(state.plot_area.dataToPixelX(xs[i + 1]));
        auto py1 = static_cast<float>(state.plot_area.dataToPixelY(ys[i + 1]));

        state.line_renderer.addSegment(
            pixelToNdcX(px0, canvas_width), pixelToNdcY(py0, canvas_height),
            pixelToNdcX(px1, canvas_width), pixelToNdcY(py1, canvas_height),
            color, line_width);
    }
}

void renderPlot(int canvas_width, int canvas_height) {
    state.plot_area.setCanvasSize(canvas_width, canvas_height);

    // 1. Render axes (no clipping)
    state.line_renderer.beginBatch();
    state.left_axis->render(state.line_renderer, state.text_renderer, state.plot_area,
                            canvas_width, canvas_height);
    state.bottom_axis->render(state.line_renderer, state.text_renderer, state.plot_area,
                              canvas_width, canvas_height);
    state.line_renderer.draw(canvas_width, canvas_height);

    // 2. Apply scissor clipping
    splot::adapters::applyPlotAreaClip(state.plot_area);

    // 3. Render grid
    state.line_renderer.beginBatch();
    state.grid->render(state.line_renderer, state.plot_area, canvas_width, canvas_height);
    state.line_renderer.draw(canvas_width, canvas_height);

    // 4. Render curves
    state.line_renderer.beginBatch();
    renderCurve(state.curve1_x, state.curve1_y, splot::Color::rgb(0.2F, 0.6F, 0.9F), 2.5F,
                canvas_width, canvas_height);
    renderCurve(state.curve2_x, state.curve2_y, splot::Color::rgb(0.9F, 0.3F, 0.3F), 2.5F,
                canvas_width, canvas_height);
    renderCurve(state.curve3_x, state.curve3_y, splot::Color::rgb(0.3F, 0.8F, 0.3F), 2.5F,
                canvas_width, canvas_height);
    state.line_renderer.draw(canvas_width, canvas_height);

    // 5. Clear scissor
    splot::adapters::clearPlotAreaClip(canvas_width, canvas_height);

    // 6. Flush text
    state.text_renderer.flush(canvas_width, canvas_height);
}

void resetView() {
    state.plot_area.setXRange(state.orig_x_min, state.orig_x_max);
    state.plot_area.setYRange(state.orig_y_min, state.orig_y_max);
}

bool hasEnding(const std::string& str, const std::string& ending) {
    if (ending.size() > str.size()) return false;
    return std::equal(ending.rbegin(), ending.rend(), str.rbegin(),
                      [](char a, char b) { return std::tolower(a) == std::tolower(b); });
}

bool doExport(const std::string& filename, int width, int height, int quality) {
    bool is_jpeg = hasEnding(filename, ".jpg") || hasEnding(filename, ".jpeg");

    if (is_jpeg) {
        std::printf("Exporting to %s (%dx%d, quality %d)...\n",
                    filename.c_str(), width, height, quality);
        bool success = state.exporter.exportJPEG(filename, width, height, renderPlot, quality);
        if (success) {
            std::printf("Successfully exported %s\n", filename.c_str());
        } else {
            std::printf("Failed to export %s\n", filename.c_str());
        }
        return success;
    } else {
        std::printf("Exporting to %s (%dx%d)...\n", filename.c_str(), width, height);
        bool success = state.exporter.exportPNG(filename, width, height, renderPlot);
        if (success) {
            std::printf("Successfully exported %s\n", filename.c_str());
        } else {
            std::printf("Failed to export %s\n", filename.c_str());
        }
        return success;
    }
}

void doInteractiveExportPNG(int width, int height) {
    char filename[256];
    std::snprintf(filename, sizeof(filename), "export_%d_%dx%d.png",
                  ++state.export_count, width, height);
    doExport(filename, width, height, 90);
}

void doInteractiveExportJPEG(int width, int height, int quality) {
    char filename[256];
    std::snprintf(filename, sizeof(filename), "export_%d_%dx%d_q%d.jpg",
                  ++state.export_count, width, height, quality);
    doExport(filename, width, height, quality);
}

void printControls() {
    std::printf("\n=== Export Demo (M4.3) ===\n");
    std::printf("Demonstrating PlotExporter for PNG/JPEG export\n");
    std::printf("\nExport controls:\n");
    std::printf("  E: Export to PNG (1920x1080 - Full HD)\n");
    std::printf("  J: Export to JPEG (1920x1080, quality 90)\n");
    std::printf("  1: Export to PNG (800x600 - window size)\n");
    std::printf("  2: Export to PNG (3840x2160 - 4K)\n");
    std::printf("\nView controls:\n");
    std::printf("  Mouse wheel:       Zoom in/out\n");
    std::printf("  Middle mouse drag: Pan\n");
    std::printf("  R:                 Reset view\n");
    std::printf("  Escape:            Quit\n\n");
}

}  // namespace

static void init() {
    sg_desc desc = {};
    desc.environment = sglue_environment();
    desc.logger.func = slog_func;
    sg_setup(&desc);

    state.renderer.init();
    state.line_renderer.init();
    state.text_renderer.init();
    state.marker_renderer.init();

    generateData();

    state.plot_area.setCanvasSize(800, 600);
    state.plot_area.setMargins(60, 20, 20, 40);
    state.plot_area.setXRange(state.orig_x_min, state.orig_x_max);
    state.plot_area.setYRange(state.orig_y_min, state.orig_y_max);

    state.left_axis = std::make_unique<splot::PlotAxis>(
        splot::AxisPosition::LEFT, &state.plot_area.yScaleMap());
    state.bottom_axis = std::make_unique<splot::PlotAxis>(
        splot::AxisPosition::BOTTOM, &state.plot_area.xScaleMap());

    state.grid = std::make_unique<splot::PlotGrid>(
        &state.plot_area.xScaleMap(), &state.plot_area.yScaleMap());

    state.magnifier = new splot::PlotMagnifier(state.plot_area);
    state.panner = new splot::PlotPanner(state.plot_area);

    state.exporter.setBackgroundColor(splot::Color::white());

    if (!state.export_mode) {
        printControls();
    }
}

static void frame() {
    state.fb_width = sapp_width();
    state.fb_height = sapp_height();

    state.renderer.setClearColor(splot::Color::white());
    state.renderer.beginFrame();

    renderPlot(state.fb_width, state.fb_height);

    state.renderer.endFrame();

    // Handle CLI export mode - export after first frame renders
    ++state.frame_count;
    if (state.export_mode && state.frame_count == 2) {
        bool success = doExport(state.output_file, state.export_width,
                                state.export_height, state.jpeg_quality);
        std::exit(success ? 0 : 1);
    }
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
                    std::printf("Reset view\n");
                    break;
                case SAPP_KEYCODE_E:
                    doInteractiveExportPNG(1920, 1080);
                    break;
                case SAPP_KEYCODE_J:
                    doInteractiveExportJPEG(1920, 1080, 90);
                    break;
                case SAPP_KEYCODE_1:
                    doInteractiveExportPNG(800, 600);
                    break;
                case SAPP_KEYCODE_2:
                    doInteractiveExportPNG(3840, 2160);
                    break;
                default:
                    break;
            }
            break;

        case SAPP_EVENTTYPE_MOUSE_SCROLL: {
            splot::ScrollEvent scroll_evt = splot::adapters::fromSokol(e);
            state.magnifier->onScroll(scroll_evt);
            break;
        }

        case SAPP_EVENTTYPE_MOUSE_DOWN:
        case SAPP_EVENTTYPE_MOUSE_UP: {
            splot::MouseButtonEvent btn_evt = splot::adapters::mouseButtonFromSokol(e);
            state.panner->onMouseButton(btn_evt);
            break;
        }

        case SAPP_EVENTTYPE_MOUSE_MOVE: {
            splot::MouseMoveEvent move_evt = splot::adapters::mouseMoveFromSokol(e);
            state.panner->onMouseMove(move_evt);
            break;
        }

        default:
            break;
    }
}

static void cleanup() {
    delete state.panner;
    delete state.magnifier;
    state.grid.reset();
    state.left_axis.reset();
    state.bottom_axis.reset();
    state.marker_renderer.shutdown();
    state.text_renderer.shutdown();
    state.line_renderer.shutdown();
    state.renderer.shutdown();
    sg_shutdown();
}

int main(int argc, char* argv[]) {
    CLI::App app{"Export Demo - Export plots to PNG/JPEG at arbitrary resolutions"};

    app.add_option("-o,--output", state.output_file,
                   "Export to file and exit (PNG or JPEG based on extension)");
    app.add_option("-w,--width", state.export_width, "Export width in pixels")
        ->default_val(1920);
    app.add_option("--height", state.export_height, "Export height in pixels")
        ->default_val(1080);
    app.add_option("-q,--quality", state.jpeg_quality, "JPEG quality (1-100)")
        ->default_val(90)
        ->check(CLI::Range(1, 100));

    try {
        app.parse(argc, argv);
    } catch (const CLI::ParseError& e) {
        return app.exit(e);
    }

    // Enable export mode if output file specified
    if (!state.output_file.empty()) {
        state.export_mode = true;
        std::printf("Export mode: %s (%dx%d)\n", state.output_file.c_str(),
                    state.export_width, state.export_height);
    }

    sapp_desc desc = {};
    desc.init_cb = init;
    desc.frame_cb = frame;
    desc.cleanup_cb = cleanup;
    desc.event_cb = event;
    desc.width = 800;
    desc.height = 600;
    desc.window_title = "Splot - Export Demo (M4.3)";
    desc.high_dpi = true;
    desc.logger.func = slog_func;

    sapp_run(&desc);
    return 0;
}
