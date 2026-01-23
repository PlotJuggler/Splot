/**
 * @file 22_decimation_test.cpp
 * @brief Test for pixel-perfect decimation matching
 *
 * Creates a zoomed-in view to verify that sampling ON and sampling OFF
 * produce EXACTLY the same visual output at the pixel level.
 *
 * This test zooms into a specific range where the visual shift is detectable.
 * Screenshots can be compared to verify pixel-perfect matching.
 *
 * Controls:
 * - S: Toggle sampling (decimation) on/off
 * - P: Take screenshot (saves to /tmp/decimation_test_<mode>.png)
 * - Escape: Quit
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/m4_decimation.h"
#include "splot/line_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_axis.h"
#include "splot/plot_grid.h"
#include "splot/renderer.h"
#include "splot/sokol_adapter.h"
#include "splot/text_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

// =============================================================================
// Constants
// =============================================================================

constexpr size_t kNumPoints = 100'000;
constexpr double kSineFreq = 0.012;
constexpr double kLowFreq = 0.0017;
constexpr double kNoiseAmp = 0.35;
constexpr uint32_t kPrngSeed = 0x12345678;

// Dark theme colors
const splot::Color kBackgroundColor = splot::Color::fromHex("#1a1a2e");
const splot::Color kLineColor = splot::Color::fromHex("#4a9eff");
const splot::Color kGridColor = splot::Color::rgba8(76, 76, 76, 128);  // Gray with 50% alpha
const splot::Color kTextColor = splot::Color::rgb8(204, 204, 204);
const splot::Color kActiveColor = splot::Color::rgb8(76, 230, 76);    // Bright green
const splot::Color kInactiveColor = splot::Color::rgb8(230, 76, 76);  // Bright red

// Zoomed-in test range (this should show the visual shift)
constexpr double kTestXMin = 45000.0;
constexpr double kTestXMax = 55000.0;

// =============================================================================
// xorshift32 PRNG
// =============================================================================

uint32_t xorshift32(uint32_t& state) {
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}

double rand01(uint32_t& state) {
  return static_cast<double>(xorshift32(state)) / static_cast<double>(0xFFFFFFFF);
}

// =============================================================================
// Application State
// =============================================================================

struct AppState {
  // Renderers
  splot::Renderer renderer;
  splot::LineRenderer line_renderer;
  splot::TextRenderer text_renderer;

  // Plot components
  splot::PlotArea plot_area;
  std::unique_ptr<splot::PlotGrid> grid;
  std::unique_ptr<splot::PlotAxis> left_axis;
  std::unique_ptr<splot::PlotAxis> bottom_axis;

  // Data
  std::vector<float> x_data;
  std::vector<float> y_data;

  // View state
  double y_min = 0.0;
  double y_max = 0.0;

  // Canvas dimensions
  int canvas_width = 1920;
  int canvas_height = 1080;

  // State toggles
  bool sampling_enabled = true;
  bool take_screenshot = false;

  // Stats
  size_t last_rendered_points = 0;
};

AppState g_state;

// =============================================================================
// Coordinate Conversion
// =============================================================================

float pixelToNdcX(float px, int width) {
  return (px / static_cast<float>(width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py, int height) {
  return 1.0F - (py / static_cast<float>(height)) * 2.0F;
}

// =============================================================================
// Data Generation
// =============================================================================

void generateData() {
  g_state.x_data.resize(kNumPoints);
  g_state.y_data.resize(kNumPoints);

  uint32_t prng_state = kPrngSeed;

  double y_min_local = 1e9;
  double y_max_local = -1e9;

  for (size_t i = 0; i < kNumPoints; ++i) {
    double x = static_cast<double>(i);
    double y = std::sin(x * kSineFreq) * 0.95 + std::sin(x * kLowFreq + 1.1) * 0.6 +
               (rand01(prng_state) - 0.5) * kNoiseAmp;

    g_state.x_data[i] = static_cast<float>(x);
    g_state.y_data[i] = static_cast<float>(y);

    y_min_local = std::min(y_min_local, y);
    y_max_local = std::max(y_max_local, y);
  }

  // Store y bounds with padding
  double y_padding = (y_max_local - y_min_local) * 0.1;
  g_state.y_min = y_min_local - y_padding;
  g_state.y_max = y_max_local + y_padding;
}

// =============================================================================
// Rendering
// =============================================================================

void renderCurve() {
  if (g_state.x_data.empty()) {
    return;
  }

  float x_min = static_cast<float>(g_state.plot_area.xScaleMap().dataRange().min);
  float x_max = static_cast<float>(g_state.plot_area.xScaleMap().dataRange().max);

  if (x_max <= x_min) {
    return;
  }

  size_t pixel_count = static_cast<size_t>(g_state.plot_area.width());

  if (g_state.sampling_enabled) {
    // Render using M4 lines
    auto lines =
        splot::computeM4Lines(g_state.x_data.data(), g_state.y_data.data(), g_state.x_data.size(),
                              pixel_count, splot::RangeF(x_min, x_max));
    g_state.last_rendered_points = lines.size() * 4;

    for (size_t i = 0; i < lines.size(); ++i) {
      auto px =
          static_cast<float>(g_state.plot_area.dataToPixelX(static_cast<double>(lines[i].x_first)));
      auto py_first =
          static_cast<float>(g_state.plot_area.dataToPixelY(static_cast<double>(lines[i].first)));
      auto py_min =
          static_cast<float>(g_state.plot_area.dataToPixelY(static_cast<double>(lines[i].min)));
      auto py_max =
          static_cast<float>(g_state.plot_area.dataToPixelY(static_cast<double>(lines[i].max)));
      auto py_last =
          static_cast<float>(g_state.plot_area.dataToPixelY(static_cast<double>(lines[i].last)));

      float ndc_x = pixelToNdcX(px, g_state.canvas_width);
      float ndc_first = pixelToNdcY(py_first, g_state.canvas_height);
      float ndc_min = pixelToNdcY(py_min, g_state.canvas_height);
      float ndc_max = pixelToNdcY(py_max, g_state.canvas_height);
      float ndc_last = pixelToNdcY(py_last, g_state.canvas_height);

      // M4 pattern: first -> min -> max -> last
      if (ndc_first != ndc_min) {
        g_state.line_renderer.addSegment(splot::Point2F(ndc_x, ndc_first),
                                         splot::Point2F(ndc_x, ndc_min), kLineColor, 1.0F);
      }
      if (ndc_min != ndc_max) {
        g_state.line_renderer.addSegment(splot::Point2F(ndc_x, ndc_min),
                                         splot::Point2F(ndc_x, ndc_max), kLineColor, 1.0F);
      }
      if (ndc_max != ndc_last) {
        g_state.line_renderer.addSegment(splot::Point2F(ndc_x, ndc_max),
                                         splot::Point2F(ndc_x, ndc_last), kLineColor, 1.0F);
      }

      // Connect to next column
      if (i + 1 < lines.size()) {
        auto next_px = static_cast<float>(
            g_state.plot_area.dataToPixelX(static_cast<double>(lines[i + 1].x_first)));
        auto next_py_first = static_cast<float>(
            g_state.plot_area.dataToPixelY(static_cast<double>(lines[i + 1].first)));
        float next_ndc_x = pixelToNdcX(next_px, g_state.canvas_width);
        float next_ndc_first = pixelToNdcY(next_py_first, g_state.canvas_height);
        g_state.line_renderer.addSegment(splot::Point2F(ndc_x, ndc_last),
                                         splot::Point2F(next_ndc_x, next_ndc_first), kLineColor,
                                         1.0F);
      }
    }
  } else {
    // Render raw data (no decimation)
    constexpr size_t kBatchSize = 140000;

    size_t start_idx =
        static_cast<size_t>(std::lower_bound(g_state.x_data.begin(), g_state.x_data.end(), x_min) -
                            g_state.x_data.begin());
    size_t end_idx =
        static_cast<size_t>(std::lower_bound(g_state.x_data.begin(), g_state.x_data.end(), x_max) -
                            g_state.x_data.begin());
    if (end_idx < g_state.x_data.size()) {
      end_idx++;
    }

    g_state.last_rendered_points = (end_idx > start_idx) ? (end_idx - start_idx) : 0;

    size_t segments_in_batch = 0;
    for (size_t i = start_idx; i + 1 < end_idx && i + 1 < g_state.x_data.size(); ++i) {
      float x0 = g_state.x_data[i];
      float y0 = g_state.y_data[i];
      float x1 = g_state.x_data[i + 1];
      float y1 = g_state.y_data[i + 1];

      auto px0 = static_cast<float>(g_state.plot_area.dataToPixelX(static_cast<double>(x0)));
      auto py0 = static_cast<float>(g_state.plot_area.dataToPixelY(static_cast<double>(y0)));
      auto px1 = static_cast<float>(g_state.plot_area.dataToPixelX(static_cast<double>(x1)));
      auto py1 = static_cast<float>(g_state.plot_area.dataToPixelY(static_cast<double>(y1)));

      g_state.line_renderer.addSegment(splot::Point2F(pixelToNdcX(px0, g_state.canvas_width),
                                                      pixelToNdcY(py0, g_state.canvas_height)),
                                       splot::Point2F(pixelToNdcX(px1, g_state.canvas_width),
                                                      pixelToNdcY(py1, g_state.canvas_height)),
                                       kLineColor, 1.0F);
      ++segments_in_batch;

      if (segments_in_batch >= kBatchSize) {
        g_state.line_renderer.draw(g_state.canvas_width, g_state.canvas_height);
        g_state.line_renderer.beginBatch();
        segments_in_batch = 0;
      }
    }
  }
}

void renderStatsOverlay() {
  float start_x = static_cast<float>(g_state.plot_area.left());
  float y = 20.0F;
  float spacing = 200.0F;
  float x = start_x;

  char buf[256];

  // Rendered points
  std::snprintf(buf, sizeof(buf), "Rendered: %zu", g_state.last_rendered_points);
  g_state.text_renderer.drawText(buf, x, y, 18.0F, kTextColor);
  x += spacing;

  // Sampling status
  std::snprintf(buf, sizeof(buf), "Sampling [S]: %s", g_state.sampling_enabled ? "ON" : "OFF");
  g_state.text_renderer.drawText(buf, x, y, 18.0F,
                                 g_state.sampling_enabled ? kActiveColor : kInactiveColor);
  x += spacing;

  // View range
  std::snprintf(buf, sizeof(buf), "Range: %.0f - %.0f", kTestXMin, kTestXMax);
  g_state.text_renderer.drawText(buf, x, y, 18.0F, kTextColor);

  // Instructions
  y = 48.0F;
  x = start_x;
  g_state.text_renderer.drawText("[S]: Toggle sampling  |  [P]: Screenshot", x, y, 14.0F,
                                 splot::Color::rgba(0.6F, 0.6F, 0.6F, 1.0F));
}

// =============================================================================
// Screenshot
// =============================================================================

void takeScreenshot() {
  const char* mode = g_state.sampling_enabled ? "sampling_on" : "sampling_off";
  char filename[256];
  std::snprintf(filename, sizeof(filename), "/tmp/decimation_test_%s.png", mode);

  std::printf("\n=== Screenshot Request ===\n");
  std::printf("Please use external screenshot tool to capture: %s\n", filename);
  std::printf("Current mode: %s\n", mode);
  std::printf("Rendered points: %zu\n\n", g_state.last_rendered_points);
}

// =============================================================================
// Sokol Callbacks
// =============================================================================

void init() {
  sg_desc desc = {};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  g_state.renderer.init();
  g_state.line_renderer.init();
  g_state.text_renderer.init();

  generateData();

  // Setup plot area
  g_state.plot_area.setCanvasSize(1920, 1080);
  g_state.plot_area.setMargins(splot::Margins{ 60, 20, 100, 40 });
  g_state.plot_area.setXRange(splot::RangeD(kTestXMin, kTestXMax));
  g_state.plot_area.setYRange(splot::RangeD(g_state.y_min, g_state.y_max));

  // Setup grid
  g_state.grid = std::make_unique<splot::PlotGrid>(&g_state.plot_area.xScaleMap(),
                                                   &g_state.plot_area.yScaleMap());
  splot::GridConfig major_config;
  major_config.enabled = true;
  major_config.color = kGridColor;
  major_config.alpha = 0.5F;
  major_config.line_width = 1.0F;
  g_state.grid->setMajorGridConfig(major_config);

  splot::GridConfig minor_config;
  minor_config.enabled = false;
  g_state.grid->setMinorGridConfig(minor_config);

  // Setup axes
  g_state.left_axis =
      std::make_unique<splot::PlotAxis>(splot::AxisPosition::LEFT, &g_state.plot_area.yScaleMap());
  g_state.left_axis->setAxisColor(kTextColor);
  g_state.left_axis->setLabelColor(kTextColor);

  g_state.bottom_axis = std::make_unique<splot::PlotAxis>(splot::AxisPosition::BOTTOM,
                                                          &g_state.plot_area.xScaleMap());
  g_state.bottom_axis->setAxisColor(kTextColor);
  g_state.bottom_axis->setLabelColor(kTextColor);

  std::printf("\n=== Decimation Pixel-Perfect Test ===\n");
  std::printf("Zoomed to X range: %.0f - %.0f\n", kTestXMin, kTestXMax);
  std::printf("\nControls:\n");
  std::printf("  S: Toggle sampling (compare visual output)\n");
  std::printf("  P: Take screenshot (use external tool)\n");
  std::printf("  Escape: Quit\n\n");
  std::printf("Instructions:\n");
  std::printf("1. Take screenshot with sampling ON\n");
  std::printf("2. Press S to disable sampling\n");
  std::printf("3. Take screenshot with sampling OFF\n");
  std::printf("4. Compare screenshots - they should be IDENTICAL\n\n");
}

void frame() {
  g_state.canvas_width = sapp_width();
  g_state.canvas_height = sapp_height();
  g_state.plot_area.setCanvasSize(g_state.canvas_width, g_state.canvas_height);

  g_state.renderer.setClearColor(kBackgroundColor);
  g_state.renderer.beginFrame();

  // Render grid
  splot::adapters::applyPlotAreaClip(g_state.plot_area);
  g_state.line_renderer.beginBatch();
  g_state.grid->render(g_state.line_renderer, g_state.plot_area, g_state.canvas_width,
                       g_state.canvas_height);
  g_state.line_renderer.draw(g_state.canvas_width, g_state.canvas_height);

  // Render curve
  g_state.line_renderer.beginBatch();
  renderCurve();
  g_state.line_renderer.draw(g_state.canvas_width, g_state.canvas_height);

  splot::adapters::clearPlotAreaClip(g_state.canvas_width, g_state.canvas_height);

  // Render axes
  g_state.line_renderer.beginBatch();
  g_state.text_renderer.beginFrame(g_state.canvas_width, g_state.canvas_height);
  g_state.left_axis->render(g_state.line_renderer, g_state.text_renderer, g_state.plot_area,
                            g_state.canvas_width, g_state.canvas_height);
  g_state.bottom_axis->render(g_state.line_renderer, g_state.text_renderer, g_state.plot_area,
                              g_state.canvas_width, g_state.canvas_height);
  g_state.line_renderer.draw(g_state.canvas_width, g_state.canvas_height);

  // Render stats
  renderStatsOverlay();
  g_state.text_renderer.flush(g_state.canvas_width, g_state.canvas_height);

  g_state.renderer.endFrame();

  if (g_state.take_screenshot) {
    takeScreenshot();
    g_state.take_screenshot = false;
  }
}

void event(const sapp_event* e) {
  switch (e->type) {
    case SAPP_EVENTTYPE_KEY_DOWN:
      switch (e->key_code) {
        case SAPP_KEYCODE_ESCAPE:
          sapp_quit();
          break;

        case SAPP_KEYCODE_S:
          g_state.sampling_enabled = !g_state.sampling_enabled;
          std::printf("Sampling: %s\n", g_state.sampling_enabled ? "ON" : "OFF");
          break;

        case SAPP_KEYCODE_P:
          g_state.take_screenshot = true;
          break;

        default:
          break;
      }
      break;

    default:
      break;
  }
}

void cleanup() {
  g_state.left_axis.reset();
  g_state.bottom_axis.reset();
  g_state.grid.reset();
  g_state.text_renderer.shutdown();
  g_state.line_renderer.shutdown();
  g_state.renderer.shutdown();
  sg_shutdown();
}

}  // namespace

sapp_desc sokol_main([[maybe_unused]] int argc, [[maybe_unused]] char* argv[]) {
  sapp_desc desc = {};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 1920;
  desc.height = 1080;
  desc.window_title = "Splot - Decimation Pixel-Perfect Test";
  desc.high_dpi = true;
  desc.logger.func = slog_func;
  return desc;
}
