/**
 * @file test_visual_curves.cpp
 * @brief Visual regression test for curve styles
 *
 * Tests all curve rendering styles in a 3x2 grid:
 * - Lines, Dots, LinesAndDots
 * - Steps, StepsInverted, Sticks
 *
 * Usage:
 *   ./test_visual_curves --output <path.png> --width 800 --height 600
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

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#define SOKOL_IMPL
#define SOKOL_NO_ENTRY
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/curve_style.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_exporter.h"
#include "splot/plot_series_data.h"
#include "splot/renderer.h"

namespace {

constexpr int kGridCols = 3;
constexpr int kGridRows = 2;
constexpr int kMargin = 20;
constexpr int kSubplotMargin = 30;  // Internal margin within subplot

struct TestState {
  splot::Renderer renderer;
  splot::LineRenderer line_renderer;
  splot::MarkerRenderer marker_renderer;
  splot::PlotExporter exporter;

  // Data for curves
  std::vector<double> x_data;
  std::vector<double> y_data;

  std::string output_path;
  int export_width = 1920;
  int export_height = 1080;
  int frame_count = 0;
  bool done = false;
};

TestState g_state;

const splot::CurveStyleType kStyles[6] = {
  splot::CurveStyleType::Lines,         splot::CurveStyleType::Dots,
  splot::CurveStyleType::LinesAndDots,  splot::CurveStyleType::Steps,
  splot::CurveStyleType::StepsInverted, splot::CurveStyleType::Sticks
};

const splot::Color kColors[6] = {
  splot::Color::rgb(0.2F, 0.4F, 0.8F),  // Blue
  splot::Color::rgb(0.8F, 0.2F, 0.2F),  // Red
  splot::Color::rgb(0.2F, 0.7F, 0.2F),  // Green
  splot::Color::rgb(0.8F, 0.5F, 0.0F),  // Orange
  splot::Color::rgb(0.6F, 0.2F, 0.8F),  // Purple
  splot::Color::rgb(0.0F, 0.6F, 0.6F),  // Teal
};

void generateData() {
  constexpr size_t kNumPoints = 30;
  g_state.x_data.resize(kNumPoints);
  g_state.y_data.resize(kNumPoints);

  for (size_t i = 0; i < kNumPoints; ++i) {
    double t = static_cast<double>(i) / static_cast<double>(kNumPoints - 1);
    g_state.x_data[i] = t * 10.0;
    g_state.y_data[i] = std::sin(t * 2.0 * 3.14159265) * 0.8;
  }
}

// Convert pixel to NDC
float toNdcX(float px, int width) {
  return (px / static_cast<float>(width)) * 2.0F - 1.0F;
}

float toNdcY(float py, int height) {
  return 1.0F - (py / static_cast<float>(height)) * 2.0F;
}

void renderSubplot(int idx, int canvas_width, int canvas_height) {
  int row = idx / kGridCols;
  int col = idx % kGridCols;

  // Calculate subplot bounds
  int subplot_width = (canvas_width - kMargin * (kGridCols + 1)) / kGridCols;
  int subplot_height = (canvas_height - kMargin * (kGridRows + 1)) / kGridRows;

  int subplot_left = kMargin + col * (subplot_width + kMargin);
  int subplot_top = kMargin + row * (subplot_height + kMargin);

  // Plot area within subplot (with internal margins)
  int plot_left = subplot_left + kSubplotMargin;
  int plot_right = subplot_left + subplot_width - kSubplotMargin;
  int plot_top = subplot_top + kSubplotMargin;
  int plot_bottom = subplot_top + subplot_height - kSubplotMargin;

  int plot_width = plot_right - plot_left;
  int plot_height = plot_bottom - plot_top;

  if (plot_width <= 0 || plot_height <= 0) {
    return;
  }

  // Draw subplot border (gray rectangle)
  float gray = 0.7F;
  float border_width = 1.0F;

  float ndc_left = toNdcX(static_cast<float>(plot_left), canvas_width);
  float ndc_right = toNdcX(static_cast<float>(plot_right), canvas_width);
  float ndc_top = toNdcY(static_cast<float>(plot_top), canvas_height);
  float ndc_bottom = toNdcY(static_cast<float>(plot_bottom), canvas_height);

  // Border
  g_state.line_renderer.addSegment(splot::Point2F(ndc_left, ndc_top),
                                   splot::Point2F(ndc_right, ndc_top),
                                   splot::Color::rgb(gray, gray, gray), border_width);
  g_state.line_renderer.addSegment(splot::Point2F(ndc_right, ndc_top),
                                   splot::Point2F(ndc_right, ndc_bottom),
                                   splot::Color::rgb(gray, gray, gray), border_width);
  g_state.line_renderer.addSegment(splot::Point2F(ndc_right, ndc_bottom),
                                   splot::Point2F(ndc_left, ndc_bottom),
                                   splot::Color::rgb(gray, gray, gray), border_width);
  g_state.line_renderer.addSegment(splot::Point2F(ndc_left, ndc_bottom),
                                   splot::Point2F(ndc_left, ndc_top),
                                   splot::Color::rgb(gray, gray, gray), border_width);

  // Data ranges
  double x_min = 0.0, x_max = 10.0;
  double y_min = -1.0, y_max = 1.0;

  // Helper to convert data to NDC
  auto dataToNdc = [&](double dx, double dy) -> std::pair<float, float> {
    double norm_x = (dx - x_min) / (x_max - x_min);
    double norm_y = (dy - y_min) / (y_max - y_min);
    float px = static_cast<float>(plot_left) + static_cast<float>(norm_x * plot_width);
    float py = static_cast<float>(plot_bottom) - static_cast<float>(norm_y * plot_height);
    return { toNdcX(px, canvas_width), toNdcY(py, canvas_height) };
  };

  splot::CurveStyleType style = kStyles[idx];
  splot::Color color = kColors[idx];
  float line_width = 2.0F;
  float marker_size = 5.0F;

  size_t count = g_state.x_data.size();

  // Render based on style
  if (style == splot::CurveStyleType::Lines || style == splot::CurveStyleType::LinesAndDots) {
    for (size_t i = 0; i + 1 < count; ++i) {
      auto [x0, y0] = dataToNdc(g_state.x_data[i], g_state.y_data[i]);
      auto [x1, y1] = dataToNdc(g_state.x_data[i + 1], g_state.y_data[i + 1]);
      g_state.line_renderer.addSegment(splot::Point2F(x0, y0), splot::Point2F(x1, y1), color,
                                       line_width);
    }
  }

  if (style == splot::CurveStyleType::Dots || style == splot::CurveStyleType::LinesAndDots) {
    for (size_t i = 0; i < count; ++i) {
      auto [x, y] = dataToNdc(g_state.x_data[i], g_state.y_data[i]);
      g_state.marker_renderer.addMarker(splot::Point2F(x, y), marker_size, color,
                                        splot::MarkerShape::Circle);
    }
  }

  if (style == splot::CurveStyleType::Steps) {
    for (size_t i = 0; i + 1 < count; ++i) {
      auto [x0, y0] = dataToNdc(g_state.x_data[i], g_state.y_data[i]);
      auto [x1, y1] = dataToNdc(g_state.x_data[i + 1], g_state.y_data[i + 1]);
      // Horizontal then vertical
      g_state.line_renderer.addSegment(splot::Point2F(x0, y0), splot::Point2F(x1, y0), color,
                                       line_width);
      g_state.line_renderer.addSegment(splot::Point2F(x1, y0), splot::Point2F(x1, y1), color,
                                       line_width);
    }
  }

  if (style == splot::CurveStyleType::StepsInverted) {
    for (size_t i = 0; i + 1 < count; ++i) {
      auto [x0, y0] = dataToNdc(g_state.x_data[i], g_state.y_data[i]);
      auto [x1, y1] = dataToNdc(g_state.x_data[i + 1], g_state.y_data[i + 1]);
      // Vertical then horizontal
      g_state.line_renderer.addSegment(splot::Point2F(x0, y0), splot::Point2F(x0, y1), color,
                                       line_width);
      g_state.line_renderer.addSegment(splot::Point2F(x0, y1), splot::Point2F(x1, y1), color,
                                       line_width);
    }
  }

  if (style == splot::CurveStyleType::Sticks) {
    auto [_, y_base] = dataToNdc(0.0, 0.0);
    (void)_;
    for (size_t i = 0; i < count; ++i) {
      auto [x, y] = dataToNdc(g_state.x_data[i], g_state.y_data[i]);
      g_state.line_renderer.addSegment(splot::Point2F(x, y_base), splot::Point2F(x, y), color,
                                       line_width);
    }
  }
}

void renderTestPattern(int canvas_width, int canvas_height) {
  g_state.line_renderer.beginBatch();
  g_state.marker_renderer.beginBatch();

  // Render all 6 subplots
  for (int i = 0; i < 6; ++i) {
    renderSubplot(i, canvas_width, canvas_height);
  }

  g_state.line_renderer.draw(canvas_width, canvas_height);
  g_state.marker_renderer.draw(canvas_width, canvas_height);
}

void init() {
  sg_desc desc = {};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  g_state.renderer.init();
  g_state.line_renderer.init();
  g_state.marker_renderer.init();
  g_state.exporter.setBackgroundColor(splot::Color::white());

  generateData();
}

void frame() {
  g_state.renderer.setClearColor(splot::Color::white());
  g_state.renderer.beginFrame();
  renderTestPattern(sapp_width(), sapp_height());
  g_state.renderer.endFrame();

  // Export after 2 frames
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
  g_state.line_renderer.shutdown();
  g_state.renderer.shutdown();
  sg_shutdown();
}

void event(const sapp_event* /*e*/) {
  // No interaction needed
}

}  // namespace

int main(int argc, char* argv[]) {
  CLI::App app{ "Visual test: Curve styles" };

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
  desc.window_title = "Visual Test: Curves";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return g_state.done ? 0 : 1;
}
