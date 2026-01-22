/**
 * @file test_visual_lines.cpp
 * @brief Visual regression test for line rendering
 *
 * Tests line rendering with various:
 * - Line widths (1-10 pixels)
 * - Cap styles (none, round, square, butt)
 * - Colors
 * - Antialiasing quality
 *
 * Usage:
 *   ./test_visual_lines --output <path.png> --width 800 --height 600
 */

// CLI11 before Sokol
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
#include "splot/plot_exporter.h"
#include "splot/renderer.h"

namespace {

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

// Convert pixel coordinates to NDC
float toNdcX(float px, int width) {
  return (px / static_cast<float>(width)) * 2.0F - 1.0F;
}

float toNdcY(float py, int height) {
  return 1.0F - (py / static_cast<float>(height)) * 2.0F;
}

void renderTestPattern(int canvas_width, int canvas_height) {
  g_state.line_renderer.beginBatch();

  const float margin = 50.0F;
  const float section_height = (static_cast<float>(canvas_height) - 2.0F * margin) / 4.0F;

  // Section 1: Line widths (1-10 pixels)
  {
    const float y_base = margin;
    const float x_start = margin;
    const float x_end = static_cast<float>(canvas_width) - margin;
    const float spacing = section_height / 11.0F;

    for (int w = 1; w <= 10; ++w) {
      float y = y_base + static_cast<float>(w) * spacing;
      float width = static_cast<float>(w);

      g_state.line_renderer.addSegment(toNdcX(x_start, canvas_width), toNdcY(y, canvas_height),
                                       toNdcX(x_end, canvas_width), toNdcY(y, canvas_height),
                                       splot::Color::rgb(0.2F, 0.4F, 0.8F), width);
    }
  }

  // Section 2: Cap styles
  {
    const float y_base = margin + section_height;
    const float x_start = margin + 100.0F;
    const float x_end = static_cast<float>(canvas_width) - margin - 100.0F;
    const float spacing = section_height / 5.0F;
    const float line_width = 8.0F;

    // No cap
    float y = y_base + spacing;
    g_state.line_renderer.setLineCap(splot::LineCap::NoCap);
    g_state.line_renderer.addSegment(toNdcX(x_start, canvas_width), toNdcY(y, canvas_height),
                                     toNdcX(x_end, canvas_width), toNdcY(y, canvas_height),
                                     splot::Color::rgb(0.8F, 0.2F, 0.2F), line_width);

    // Round cap
    y = y_base + 2.0F * spacing;
    g_state.line_renderer.setLineCap(splot::LineCap::Round);
    g_state.line_renderer.addSegment(toNdcX(x_start, canvas_width), toNdcY(y, canvas_height),
                                     toNdcX(x_end, canvas_width), toNdcY(y, canvas_height),
                                     splot::Color::rgb(0.2F, 0.8F, 0.2F), line_width);

    // Square cap
    y = y_base + 3.0F * spacing;
    g_state.line_renderer.setLineCap(splot::LineCap::Square);
    g_state.line_renderer.addSegment(toNdcX(x_start, canvas_width), toNdcY(y, canvas_height),
                                     toNdcX(x_end, canvas_width), toNdcY(y, canvas_height),
                                     splot::Color::rgb(0.8F, 0.8F, 0.2F), line_width);

    // Butt cap
    y = y_base + 4.0F * spacing;
    g_state.line_renderer.setLineCap(splot::LineCap::Butt);
    g_state.line_renderer.addSegment(toNdcX(x_start, canvas_width), toNdcY(y, canvas_height),
                                     toNdcX(x_end, canvas_width), toNdcY(y, canvas_height),
                                     splot::Color::rgb(0.8F, 0.2F, 0.8F), line_width);

    // Reset to default
    g_state.line_renderer.setLineCap(splot::LineCap::Round);
  }

  // Section 3: Colors
  {
    const float y_base = margin + 2.0F * section_height;
    const float x_start = margin;
    const float x_end = static_cast<float>(canvas_width) - margin;
    const float spacing = section_height / 7.0F;
    const float line_width = 4.0F;

    const splot::Color colors[] = {
      splot::Color::rgb(1.0F, 0.0F, 0.0F),  // Red
      splot::Color::rgb(0.0F, 1.0F, 0.0F),  // Green
      splot::Color::rgb(0.0F, 0.0F, 1.0F),  // Blue
      splot::Color::rgb(1.0F, 1.0F, 0.0F),  // Yellow
      splot::Color::rgb(0.0F, 1.0F, 1.0F),  // Cyan
      splot::Color::rgb(1.0F, 0.0F, 1.0F),  // Magenta
    };

    for (size_t i = 0; i < 6; ++i) {
      float y = y_base + (static_cast<float>(i) + 1.0F) * spacing;
      g_state.line_renderer.addSegment(toNdcX(x_start, canvas_width), toNdcY(y, canvas_height),
                                       toNdcX(x_end, canvas_width), toNdcY(y, canvas_height),
                                       colors[i], line_width);
    }
  }

  // Section 4: Diagonal lines (tests antialiasing at various angles)
  {
    const float y_base = margin + 3.0F * section_height;
    const float x_center = static_cast<float>(canvas_width) / 2.0F;
    const float radius = section_height * 0.4F;
    const float line_width = 2.0F;

    // Draw lines radiating from center
    for (int i = 0; i < 12; ++i) {
      float angle = static_cast<float>(i) * 3.14159265F / 6.0F;
      float x1 = x_center;
      float y1 = y_base + section_height / 2.0F;
      float x2 = x_center + radius * std::cos(angle);
      float y2 = y1 + radius * std::sin(angle);

      g_state.line_renderer.addSegment(toNdcX(x1, canvas_width), toNdcY(y1, canvas_height),
                                       toNdcX(x2, canvas_width), toNdcY(y2, canvas_height),
                                       splot::Color::rgb(0.3F, 0.3F, 0.3F), line_width);
    }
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

  // Export after 2 frames (ensure rendering is complete)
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
  // No interaction needed
}

}  // namespace

int main(int argc, char* argv[]) {
  CLI::App app{ "Visual test: Line rendering" };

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
  desc.window_title = "Visual Test: Lines";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return g_state.done ? 0 : 1;
}
