/**
 * @file test_visual_axes.cpp
 * @brief Visual regression test for axis rendering
 *
 * Tests axes at all 4 positions: Left, Right, Top, Bottom
 * With tick marks and labels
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
#include "splot/line_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_axis.h"
#include "splot/plot_exporter.h"
#include "splot/renderer.h"
#include "splot/text_renderer.h"

namespace {

struct TestState {
  splot::Renderer renderer;
  splot::LineRenderer line_renderer;
  splot::TextRenderer text_renderer;
  splot::PlotExporter exporter;
  splot::PlotArea plot_area;

  std::unique_ptr<splot::PlotAxis> axis_left;
  std::unique_ptr<splot::PlotAxis> axis_right;
  std::unique_ptr<splot::PlotAxis> axis_top;
  std::unique_ptr<splot::PlotAxis> axis_bottom;

  std::string output_path;
  int export_width = 1920;
  int export_height = 1080;
  int frame_count = 0;
  bool done = false;
};

TestState g_state;

void renderTestPattern(int canvas_width, int canvas_height) {
  g_state.plot_area.setCanvasSize(canvas_width, canvas_height);
  g_state.plot_area.setMargins(splot::Margins{ 80, 80, 60, 60 });
  g_state.plot_area.setXRange(splot::RangeD(0.0, 100.0));
  g_state.plot_area.setYRange(splot::RangeD(-50.0, 50.0));

  g_state.line_renderer.beginBatch();

  // Set up text rendering projection - must be called before any drawText
  g_state.text_renderer.beginFrame(canvas_width, canvas_height);

  // Render all four axes
  g_state.axis_left->render(g_state.line_renderer, g_state.text_renderer, g_state.plot_area,
                            canvas_width, canvas_height);
  g_state.axis_right->render(g_state.line_renderer, g_state.text_renderer, g_state.plot_area,
                             canvas_width, canvas_height);
  g_state.axis_top->render(g_state.line_renderer, g_state.text_renderer, g_state.plot_area,
                           canvas_width, canvas_height);
  g_state.axis_bottom->render(g_state.line_renderer, g_state.text_renderer, g_state.plot_area,
                              canvas_width, canvas_height);

  g_state.line_renderer.draw(canvas_width, canvas_height);
  g_state.text_renderer.flush(canvas_width, canvas_height);
}

void init() {
  sg_desc desc = {};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  g_state.renderer.init();
  g_state.line_renderer.init();
  g_state.text_renderer.init();
  g_state.exporter.setBackgroundColor(splot::Color::white());

  // Create axes
  g_state.axis_left =
      std::make_unique<splot::PlotAxis>(splot::AxisPosition::LEFT, &g_state.plot_area.yScaleMap());
  g_state.axis_right =
      std::make_unique<splot::PlotAxis>(splot::AxisPosition::RIGHT, &g_state.plot_area.yScaleMap());
  g_state.axis_top =
      std::make_unique<splot::PlotAxis>(splot::AxisPosition::TOP, &g_state.plot_area.xScaleMap());
  g_state.axis_bottom = std::make_unique<splot::PlotAxis>(splot::AxisPosition::BOTTOM,
                                                          &g_state.plot_area.xScaleMap());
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
  g_state.axis_left.reset();
  g_state.axis_right.reset();
  g_state.axis_top.reset();
  g_state.axis_bottom.reset();
  g_state.text_renderer.shutdown();
  g_state.line_renderer.shutdown();
  g_state.renderer.shutdown();
  sg_shutdown();
}

void event(const sapp_event* /*e*/) {
}

}  // namespace

int main(int argc, char* argv[]) {
  CLI::App app{ "Visual test: Axes" };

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
  desc.window_title = "Visual Test: Axes";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return g_state.done ? 0 : 1;
}
