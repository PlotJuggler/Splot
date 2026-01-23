/**
 * @file test_visual_large_batch.cpp
 * @brief Visual test proving LineRenderer handles batches exceeding GPU buffer limit
 *
 * Renders 200,000 line segments (2x the 100K GPU buffer limit) in a single
 * beginBatch/draw cycle. The LineRenderer automatically splits into multiple
 * draw calls. If this fails, the bottom portion of the image would be blank.
 *
 * The test draws horizontal lines filling the viewport from top to bottom,
 * with a color gradient from blue (top) to red (bottom). Every segment must
 * render for the test to pass.
 */

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#include <CLI11.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include <cmath>
#include <cstdio>
#include <string>

#define SOKOL_IMPL
#define SOKOL_NO_ENTRY
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/line_renderer.h"
#include "splot/plot_exporter.h"
#include "splot/renderer.h"

namespace {

// 200K segments = 2x the GPU buffer limit (100K)
constexpr size_t kNumSegments = 200000;

struct TestState {
  splot::Renderer renderer;
  splot::LineRenderer line_renderer;
  splot::PlotExporter exporter;

  std::string output_path;
  int export_width = 1920;
  int export_height = 1080;
  int frame_count = 0;
  bool done = false;
};

TestState g_state;

float toNdcX(float px, int width) {
  return (px / static_cast<float>(width)) * 2.0F - 1.0F;
}

float toNdcY(float py, int height) {
  return 1.0F - (py / static_cast<float>(height)) * 2.0F;
}

void renderTestPattern(int canvas_width, int canvas_height) {
  g_state.line_renderer.beginBatch();

  const float margin = 20.0F;
  const float x_start = margin;
  const float x_end = static_cast<float>(canvas_width) - margin;
  const float y_start = margin;
  const float y_end = static_cast<float>(canvas_height) - margin;
  const float y_range = y_end - y_start;

  // Draw 200K horizontal lines, evenly distributed from top to bottom.
  // Color gradient: blue at top -> red at bottom.
  for (size_t i = 0; i < kNumSegments; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kNumSegments - 1);
    float y = y_start + t * y_range;

    // Add small sine wave offset to make lines distinguishable
    float x_offset = std::sin(t * 50.0F * 3.14159265F) * 30.0F;

    splot::Color color = splot::Color::rgb(t, 0.2F, 1.0F - t);

    g_state.line_renderer.addSegment(
        splot::Point2F(toNdcX(x_start + x_offset, canvas_width), toNdcY(y, canvas_height)),
        splot::Point2F(toNdcX(x_end + x_offset, canvas_width), toNdcY(y, canvas_height)), color,
        1.0F);
  }

  g_state.line_renderer.draw(canvas_width, canvas_height);
}

void init() {
  sg_desc desc = {};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  g_state.renderer.init();
  g_state.line_renderer.init();
  g_state.exporter.setBackgroundColor(splot::Color::white());
}

void frame() {
  g_state.renderer.setClearColor(splot::Color::white());
  g_state.renderer.beginFrame();
  renderTestPattern(sapp_width(), sapp_height());
  g_state.renderer.endFrame();

  ++g_state.frame_count;
  if (g_state.frame_count == 2 && !g_state.done) {
    g_state.done = true;

    bool success = g_state.exporter.exportPNG(g_state.output_path, g_state.export_width,
                                              g_state.export_height, renderTestPattern);

    if (success) {
      std::printf("Exported: %s\n", g_state.output_path.c_str());
    } else {
      std::fprintf(stderr, "Failed to export: %s\n", g_state.output_path.c_str());
    }

    sapp_quit();
  }
}

void cleanup() {
  g_state.line_renderer.shutdown();
  g_state.renderer.shutdown();
  sg_shutdown();
}

void event(const sapp_event* /*e*/) {
}

}  // namespace

int main(int argc, char* argv[]) {
  CLI::App app{ "Visual test: Large batch (200K segments, 2x buffer limit)" };

  app.add_option("-o,--output", g_state.output_path, "Output PNG path")->required();
  app.add_option("-w,--width", g_state.export_width, "Export width")->default_val(1920);
  app.add_option("--height", g_state.export_height, "Export height")->default_val(1080);

  try {
    app.parse(argc, argv);
  } catch (const CLI::ParseError& e) {
    return app.exit(e);
  }

  sapp_desc desc = {};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 800;
  desc.height = 600;
  desc.window_title = "Visual Test: Large Batch";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return g_state.done ? 0 : 1;
}
