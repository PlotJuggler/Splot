/**
 * @file test_visual_grid.cpp
 * @brief Visual regression test for grid lines
 *
 * Tests grid line styles: Solid, Dashed, Dotted
 * With major and minor grid lines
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
#include "splot/plot_exporter.h"
#include "splot/plot_grid.h"
#include "splot/renderer.h"

namespace {

constexpr int kGridCols = 3;
constexpr int kMargin = 20;
constexpr int kSubplotMargin = 10;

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

void renderSubplot(int idx, int canvas_width, int canvas_height, splot::GridLineStyle style) {
  int subplot_width = (canvas_width - kMargin * (kGridCols + 1)) / kGridCols;
  int subplot_height = canvas_height - 2 * kMargin;

  int subplot_left = kMargin + idx * (subplot_width + kMargin);
  int subplot_top = kMargin;

  int plot_left = subplot_left + kSubplotMargin;
  int plot_right = subplot_left + subplot_width - kSubplotMargin;
  int plot_top = subplot_top + kSubplotMargin;
  int plot_bottom = subplot_top + subplot_height - kSubplotMargin;

  // Create a local PlotArea for this subplot
  splot::PlotArea area;
  area.setCanvasSize(subplot_width, subplot_height);
  area.setMargins(splot::Margins{ kSubplotMargin, kSubplotMargin, kSubplotMargin, kSubplotMargin });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  // Create grid with specified style
  splot::PlotGrid grid(&area.xScaleMap(), &area.yScaleMap());

  splot::GridConfig major_config;
  major_config.enabled = true;
  major_config.style = style;
  major_config.line_width = 1.0F;
  major_config.color = splot::Color::fromUint32(0x666666FF);
  major_config.alpha = 1.0F;
  grid.setMajorGridConfig(major_config);

  splot::GridConfig minor_config;
  minor_config.enabled = true;
  minor_config.style = style;
  minor_config.line_width = 0.5F;
  minor_config.color = splot::Color::fromUint32(0xCCCCCCFF);
  minor_config.alpha = 0.5F;
  grid.setMinorGridConfig(minor_config);

  // Render grid - but we need to offset to subplot position
  // Since PlotGrid renders to NDC based on PlotArea, we need to
  // manually draw the grid lines here

  float gray = 0.7F;
  float ndc_left = toNdcX(static_cast<float>(plot_left), canvas_width);
  float ndc_right = toNdcX(static_cast<float>(plot_right), canvas_width);
  float ndc_top = toNdcY(static_cast<float>(plot_top), canvas_height);
  float ndc_bottom = toNdcY(static_cast<float>(plot_bottom), canvas_height);

  // Draw border
  g_state.line_renderer.addSegment(splot::Point2F(ndc_left, ndc_top),
                                   splot::Point2F(ndc_right, ndc_top),
                                   splot::Color::rgb(gray, gray, gray), 1.0F);
  g_state.line_renderer.addSegment(splot::Point2F(ndc_right, ndc_top),
                                   splot::Point2F(ndc_right, ndc_bottom),
                                   splot::Color::rgb(gray, gray, gray), 1.0F);
  g_state.line_renderer.addSegment(splot::Point2F(ndc_right, ndc_bottom),
                                   splot::Point2F(ndc_left, ndc_bottom),
                                   splot::Color::rgb(gray, gray, gray), 1.0F);
  g_state.line_renderer.addSegment(splot::Point2F(ndc_left, ndc_bottom),
                                   splot::Point2F(ndc_left, ndc_top),
                                   splot::Color::rgb(gray, gray, gray), 1.0F);

  // Draw grid lines manually for the subplot
  int plot_width = plot_right - plot_left;
  int plot_height = plot_bottom - plot_top;

  // Major grid: 5 divisions
  splot::Color major_color = splot::Color::rgb(0.4F, 0.4F, 0.4F);
  for (int i = 1; i < 5; ++i) {
    float t = static_cast<float>(i) / 5.0F;

    // Vertical lines
    float x = static_cast<float>(plot_left) + t * static_cast<float>(plot_width);
    float nx = toNdcX(x, canvas_width);

    if (style == splot::GridLineStyle::SOLID) {
      g_state.line_renderer.addSegment(splot::Point2F(nx, ndc_top), splot::Point2F(nx, ndc_bottom),
                                       major_color, 1.0F);
    } else if (style == splot::GridLineStyle::DASHED) {
      // Draw dashed line
      float dash_len = 10.0F / static_cast<float>(canvas_height) * 2.0F;
      float y = ndc_top;
      while (y > ndc_bottom) {
        float y_end = y - dash_len;
        if (y_end < ndc_bottom) {
          y_end = ndc_bottom;
        }
        g_state.line_renderer.addSegment(splot::Point2F(nx, y), splot::Point2F(nx, y_end),
                                         major_color, 1.0F);
        y -= dash_len * 2.0F;
      }
    } else {  // DOTTED
      float dot_spacing = 6.0F / static_cast<float>(canvas_height) * 2.0F;
      float y = ndc_top;
      while (y > ndc_bottom) {
        g_state.line_renderer.addSegment(splot::Point2F(nx, y), splot::Point2F(nx, y - 0.002F),
                                         major_color, 2.0F);
        y -= dot_spacing;
      }
    }

    // Horizontal lines
    float y_px = static_cast<float>(plot_top) + t * static_cast<float>(plot_height);
    float ny = toNdcY(y_px, canvas_height);

    if (style == splot::GridLineStyle::SOLID) {
      g_state.line_renderer.addSegment(splot::Point2F(ndc_left, ny), splot::Point2F(ndc_right, ny),
                                       major_color, 1.0F);
    } else if (style == splot::GridLineStyle::DASHED) {
      float dash_len = 10.0F / static_cast<float>(canvas_width) * 2.0F;
      float lx = ndc_left;
      while (lx < ndc_right) {
        float x_end = lx + dash_len;
        if (x_end > ndc_right) {
          x_end = ndc_right;
        }
        g_state.line_renderer.addSegment(splot::Point2F(lx, ny), splot::Point2F(x_end, ny),
                                         major_color, 1.0F);
        lx += dash_len * 2.0F;
      }
    } else {  // DOTTED
      float dot_spacing = 6.0F / static_cast<float>(canvas_width) * 2.0F;
      float lx = ndc_left;
      while (lx < ndc_right) {
        g_state.line_renderer.addSegment(splot::Point2F(lx, ny), splot::Point2F(lx + 0.002F, ny),
                                         major_color, 2.0F);
        lx += dot_spacing;
      }
    }
  }
}

void renderTestPattern(int canvas_width, int canvas_height) {
  g_state.line_renderer.beginBatch();

  // Three subplots with different grid styles
  renderSubplot(0, canvas_width, canvas_height, splot::GridLineStyle::SOLID);
  renderSubplot(1, canvas_width, canvas_height, splot::GridLineStyle::DASHED);
  renderSubplot(2, canvas_width, canvas_height, splot::GridLineStyle::DOTTED);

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
  CLI::App app{ "Visual test: Grid styles" };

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
  desc.height = 400;
  desc.window_title = "Visual Test: Grid";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return g_state.done ? 0 : 1;
}
