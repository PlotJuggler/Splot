/**
 * @file test_visual_decimation.cpp
 * @brief Visual regression test for decimation rendering
 *
 * Tests decimated curve rendering with:
 * - Min-Max decimation (top row)
 * - M4 decimation (bottom row)
 * Both showing same large dataset at different zoom levels.
 *
 * REFERENCE IMAGE POLICY:
 * The reference image is generated using RAW mode (--raw flag), which renders
 * ALL data points directly without any decimation. This serves as the ground
 * truth. The test then renders the same data with decimation and compares
 * against the RAW reference using SSIM. This measures decimation QUALITY —
 * how closely the decimated output approximates the true signal.
 *
 * The reference image must NEVER be regenerated unless the test data or layout
 * changes. If the SSIM drops below threshold, it means the decimation algorithm
 * has a quality regression — fix the algorithm, not the reference.
 *
 * To regenerate reference (only if test data/layout changes):
 *   ./test_visual_decimation --raw -o tests/data/visual/reference/decimation.png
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
#include <vector>

#define SOKOL_IMPL
#define SOKOL_NO_ENTRY
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/decimated_series.h"
#include "splot/line_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_exporter.h"
#include "splot/renderer.h"
#include "splot/text_renderer.h"

namespace {

constexpr size_t kDataPoints = 100000;  // 100K points
constexpr int kGridCols = 3;
constexpr int kGridRows = 2;
constexpr int kMargin = 30;
constexpr int kSubplotMargin = 40;

enum class RenderMode { RAW, MIN_MAX, M4 };

struct TestState {
  splot::Renderer renderer;
  splot::LineRenderer line_renderer;
  splot::TextRenderer text_renderer;
  splot::PlotExporter exporter;

  splot::DecimatedSeries series;
  std::vector<float> x_data;
  std::vector<float> y_data;

  std::string output_path;
  int export_width = 1920;
  int export_height = 1080;
  int frame_count = 0;
  bool raw_mode = false;
  bool done = false;
};

TestState g_state;

float toNdcX(float px, int canvas_width) {
  return (px / static_cast<float>(canvas_width)) * 2.0F - 1.0F;
}

float toNdcY(float py, int canvas_height) {
  return 1.0F - (py / static_cast<float>(canvas_height)) * 2.0F;
}

void generateData() {
  g_state.x_data.resize(kDataPoints);
  g_state.y_data.resize(kDataPoints);

  // Generate noisy sine wave with multiple frequencies
  for (size_t i = 0; i < kDataPoints; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kDataPoints - 1);
    float x = t * 100.0F;  // 0 to 100

    // Mix of sine waves with noise
    float y = std::sin(t * 2.0F * 3.14159265F * 5.0F) * 0.4F +
              std::sin(t * 2.0F * 3.14159265F * 13.0F) * 0.2F +
              std::sin(t * 2.0F * 3.14159265F * 31.0F) * 0.1F;

    // Add some "spikes" to test min-max vs M4
    if (i % 1000 == 500) {
      y += 0.5F;  // Positive spike
    }
    if (i % 1500 == 750) {
      y -= 0.5F;  // Negative spike
    }

    g_state.x_data[i] = x;
    g_state.y_data[i] = y;
  }

  g_state.series.setData(g_state.x_data.data(), g_state.y_data.data(), kDataPoints);
  g_state.series.setDecimationEnabled(true);
  g_state.series.setM4Enabled(true);
}

void renderSubplot(int row, int col, int canvas_width, int canvas_height, float x_min, float x_max,
                   RenderMode mode) {
  // Calculate subplot bounds
  int subplot_width = (canvas_width - kMargin * (kGridCols + 1)) / kGridCols;
  int subplot_height = (canvas_height - kMargin * (kGridRows + 1)) / kGridRows;

  int subplot_left = kMargin + col * (subplot_width + kMargin);
  int subplot_top = kMargin + row * (subplot_height + kMargin);

  // Plot area within subplot
  int plot_left = subplot_left + kSubplotMargin;
  int plot_right = subplot_left + subplot_width - kSubplotMargin;
  int plot_top = subplot_top + kSubplotMargin;
  int plot_bottom = subplot_top + subplot_height - kSubplotMargin;

  int plot_width = plot_right - plot_left;
  int plot_height = plot_bottom - plot_top;

  if (plot_width <= 0 || plot_height <= 0) {
    return;
  }

  // Draw border
  splot::Color border_color = splot::Color::rgb(0.5F, 0.5F, 0.5F);
  g_state.line_renderer.addSegment(toNdcX(static_cast<float>(plot_left), canvas_width),
                                   toNdcY(static_cast<float>(plot_top), canvas_height),
                                   toNdcX(static_cast<float>(plot_right), canvas_width),
                                   toNdcY(static_cast<float>(plot_top), canvas_height),
                                   border_color, 1.0F);
  g_state.line_renderer.addSegment(toNdcX(static_cast<float>(plot_right), canvas_width),
                                   toNdcY(static_cast<float>(plot_top), canvas_height),
                                   toNdcX(static_cast<float>(plot_right), canvas_width),
                                   toNdcY(static_cast<float>(plot_bottom), canvas_height),
                                   border_color, 1.0F);
  g_state.line_renderer.addSegment(toNdcX(static_cast<float>(plot_right), canvas_width),
                                   toNdcY(static_cast<float>(plot_bottom), canvas_height),
                                   toNdcX(static_cast<float>(plot_left), canvas_width),
                                   toNdcY(static_cast<float>(plot_bottom), canvas_height),
                                   border_color, 1.0F);
  g_state.line_renderer.addSegment(toNdcX(static_cast<float>(plot_left), canvas_width),
                                   toNdcY(static_cast<float>(plot_bottom), canvas_height),
                                   toNdcX(static_cast<float>(plot_left), canvas_width),
                                   toNdcY(static_cast<float>(plot_top), canvas_height),
                                   border_color, 1.0F);

  // Y range for plotting
  float y_min = -1.2F;
  float y_max = 1.2F;

  // Number of pixels (decimation level)
  size_t pixel_count = static_cast<size_t>(plot_width);

  // Helper to convert data to NDC
  auto dataToNdc = [&](float dx, float dy) -> std::pair<float, float> {
    float norm_x = (dx - x_min) / (x_max - x_min);
    float norm_y = (dy - y_min) / (y_max - y_min);
    float px = static_cast<float>(plot_left) + norm_x * static_cast<float>(plot_width);
    float py = static_cast<float>(plot_bottom) - norm_y * static_cast<float>(plot_height);
    return { toNdcX(px, canvas_width), toNdcY(py, canvas_height) };
  };

  // Color matches row position (not mode), so reference and test use the same colors
  splot::Color curve_color =
      (row == 1) ? splot::Color::rgb(0.2F, 0.6F, 0.2F) : splot::Color::rgb(0.2F, 0.4F, 0.8F);

  if (mode == RenderMode::RAW) {
    // RAW rendering: draw all visible points as connected line segments (ground truth)
    float prev_nx = 0.0F;
    float prev_ny = 0.0F;
    bool have_prev = false;

    for (size_t i = 0; i < kDataPoints; ++i) {
      float dx = g_state.x_data[i];
      if (dx < x_min || dx > x_max) {
        have_prev = false;
        continue;
      }
      auto [nx, ny] = dataToNdc(dx, g_state.y_data[i]);
      if (have_prev) {
        g_state.line_renderer.addSegment(prev_nx, prev_ny, nx, ny, curve_color, 1.5F);
      }
      prev_nx = nx;
      prev_ny = ny;
      have_prev = true;
    }
  } else if (mode == RenderMode::M4) {
    // M4 rendering: first-min-max-last per pixel
    auto m4_lines = g_state.series.getM4Lines(pixel_count, splot::RangeF(x_min, x_max));

    float prev_last_x = 0.0F;
    float prev_last_y = 0.0F;
    bool have_prev = false;

    for (const auto& line : m4_lines) {
      auto [fx, fy] = dataToNdc(line.x_first, line.first);
      auto [minx, miny] = dataToNdc(line.x_first, line.min);
      auto [maxx, maxy] = dataToNdc(line.x_first, line.max);
      auto [lx, ly] = dataToNdc(line.x_first, line.last);

      // Connect to previous segment
      if (have_prev) {
        g_state.line_renderer.addSegment(prev_last_x, prev_last_y, fx, fy, curve_color, 1.5F);
      }

      // Draw first -> min -> max -> last within this column
      g_state.line_renderer.addSegment(fx, fy, minx, miny, curve_color, 1.5F);
      g_state.line_renderer.addSegment(minx, miny, maxx, maxy, curve_color, 1.5F);
      g_state.line_renderer.addSegment(maxx, maxy, lx, ly, curve_color, 1.5F);

      prev_last_x = lx;
      prev_last_y = ly;
      have_prev = true;
    }
  } else {
    // Min-Max rendering: vertical lines
    auto vert_lines = g_state.series.getVerticalLines(pixel_count, splot::RangeF(x_min, x_max));

    for (const auto& line : vert_lines) {
      auto [nx1, ny_min] = dataToNdc(line.x, line.y_min);
      auto [nx2, ny_max] = dataToNdc(line.x, line.y_max);
      (void)nx2;  // Same x for both

      // Draw vertical line from min to max
      g_state.line_renderer.addSegment(nx1, ny_min, nx1, ny_max, curve_color, 1.5F);
    }
  }

  // Add label (matches row position so reference and test have identical labels)
  const char* label = (row == 1) ? "M4 Decimation" : "Min-Max Decimation";
  float label_x = static_cast<float>(plot_left + plot_width / 2);
  float label_y = static_cast<float>(subplot_top + 15);

  g_state.text_renderer.drawText(label, label_x, label_y, 14.0F, 0x000000FF,
                                 splot::TextAlign::CENTER, splot::TextBaseline::TOP);

  // Add zoom label
  char zoom_label[64];
  std::snprintf(zoom_label, sizeof(zoom_label), "[%.0f - %.0f]", static_cast<double>(x_min),
                static_cast<double>(x_max));
  float zoom_x = static_cast<float>(plot_left + plot_width / 2);
  float zoom_y = static_cast<float>(plot_bottom + 10);

  g_state.text_renderer.drawText(zoom_label, zoom_x, zoom_y, 12.0F, 0x666666FF,
                                 splot::TextAlign::CENTER, splot::TextBaseline::TOP);
}

void renderTestPattern(int canvas_width, int canvas_height) {
  g_state.line_renderer.beginBatch();

  // Set up text rendering projection - must be called before any drawText
  g_state.text_renderer.beginFrame(canvas_width, canvas_height);

  // In RAW mode (for reference generation), all subplots render the full dataset directly.
  // In normal mode (for testing), top=MinMax, bottom=M4.
  // NOTE: RAW mode can produce 300K+ segments total across all subplots, exceeding
  // the GPU buffer limit. The LineRenderer handles this transparently via chunked draw calls.
  RenderMode top_mode = g_state.raw_mode ? RenderMode::RAW : RenderMode::MIN_MAX;
  RenderMode bottom_mode = g_state.raw_mode ? RenderMode::RAW : RenderMode::M4;

  // Row 0 (top): Full range, 50% zoom, 10% zoom
  renderSubplot(0, 0, canvas_width, canvas_height, 0.0F, 100.0F, top_mode);
  renderSubplot(0, 1, canvas_width, canvas_height, 25.0F, 75.0F, top_mode);
  renderSubplot(0, 2, canvas_width, canvas_height, 45.0F, 55.0F, top_mode);

  // Row 1 (bottom): Same zoom levels
  renderSubplot(1, 0, canvas_width, canvas_height, 0.0F, 100.0F, bottom_mode);
  renderSubplot(1, 1, canvas_width, canvas_height, 25.0F, 75.0F, bottom_mode);
  renderSubplot(1, 2, canvas_width, canvas_height, 45.0F, 55.0F, bottom_mode);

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

  generateData();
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
  g_state.text_renderer.shutdown();
  g_state.line_renderer.shutdown();
  g_state.renderer.shutdown();
  sg_shutdown();
}

void event(const sapp_event* /*e*/) {
}

}  // namespace

int main(int argc, char* argv[]) {
  CLI::App app{ "Visual test: Decimation" };

  app.add_option("-o,--output", g_state.output_path, "Output PNG path")->required();
  app.add_option("-w,--width", g_state.export_width, "Export width")->default_val(1920);
  app.add_option("--height", g_state.export_height, "Export height")->default_val(1080);
  app.add_flag("--raw", g_state.raw_mode, "Render RAW (no decimation) for reference generation");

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
  desc.window_title = "Visual Test: Decimation";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return g_state.done ? 0 : 1;
}
