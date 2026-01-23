/**
 * @file test_visual_decimation_identity.cpp
 * @brief Visual regression test: decimation vs raw rendering must be pixel-identical
 *
 * This test verifies that M4 decimation produces EXACTLY the same visual output
 * as raw rendering, pixel-for-pixel. Any sub-pixel shift indicates a bug.
 *
 * Test approach:
 * 1. Generate 10,000 points (enough to trigger decimation)
 * 2. Render without decimation (reference)
 * 3. Render with M4 decimation
 * 4. Compare screenshots - must be 100% identical
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/line_renderer.h"
#include "splot/m4_decimation.h"
#include "splot/plot_area.h"
#include "splot/renderer.h"
#include "splot/screenshot.h"
#include "splot/sokol_adapter.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {

// =============================================================================
// Test Configuration
// =============================================================================

constexpr int kCanvasWidth = 1920;
constexpr int kCanvasHeight = 1080;
constexpr size_t kNumPoints = 10000;  // Few points to test positioning (0.1 pts/pixel)
constexpr double kSineFreq = 0.001;
constexpr double kNoiseAmp = 0.3;  // Add noise
constexpr float kLineWidth = 1.0F;

// Dark theme colors (matching the screenshot)
const splot::Color kBackgroundColor = splot::Color::rgb(0.102F, 0.102F, 0.180F);  // #1a1a2e
const splot::Color kLineColor = splot::Color::rgb(0.29F, 0.62F, 1.0F);            // #4a9eff

// View range matching the screenshot (409000 to 415500)
constexpr double kViewXMin = 409000.0;
constexpr double kViewXMax = 415500.0;
constexpr double kViewYMin = -2.5;
constexpr double kViewYMax = 2.5;

// =============================================================================
// Test State
// =============================================================================

struct TestState {
  splot::Renderer renderer;
  splot::LineRenderer line_renderer;
  splot::PlotArea plot_area;

  std::vector<float> x_data;
  std::vector<float> y_data;
  bool use_decimation = false;

  int frame_count = 0;
  bool screenshot_taken = false;
};

TestState g_state;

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
// Data Generation (matching the screenshot pattern)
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

void generateData() {
  g_state.x_data.resize(kNumPoints);
  g_state.y_data.resize(kNumPoints);

  uint32_t prng_state = 0x12345678;

  // Generate sine wave with noise
  for (size_t i = 0; i < kNumPoints; ++i) {
    double x = kViewXMin + (static_cast<double>(i) / static_cast<double>(kNumPoints - 1)) *
                               (kViewXMax - kViewXMin);
    double y = std::sin(x * kSineFreq) * 2.0 + (rand01(prng_state) - 0.5) * kNoiseAmp;

    g_state.x_data[i] = static_cast<float>(x);
    g_state.y_data[i] = static_cast<float>(y);
  }

  std::printf("Generated %zu points in range [%.0f, %.0f] (%.2f pts/pixel)\n", kNumPoints,
              kViewXMin, kViewXMax,
              static_cast<double>(kNumPoints) / static_cast<double>(kCanvasWidth));
}

// =============================================================================
// Rendering
// =============================================================================

void renderCurve() {
  if (g_state.x_data.empty()) {
    return;
  }

  float x_min = static_cast<float>(kViewXMin);
  float x_max = static_cast<float>(kViewXMax);

  size_t pixel_count = static_cast<size_t>(g_state.plot_area.width());

  size_t rendered_count = 0;

  if (g_state.use_decimation) {
    // M4 decimation path
    auto m4_lines =
        splot::computeM4Lines(g_state.x_data.data(), g_state.y_data.data(), g_state.x_data.size(),
                              pixel_count, splot::RangeF(x_min, x_max));

    if (!m4_lines.empty()) {
      rendered_count = m4_lines.size() * 4;

      for (size_t i = 0; i < m4_lines.size(); ++i) {
        // Use x_first for the vertical line position
        auto px_first = static_cast<float>(
            g_state.plot_area.dataToPixelX(static_cast<double>(m4_lines[i].x_first)));
        auto py_first = static_cast<float>(
            g_state.plot_area.dataToPixelY(static_cast<double>(m4_lines[i].first)));
        auto py_min = static_cast<float>(
            g_state.plot_area.dataToPixelY(static_cast<double>(m4_lines[i].min)));
        auto py_max = static_cast<float>(
            g_state.plot_area.dataToPixelY(static_cast<double>(m4_lines[i].max)));
        auto py_last = static_cast<float>(
            g_state.plot_area.dataToPixelY(static_cast<double>(m4_lines[i].last)));

        float ndc_x_first = pixelToNdcX(px_first, kCanvasWidth);
        float ndc_first = pixelToNdcY(py_first, kCanvasHeight);
        float ndc_min = pixelToNdcY(py_min, kCanvasHeight);
        float ndc_max = pixelToNdcY(py_max, kCanvasHeight);
        float ndc_last = pixelToNdcY(py_last, kCanvasHeight);

        // M4 pattern: first -> min -> max -> last (vertical line at x_first)
        if (ndc_first != ndc_min) {
          g_state.line_renderer.addSegment(splot::Point2F(ndc_x_first, ndc_first),
                                           splot::Point2F(ndc_x_first, ndc_min), kLineColor,
                                           kLineWidth);
        }
        if (ndc_min != ndc_max) {
          g_state.line_renderer.addSegment(splot::Point2F(ndc_x_first, ndc_min),
                                           splot::Point2F(ndc_x_first, ndc_max), kLineColor,
                                           kLineWidth);
        }
        if (ndc_max != ndc_last) {
          g_state.line_renderer.addSegment(splot::Point2F(ndc_x_first, ndc_max),
                                           splot::Point2F(ndc_x_first, ndc_last), kLineColor,
                                           kLineWidth);
        }

        // Connect to next column: use x_last from this column and x_first from next
        if (i + 1 < m4_lines.size()) {
          auto px_last = static_cast<float>(
              g_state.plot_area.dataToPixelX(static_cast<double>(m4_lines[i].x_last)));
          auto next_px_first = static_cast<float>(
              g_state.plot_area.dataToPixelX(static_cast<double>(m4_lines[i + 1].x_first)));
          auto next_py_first = static_cast<float>(
              g_state.plot_area.dataToPixelY(static_cast<double>(m4_lines[i + 1].first)));
          float ndc_x_last = pixelToNdcX(px_last, kCanvasWidth);
          float next_ndc_x_first = pixelToNdcX(next_px_first, kCanvasWidth);
          float next_ndc_first = pixelToNdcY(next_py_first, kCanvasHeight);
          g_state.line_renderer.addSegment(splot::Point2F(ndc_x_last, ndc_last),
                                           splot::Point2F(next_ndc_x_first, next_ndc_first),
                                           kLineColor, kLineWidth);
        }
      }
    }
  } else {
    // Raw rendering path (reference)
    size_t start_idx = 0;
    size_t end_idx = g_state.x_data.size();

    rendered_count = end_idx - start_idx;

    for (size_t i = start_idx; i + 1 < end_idx; ++i) {
      float x0 = g_state.x_data[i];
      float y0 = g_state.y_data[i];
      float x1 = g_state.x_data[i + 1];
      float y1 = g_state.y_data[i + 1];

      auto px0 = static_cast<float>(g_state.plot_area.dataToPixelX(static_cast<double>(x0)));
      auto py0 = static_cast<float>(g_state.plot_area.dataToPixelY(static_cast<double>(y0)));
      auto px1 = static_cast<float>(g_state.plot_area.dataToPixelX(static_cast<double>(x1)));
      auto py1 = static_cast<float>(g_state.plot_area.dataToPixelY(static_cast<double>(y1)));

      g_state.line_renderer.addSegment(
          splot::Point2F(pixelToNdcX(px0, kCanvasWidth), pixelToNdcY(py0, kCanvasHeight)),
          splot::Point2F(pixelToNdcX(px1, kCanvasWidth), pixelToNdcY(py1, kCanvasHeight)),
          kLineColor, kLineWidth);
    }
  }

  std::printf("Mode: %s, Rendered: %zu points\n", g_state.use_decimation ? "DECIMATION" : "RAW",
              rendered_count);
}

// =============================================================================
// Screenshot (PNG export)
// =============================================================================

void takeScreenshot(const char* filename) {
  int width = sapp_width();
  int height = sapp_height();

  std::printf("\n=== Taking Screenshot ===\n");
  std::printf("File: %s\n", filename);
  std::printf("Resolution: %dx%d\n", width, height);
  std::printf("Mode: %s\n", g_state.use_decimation ? "DECIMATION" : "RAW");

  // Save screenshot using splot::saveScreenshot
  bool success = splot::saveScreenshot(filename, width, height);

  if (success) {
    std::printf("Screenshot saved successfully\n");
  } else {
    std::printf("Failed to save screenshot\n");
  }
  std::printf("=========================\n\n");

  g_state.screenshot_taken = true;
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

  // Parse command line to determine mode
  const char* mode = std::getenv("TEST_MODE");
  if (mode && std::strcmp(mode, "decimation") == 0) {
    g_state.use_decimation = true;
    std::printf("TEST MODE: DECIMATION\n");
  } else {
    g_state.use_decimation = false;
    std::printf("TEST MODE: RAW (reference)\n");
  }

  generateData();

  // Setup plot area (no margins, full canvas for pixel-perfect comparison)
  g_state.plot_area.setCanvasSize(kCanvasWidth, kCanvasHeight);
  g_state.plot_area.setMargins(splot::Margins{ 0, 0, 0, 0 });
  g_state.plot_area.setXRange(splot::RangeD(kViewXMin, kViewXMax));
  g_state.plot_area.setYRange(splot::RangeD(kViewYMin, kViewYMax));

  std::printf("Plot area: %dx%d\n", g_state.plot_area.width(), g_state.plot_area.height());
  std::printf("View range: X[%.0f, %.0f], Y[%.1f, %.1f]\n", kViewXMin, kViewXMax, kViewYMin,
              kViewYMax);
}

void frame() {
  g_state.frame_count++;

  g_state.renderer.setClearColor(kBackgroundColor);
  g_state.renderer.beginFrame();

  // Render curve
  g_state.line_renderer.beginBatch();
  renderCurve();
  g_state.line_renderer.draw(kCanvasWidth, kCanvasHeight);

  g_state.renderer.endFrame();

  // Take screenshot after a few frames (let rendering stabilize)
  if (g_state.frame_count == 5 && !g_state.screenshot_taken) {
    const char* filename = g_state.use_decimation ? "/tmp/decimation_identity_decimation.png" :
                                                    "/tmp/decimation_identity_raw.png";
    takeScreenshot(filename);
  }

  // Exit after screenshot
  if (g_state.frame_count > 10 && g_state.screenshot_taken) {
    sapp_quit();
  }
}

void cleanup() {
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
  desc.width = kCanvasWidth;
  desc.height = kCanvasHeight;
  desc.window_title = "Splot - Decimation Identity Test";
  desc.high_dpi = false;  // Disable high DPI for consistent pixel comparisons
  desc.logger.func = slog_func;
  return desc;
}
