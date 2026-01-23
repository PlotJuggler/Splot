/**
 * @file test_visual_text.cpp
 * @brief Visual regression test for text rendering
 *
 * Tests PlotText with various:
 * - Alignments (LEFT, CENTER, RIGHT)
 * - Baselines (TOP, MIDDLE, BOTTOM)
 * - Font sizes
 * - Background boxes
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
#include <memory>
#include <string>
#include <vector>

#define SOKOL_IMPL
#define SOKOL_NO_ENTRY
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/line_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_exporter.h"
#include "splot/plot_text.h"
#include "splot/renderer.h"
#include "splot/text_renderer.h"

namespace {

struct TestState {
  splot::Renderer renderer;
  splot::LineRenderer line_renderer;
  splot::TextRenderer text_renderer;
  splot::PlotExporter exporter;
  splot::PlotArea plot_area;

  std::vector<std::unique_ptr<splot::PlotText>> texts;

  std::string output_path;
  int export_width = 1920;
  int export_height = 1080;
  int frame_count = 0;
  bool done = false;
};

TestState g_state;

void renderTestPattern(int canvas_width, int canvas_height) {
  g_state.plot_area.setCanvasSize(canvas_width, canvas_height);
  g_state.plot_area.setMargins(splot::Margins{ 150, 150, 100, 100 });
  g_state.plot_area.setXRange(splot::RangeD(0.0, 100.0));
  g_state.plot_area.setYRange(splot::RangeD(0.0, 100.0));

  g_state.line_renderer.beginBatch();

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

  // Draw reference crosshairs at text anchor points
  splot::Color cross_color = splot::Color::rgb(0.8F, 0.2F, 0.2F);
  for (const auto& text : g_state.texts) {
    // Convert data coords to pixel coords
    double data_x = text->position().x;
    double data_y = text->position().y;
    auto px = static_cast<float>(g_state.plot_area.xScaleMap().transform(data_x));
    auto py = static_cast<float>(g_state.plot_area.yScaleMap().transform(data_y));

    float cross_size = 8.0F;
    g_state.line_renderer.addSegment(splot::Point2F(toNdcX(px - cross_size), toNdcY(py)),
                                     splot::Point2F(toNdcX(px + cross_size), toNdcY(py)),
                                     cross_color, 1.0F);
    g_state.line_renderer.addSegment(splot::Point2F(toNdcX(px), toNdcY(py - cross_size)),
                                     splot::Point2F(toNdcX(px), toNdcY(py + cross_size)),
                                     cross_color, 1.0F);
  }

  g_state.line_renderer.draw(canvas_width, canvas_height);

  // Set up text rendering projection - must be called before any drawText
  g_state.text_renderer.beginFrame(canvas_width, canvas_height);

  // Render all text annotations
  for (const auto& text : g_state.texts) {
    text->render(g_state.line_renderer, g_state.text_renderer, g_state.plot_area, canvas_width,
                 canvas_height);
  }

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

  // Create text annotations testing different alignments and baselines
  // Row 1: Alignment tests (LEFT, CENTER, RIGHT) - all at MIDDLE baseline
  {
    auto t = std::make_unique<splot::PlotText>(splot::Point2D(20.0, 80.0), "LEFT Align");
    t->setAlign(splot::TextAlign::LEFT);
    t->setBaseline(splot::TextBaseline::MIDDLE);
    t->setFontSize(20.0F);
    t->setColor(splot::Color::black());
    g_state.texts.push_back(std::move(t));
  }
  {
    auto t = std::make_unique<splot::PlotText>(splot::Point2D(50.0, 80.0), "CENTER Align");
    t->setAlign(splot::TextAlign::CENTER);
    t->setBaseline(splot::TextBaseline::MIDDLE);
    t->setFontSize(20.0F);
    t->setColor(splot::Color::black());
    g_state.texts.push_back(std::move(t));
  }
  {
    auto t = std::make_unique<splot::PlotText>(splot::Point2D(80.0, 80.0), "RIGHT Align");
    t->setAlign(splot::TextAlign::RIGHT);
    t->setBaseline(splot::TextBaseline::MIDDLE);
    t->setFontSize(20.0F);
    t->setColor(splot::Color::black());
    g_state.texts.push_back(std::move(t));
  }

  // Row 2: Baseline tests (TOP, MIDDLE, BOTTOM) - all at CENTER alignment
  {
    auto t = std::make_unique<splot::PlotText>(splot::Point2D(20.0, 55.0), "TOP Baseline");
    t->setAlign(splot::TextAlign::CENTER);
    t->setBaseline(splot::TextBaseline::TOP);
    t->setFontSize(18.0F);
    t->setColor(splot::Color::rgb(0.0F, 0.4F, 0.0F));
    g_state.texts.push_back(std::move(t));
  }
  {
    auto t = std::make_unique<splot::PlotText>(splot::Point2D(50.0, 55.0), "MIDDLE Baseline");
    t->setAlign(splot::TextAlign::CENTER);
    t->setBaseline(splot::TextBaseline::MIDDLE);
    t->setFontSize(18.0F);
    t->setColor(splot::Color::rgb(0.0F, 0.4F, 0.0F));
    g_state.texts.push_back(std::move(t));
  }
  {
    auto t = std::make_unique<splot::PlotText>(splot::Point2D(80.0, 55.0), "BOTTOM Baseline");
    t->setAlign(splot::TextAlign::CENTER);
    t->setBaseline(splot::TextBaseline::BOTTOM);
    t->setFontSize(18.0F);
    t->setColor(splot::Color::rgb(0.0F, 0.4F, 0.0F));
    g_state.texts.push_back(std::move(t));
  }

  // Row 3: Font size tests
  {
    auto t = std::make_unique<splot::PlotText>(splot::Point2D(20.0, 35.0), "12px");
    t->setAlign(splot::TextAlign::CENTER);
    t->setBaseline(splot::TextBaseline::MIDDLE);
    t->setFontSize(12.0F);
    t->setColor(splot::Color::rgb(0.2F, 0.2F, 0.6F));
    g_state.texts.push_back(std::move(t));
  }
  {
    auto t = std::make_unique<splot::PlotText>(splot::Point2D(40.0, 35.0), "18px");
    t->setAlign(splot::TextAlign::CENTER);
    t->setBaseline(splot::TextBaseline::MIDDLE);
    t->setFontSize(18.0F);
    t->setColor(splot::Color::rgb(0.2F, 0.2F, 0.6F));
    g_state.texts.push_back(std::move(t));
  }
  {
    auto t = std::make_unique<splot::PlotText>(splot::Point2D(60.0, 35.0), "24px");
    t->setAlign(splot::TextAlign::CENTER);
    t->setBaseline(splot::TextBaseline::MIDDLE);
    t->setFontSize(24.0F);
    t->setColor(splot::Color::rgb(0.2F, 0.2F, 0.6F));
    g_state.texts.push_back(std::move(t));
  }
  {
    auto t = std::make_unique<splot::PlotText>(splot::Point2D(80.0, 35.0), "32px");
    t->setAlign(splot::TextAlign::CENTER);
    t->setBaseline(splot::TextBaseline::MIDDLE);
    t->setFontSize(32.0F);
    t->setColor(splot::Color::rgb(0.2F, 0.2F, 0.6F));
    g_state.texts.push_back(std::move(t));
  }

  // Row 4: Background box tests
  {
    auto t = std::make_unique<splot::PlotText>(splot::Point2D(25.0, 15.0), "No Background");
    t->setAlign(splot::TextAlign::CENTER);
    t->setBaseline(splot::TextBaseline::MIDDLE);
    t->setFontSize(16.0F);
    t->setColor(splot::Color::black());
    t->setBackgroundEnabled(false);
    g_state.texts.push_back(std::move(t));
  }
  {
    auto t = std::make_unique<splot::PlotText>(splot::Point2D(55.0, 15.0), "Gray BG");
    t->setAlign(splot::TextAlign::CENTER);
    t->setBaseline(splot::TextBaseline::MIDDLE);
    t->setFontSize(16.0F);
    t->setColor(splot::Color::black());
    t->setBackgroundEnabled(true);
    t->setBackgroundColor(splot::Color::rgba(0.85F, 0.85F, 0.85F, 1.0F));
    t->setPadding(6.0F);
    g_state.texts.push_back(std::move(t));
  }
  {
    auto t = std::make_unique<splot::PlotText>(splot::Point2D(82.0, 15.0), "Yellow BG");
    t->setAlign(splot::TextAlign::CENTER);
    t->setBaseline(splot::TextBaseline::MIDDLE);
    t->setFontSize(16.0F);
    t->setColor(splot::Color::black());
    t->setBackgroundEnabled(true);
    t->setBackgroundColor(splot::Color::rgba(1.0F, 0.95F, 0.4F, 1.0F));
    t->setPadding(8.0F);
    g_state.texts.push_back(std::move(t));
  }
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
  g_state.texts.clear();
  g_state.text_renderer.shutdown();
  g_state.line_renderer.shutdown();
  g_state.renderer.shutdown();
  sg_shutdown();
}

void event(const sapp_event* /*e*/) {
}

}  // namespace

int main(int argc, char* argv[]) {
  CLI::App app{ "Visual test: Text annotations" };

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
  desc.window_title = "Visual Test: Text";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return g_state.done ? 0 : 1;
}
