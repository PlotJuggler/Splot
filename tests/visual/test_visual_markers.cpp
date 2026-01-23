/**
 * @file test_visual_markers.cpp
 * @brief Visual regression test for marker shapes
 *
 * Tests all 6 marker shapes: Circle, Square, Diamond, Triangle, Cross, Plus
 * At multiple sizes (small, medium, large)
 */

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#include <CLI11.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include <cstdio>
#include <string>

#define SOKOL_IMPL
#define SOKOL_NO_ENTRY
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/curve_attributes.h"
#include "splot/marker_renderer.h"
#include "splot/plot_exporter.h"
#include "splot/renderer.h"

namespace {

struct TestState {
  splot::Renderer renderer;
  splot::MarkerRenderer marker_renderer;
  splot::PlotExporter exporter;

  std::string output_path;
  int export_width = 1920;
  int export_height = 1080;
  int frame_count = 0;
  bool done = false;
};

TestState g_state;

const splot::MarkerShape kShapes[6] = { splot::MarkerShape::Circle,  splot::MarkerShape::Square,
                                        splot::MarkerShape::Diamond, splot::MarkerShape::Triangle,
                                        splot::MarkerShape::Cross,   splot::MarkerShape::Plus };

const splot::Color kColors[6] = {
  splot::Color::rgb(0.2F, 0.4F, 0.8F),  // Blue
  splot::Color::rgb(0.8F, 0.2F, 0.2F),  // Red
  splot::Color::rgb(0.2F, 0.7F, 0.2F),  // Green
  splot::Color::rgb(0.8F, 0.5F, 0.0F),  // Orange
  splot::Color::rgb(0.6F, 0.2F, 0.8F),  // Purple
  splot::Color::rgb(0.0F, 0.6F, 0.6F),  // Teal
};

float toNdcX(float px, int width) {
  return (px / static_cast<float>(width)) * 2.0F - 1.0F;
}

float toNdcY(float py, int height) {
  return 1.0F - (py / static_cast<float>(height)) * 2.0F;
}

void renderTestPattern(int canvas_width, int canvas_height) {
  g_state.marker_renderer.beginBatch();

  const float margin = 80.0F;
  const float sizes[] = { 6.0F, 12.0F, 20.0F };  // Small, medium, large
  const int num_sizes = 3;
  const int num_shapes = 6;

  const float col_spacing =
      (static_cast<float>(canvas_width) - 2.0F * margin) / static_cast<float>(num_shapes - 1);
  const float row_spacing =
      (static_cast<float>(canvas_height) - 2.0F * margin) / static_cast<float>(num_sizes - 1);

  // Render markers in a grid: rows = sizes, cols = shapes
  for (int row = 0; row < num_sizes; ++row) {
    float y = margin + static_cast<float>(row) * row_spacing;
    float size = sizes[row];

    for (int col = 0; col < num_shapes; ++col) {
      float x = margin + static_cast<float>(col) * col_spacing;

      float ndc_x = toNdcX(x, canvas_width);
      float ndc_y = toNdcY(y, canvas_height);

      g_state.marker_renderer.addMarker(splot::Point2F(ndc_x, ndc_y), size, kColors[col],
                                        kShapes[col]);
    }
  }

  g_state.marker_renderer.draw(canvas_width, canvas_height);
}

void init() {
  sg_desc desc = {};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  g_state.renderer.init();
  g_state.marker_renderer.init();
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
  g_state.marker_renderer.shutdown();
  g_state.renderer.shutdown();
  sg_shutdown();
}

void event(const sapp_event* /*e*/) {
}

}  // namespace

int main(int argc, char* argv[]) {
  CLI::App app{ "Visual test: Marker shapes" };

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
  desc.window_title = "Visual Test: Markers";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return g_state.done ? 0 : 1;
}
