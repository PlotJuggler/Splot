/**
 * @file test_visual_legend.cpp
 * @brief Visual regression test for legend rendering
 *
 * Tests PlotLegend at all 4 positions: TopLeft, TopRight, BottomLeft, BottomRight
 * With multiple items and various styles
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
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_exporter.h"
#include "splot/plot_legend.h"
#include "splot/renderer.h"
#include "splot/text_renderer.h"

namespace {

struct TestState {
  splot::Renderer renderer;
  splot::LineRenderer line_renderer;
  splot::MarkerRenderer marker_renderer;
  splot::TextRenderer text_renderer;
  splot::PlotExporter exporter;
  splot::PlotArea plot_area;

  std::unique_ptr<splot::PlotLegend> legend_tl;
  std::unique_ptr<splot::PlotLegend> legend_tr;
  std::unique_ptr<splot::PlotLegend> legend_bl;
  std::unique_ptr<splot::PlotLegend> legend_br;

  std::string output_path;
  int export_width = 1920;
  int export_height = 1080;
  int frame_count = 0;
  bool done = false;
};

TestState g_state;

const splot::Color kCurveColors[5] = {
  splot::Color::rgb(0.2F, 0.4F, 0.8F),  // Blue
  splot::Color::rgb(0.8F, 0.2F, 0.2F),  // Red
  splot::Color::rgb(0.2F, 0.7F, 0.2F),  // Green
  splot::Color::rgb(0.8F, 0.5F, 0.0F),  // Orange
  splot::Color::rgb(0.6F, 0.2F, 0.8F),  // Purple
};

void renderTestPattern(int canvas_width, int canvas_height) {
  g_state.plot_area.setCanvasSize(canvas_width, canvas_height);
  g_state.plot_area.setMargins(splot::Margins{ 100, 100, 80, 80 });
  g_state.plot_area.setXRange(splot::RangeD(0.0, 100.0));
  g_state.plot_area.setYRange(splot::RangeD(-50.0, 50.0));

  g_state.line_renderer.beginBatch();
  g_state.marker_renderer.beginBatch();

  // Draw plot area border
  auto left = static_cast<float>(g_state.plot_area.left());
  auto right = static_cast<float>(g_state.plot_area.right());
  auto top = static_cast<float>(g_state.plot_area.top());
  auto bottom = static_cast<float>(g_state.plot_area.bottom());

  auto toNdcX = [canvas_width](float px) {
    return (px / static_cast<float>(canvas_width)) * 2.0F - 1.0F;
  };
  auto toNdcY = [canvas_height](float py) {
    return 1.0F - (py / static_cast<float>(canvas_height)) * 2.0F;
  };

  // Border
  splot::Color border_color = splot::Color::rgb(0.5F, 0.5F, 0.5F);
  g_state.line_renderer.addSegment(splot::Point2F(toNdcX(left), toNdcY(top)),
                                   splot::Point2F(toNdcX(right), toNdcY(top)), border_color, 2.0F);
  g_state.line_renderer.addSegment(splot::Point2F(toNdcX(right), toNdcY(top)),
                                   splot::Point2F(toNdcX(right), toNdcY(bottom)), border_color,
                                   2.0F);
  g_state.line_renderer.addSegment(splot::Point2F(toNdcX(right), toNdcY(bottom)),
                                   splot::Point2F(toNdcX(left), toNdcY(bottom)), border_color,
                                   2.0F);
  g_state.line_renderer.addSegment(splot::Point2F(toNdcX(left), toNdcY(bottom)),
                                   splot::Point2F(toNdcX(left), toNdcY(top)), border_color, 2.0F);

  g_state.line_renderer.draw(canvas_width, canvas_height);
  g_state.marker_renderer.draw(canvas_width, canvas_height);

  // Set up text rendering projection - must be called before any drawText
  g_state.text_renderer.beginFrame(canvas_width, canvas_height);

  // Render all four legends
  g_state.legend_tl->render(g_state.line_renderer, g_state.marker_renderer, g_state.text_renderer,
                            g_state.plot_area, canvas_width, canvas_height);
  g_state.legend_tr->render(g_state.line_renderer, g_state.marker_renderer, g_state.text_renderer,
                            g_state.plot_area, canvas_width, canvas_height);
  g_state.legend_bl->render(g_state.line_renderer, g_state.marker_renderer, g_state.text_renderer,
                            g_state.plot_area, canvas_width, canvas_height);
  g_state.legend_br->render(g_state.line_renderer, g_state.marker_renderer, g_state.text_renderer,
                            g_state.plot_area, canvas_width, canvas_height);

  g_state.text_renderer.flush(canvas_width, canvas_height);
}

void init() {
  sg_desc desc = {};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  g_state.renderer.init();
  g_state.line_renderer.init();
  g_state.marker_renderer.init();
  g_state.text_renderer.init();
  g_state.exporter.setBackgroundColor(splot::Color::white());

  // Create legends at all 4 positions
  g_state.legend_tl = std::make_unique<splot::PlotLegend>();
  g_state.legend_tl->setPosition(splot::LegendPosition::TopLeft);
  g_state.legend_tl->addItem("Sensor A", kCurveColors[0]);
  g_state.legend_tl->addItem("Sensor B", kCurveColors[1]);

  g_state.legend_tr = std::make_unique<splot::PlotLegend>();
  g_state.legend_tr->setPosition(splot::LegendPosition::TopRight);
  g_state.legend_tr->addItem("Temperature", kCurveColors[2]);
  g_state.legend_tr->addItem("Pressure", kCurveColors[3]);
  g_state.legend_tr->addItem("Flow Rate", kCurveColors[4]);

  g_state.legend_bl = std::make_unique<splot::PlotLegend>();
  g_state.legend_bl->setPosition(splot::LegendPosition::BottomLeft);
  g_state.legend_bl->addItem("X Position", kCurveColors[0]);
  g_state.legend_bl->addItem("Y Position", kCurveColors[1]);

  g_state.legend_br = std::make_unique<splot::PlotLegend>();
  g_state.legend_br->setPosition(splot::LegendPosition::BottomRight);
  g_state.legend_br->addItem("Voltage", kCurveColors[2]);
  g_state.legend_br->addItem("Current", kCurveColors[3]);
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
  g_state.legend_tl.reset();
  g_state.legend_tr.reset();
  g_state.legend_bl.reset();
  g_state.legend_br.reset();
  g_state.text_renderer.shutdown();
  g_state.marker_renderer.shutdown();
  g_state.line_renderer.shutdown();
  g_state.renderer.shutdown();
  sg_shutdown();
}

void event(const sapp_event* /*e*/) {
}

}  // namespace

int main(int argc, char* argv[]) {
  CLI::App app{ "Visual test: Legend" };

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
  desc.window_title = "Visual Test: Legend";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return g_state.done ? 0 : 1;
}
