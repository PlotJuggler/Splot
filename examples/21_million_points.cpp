/**
 * @file 21_million_points.cpp
 * @brief Million Points Demo - Milestone M5.7
 *
 * Showcase demo replicating ChartGPU's Million Points example to demonstrate
 * Splot's performance with 1,000,000 points.
 *
 * Features:
 * - 1,000,000 points with deterministic noisy sine wave (xorshift32 PRNG)
 * - Horizontal-only zoom (mouse wheel) and pan (left drag)
 * - Sampling toggle (S key) - enables/disables decimation
 * - Real-time stats: FPS, Total points, Rendered points
 * - Dark theme matching ChartGPU aesthetic
 *
 * Controls:
 * - Mouse wheel: Horizontal zoom in/out
 * - Left drag: Horizontal pan
 * - S: Toggle sampling (decimation) on/off
 * - R: Reset zoom to full view
 * - Escape: Quit
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"
#include "sokol_time.h"

#include "splot/color.h"
#include "splot/decimated_series.h"
#include "splot/line_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_axis.h"
#include "splot/plot_grid.h"
#include "splot/plot_magnifier.h"
#include "splot/plot_panner.h"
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

constexpr size_t kNumPoints = 1'000'000;
constexpr double kSineFreq = 0.012;  // Primary sine frequency
constexpr double kLowFreq = 0.0017;  // Low-frequency modulation
constexpr double kNoiseAmp = 0.35;   // Noise amplitude
constexpr uint32_t kPrngSeed = 0x12345678;

// Dark theme colors (ChartGPU-style)
const splot::Color kBackgroundColor = splot::Color::rgb(0.102F, 0.102F, 0.180F);  // #1a1a2e
const splot::Color kLineColor = splot::Color::rgb(0.29F, 0.62F, 1.0F);            // #4a9eff
const splot::Color kGridColor = splot::Color::rgba(0.3F, 0.3F, 0.3F, 0.5F);
const splot::Color kTextColor = splot::Color::rgb(0.8F, 0.8F, 0.8F);
const splot::Color kActiveColor = splot::Color::rgb(0.3F, 0.9F, 0.3F);    // Green for ON
const splot::Color kInactiveColor = splot::Color::rgb(0.9F, 0.3F, 0.3F);  // Red for OFF

// =============================================================================
// xorshift32 PRNG (same as ChartGPU for reproducibility)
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
  splot::PlotMagnifier* magnifier = nullptr;
  splot::PlotPanner* panner = nullptr;

  // Data
  splot::DecimatedSeries series;

  // View state
  double orig_x_min = 0.0;
  double orig_x_max = 0.0;
  double orig_y_min = 0.0;
  double orig_y_max = 0.0;

  // Canvas dimensions
  int canvas_width = 1280;
  int canvas_height = 720;

  // State toggles
  bool sampling_enabled = true;

  // FPS tracking (rolling 60-frame average)
  static constexpr int kFpsWindowSize = 60;
  std::vector<double> frame_times;
  int frame_time_index = 0;
  double fps = 0.0;
  uint64_t last_time = 0;

  // Stats
  size_t last_rendered_points = 0;
};

AppState g_state;

// =============================================================================
// Data Generation
// =============================================================================

void generateData() {
  std::vector<float> x_values(kNumPoints);
  std::vector<float> y_values(kNumPoints);

  uint32_t prng_state = kPrngSeed;

  double y_min = 1e9;
  double y_max = -1e9;

  for (size_t i = 0; i < kNumPoints; ++i) {
    double x = static_cast<double>(i);
    double y = std::sin(x * kSineFreq) * 0.95 + std::sin(x * kLowFreq + 1.1) * 0.6 +
               (rand01(prng_state) - 0.5) * kNoiseAmp;

    x_values[i] = static_cast<float>(x);
    y_values[i] = static_cast<float>(y);

    y_min = std::min(y_min, y);
    y_max = std::max(y_max, y);
  }

  g_state.series.setData(x_values.data(), y_values.data(), kNumPoints);
  g_state.series.setDecimationEnabled(g_state.sampling_enabled);
  g_state.series.setM4Enabled(true);  // Use M4 for error-free rendering

  // Store original bounds with padding
  g_state.orig_x_min = 0.0;
  g_state.orig_x_max = static_cast<double>(kNumPoints - 1);
  double y_padding = (y_max - y_min) * 0.1;
  g_state.orig_y_min = y_min - y_padding;
  g_state.orig_y_max = y_max + y_padding;
}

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
// Rendering
// =============================================================================

void renderCurve() {
  if (g_state.series.size() == 0) {
    return;
  }

  float x_min = static_cast<float>(g_state.plot_area.xScaleMap().dataMin());
  float x_max = static_cast<float>(g_state.plot_area.xScaleMap().dataMax());

  if (x_max <= x_min) {
    return;
  }

  // Calculate pixel count for decimation
  size_t pixel_count = static_cast<size_t>(g_state.plot_area.width());

  // Determine if we should use decimated rendering
  bool use_m4 = g_state.sampling_enabled && g_state.series.isM4Enabled();
  bool use_minmax = g_state.sampling_enabled && !use_m4;

  // Try M4 decimation first (if enabled)
  if (use_m4) {
    // Note: getM4Lines returns empty if < 2 points per pixel (avoids artifacts)
    splot::RangeF x_range(x_min, x_max);
    auto m4_lines = g_state.series.getM4Lines(pixel_count, x_range);

    if (!m4_lines.empty()) {
      // Use M4 decimated rendering
      g_state.last_rendered_points = m4_lines.size() * 4;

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

        float ndc_x_first = pixelToNdcX(px_first, g_state.canvas_width);
        float ndc_first = pixelToNdcY(py_first, g_state.canvas_height);
        float ndc_min = pixelToNdcY(py_min, g_state.canvas_height);
        float ndc_max = pixelToNdcY(py_max, g_state.canvas_height);
        float ndc_last = pixelToNdcY(py_last, g_state.canvas_height);

        // M4 pattern: first -> min -> max -> last (vertical line at x_first)
        if (ndc_first != ndc_min) {
          g_state.line_renderer.addSegment(ndc_x_first, ndc_first, ndc_x_first, ndc_min, kLineColor,
                                           1.0F);
        }
        if (ndc_min != ndc_max) {
          g_state.line_renderer.addSegment(ndc_x_first, ndc_min, ndc_x_first, ndc_max, kLineColor,
                                           1.0F);
        }
        if (ndc_max != ndc_last) {
          g_state.line_renderer.addSegment(ndc_x_first, ndc_max, ndc_x_first, ndc_last, kLineColor,
                                           1.0F);
        }

        // Connect to next column: use x_last from this column and x_first from next
        if (i + 1 < m4_lines.size()) {
          auto px_last = static_cast<float>(
              g_state.plot_area.dataToPixelX(static_cast<double>(m4_lines[i].x_last)));
          auto next_px_first = static_cast<float>(
              g_state.plot_area.dataToPixelX(static_cast<double>(m4_lines[i + 1].x_first)));
          auto next_py_first = static_cast<float>(
              g_state.plot_area.dataToPixelY(static_cast<double>(m4_lines[i + 1].first)));
          float ndc_x_last = pixelToNdcX(px_last, g_state.canvas_width);
          float next_ndc_x_first = pixelToNdcX(next_px_first, g_state.canvas_width);
          float next_ndc_first = pixelToNdcY(next_py_first, g_state.canvas_height);
          g_state.line_renderer.addSegment(ndc_x_last, ndc_last, next_ndc_x_first, next_ndc_first,
                                           kLineColor, 1.0F);
        }
      }
      return;  // M4 rendering done
    }
    // M4 returned empty (too few points) - fall through to raw rendering
  }

  // Try Min-Max decimation
  if (use_minmax) {
    splot::RangeF x_range(x_min, x_max);
    auto minmax_lines = g_state.series.getVerticalLines(pixel_count, x_range);

    if (!minmax_lines.empty()) {
      // Use Min-Max decimated rendering
      g_state.last_rendered_points = minmax_lines.size() * 2;

      for (size_t i = 0; i < minmax_lines.size(); ++i) {
        auto px = static_cast<float>(
            g_state.plot_area.dataToPixelX(static_cast<double>(minmax_lines[i].x)));
        auto py_min = static_cast<float>(
            g_state.plot_area.dataToPixelY(static_cast<double>(minmax_lines[i].y_min)));
        auto py_max = static_cast<float>(
            g_state.plot_area.dataToPixelY(static_cast<double>(minmax_lines[i].y_max)));

        float ndc_x = pixelToNdcX(px, g_state.canvas_width);
        float ndc_min = pixelToNdcY(py_min, g_state.canvas_height);
        float ndc_max = pixelToNdcY(py_max, g_state.canvas_height);

        if (ndc_min != ndc_max) {
          g_state.line_renderer.addSegment(ndc_x, ndc_min, ndc_x, ndc_max, kLineColor, 1.0F);
        }

        // Connect to next
        if (i + 1 < minmax_lines.size()) {
          auto next_px = static_cast<float>(
              g_state.plot_area.dataToPixelX(static_cast<double>(minmax_lines[i + 1].x)));
          auto next_py_max = static_cast<float>(
              g_state.plot_area.dataToPixelY(static_cast<double>(minmax_lines[i + 1].y_max)));
          float next_ndc_x = pixelToNdcX(next_px, g_state.canvas_width);
          float next_ndc_max = pixelToNdcY(next_py_max, g_state.canvas_height);
          g_state.line_renderer.addSegment(ndc_x, ndc_max, next_ndc_x, next_ndc_max, kLineColor,
                                           1.0F);
        }
      }
      return;  // Min-Max rendering done
    }
    // Min-Max returned empty (too few points) - fall through to raw rendering
  }

  // Render raw data (fallback when decimation is off or not beneficial)
  // Uses batched rendering to handle large segment counts (LineRenderer limit is 150K)
  constexpr size_t kBatchSize = 140000;  // Leave headroom below LineRenderer's 150K limit

  size_t start_idx = g_state.series.findIndexForX(x_min);
  size_t end_idx = g_state.series.findIndexForX(x_max);
  if (end_idx < g_state.series.size()) {
    end_idx++;  // Include one point past the range
  }

  g_state.last_rendered_points = (end_idx > start_idx) ? (end_idx - start_idx) : 0;

  size_t segments_in_batch = 0;
  for (size_t i = start_idx; i + 1 < end_idx && i + 1 < g_state.series.size(); ++i) {
    float x0 = g_state.series.getX(i);
    float y0 = g_state.series.getY(i);
    float x1 = g_state.series.getX(i + 1);
    float y1 = g_state.series.getY(i + 1);

    auto px0 = static_cast<float>(g_state.plot_area.dataToPixelX(static_cast<double>(x0)));
    auto py0 = static_cast<float>(g_state.plot_area.dataToPixelY(static_cast<double>(y0)));
    auto px1 = static_cast<float>(g_state.plot_area.dataToPixelX(static_cast<double>(x1)));
    auto py1 = static_cast<float>(g_state.plot_area.dataToPixelY(static_cast<double>(y1)));

    g_state.line_renderer.addSegment(pixelToNdcX(px0, g_state.canvas_width),
                                     pixelToNdcY(py0, g_state.canvas_height),
                                     pixelToNdcX(px1, g_state.canvas_width),
                                     pixelToNdcY(py1, g_state.canvas_height), kLineColor, 1.0F);
    ++segments_in_batch;

    // Flush batch when reaching limit
    if (segments_in_batch >= kBatchSize) {
      g_state.line_renderer.draw(g_state.canvas_width, g_state.canvas_height);
      g_state.line_renderer.beginBatch();
      segments_in_batch = 0;
    }
  }
}

void renderStatsOverlay() {
  // Position stats in top margin (above plot area), arranged horizontally
  float start_x = static_cast<float>(g_state.plot_area.left());
  float y = 20.0F;         // Near top of window
  float spacing = 180.0F;  // Horizontal spacing between items
  float x = start_x;

  char buf[256];

  // FPS
  std::snprintf(buf, sizeof(buf), "FPS: %.1f", g_state.fps);
  g_state.text_renderer.drawText(buf, x, y, 18.0F, kTextColor.toUint32());
  x += spacing;

  // Total points
  std::snprintf(buf, sizeof(buf), "Total: %zu", kNumPoints);
  g_state.text_renderer.drawText(buf, x, y, 18.0F, kTextColor.toUint32());
  x += spacing;

  // Rendered points
  std::snprintf(buf, sizeof(buf), "Rendered: %zu", g_state.last_rendered_points);
  g_state.text_renderer.drawText(buf, x, y, 18.0F, kTextColor.toUint32());
  x += spacing;

  // Sampling status
  std::snprintf(buf, sizeof(buf), "Sampling [S]: %s", g_state.sampling_enabled ? "ON" : "OFF");
  g_state.text_renderer.drawText(buf, x, y, 18.0F,
                                 g_state.sampling_enabled ? kActiveColor.toUint32() :
                                                            kInactiveColor.toUint32());

  // Second row with controls info
  y = 48.0F;
  x = start_x;
  g_state.text_renderer.drawText("Mouse wheel: Zoom  |  Left drag: Pan  |  [R]: Reset", x, y, 14.0F,
                                 splot::Color::rgba(0.6F, 0.6F, 0.6F, 1.0F).toUint32());
}

void resetView() {
  g_state.plot_area.setXRange(splot::RangeD(g_state.orig_x_min, g_state.orig_x_max));
  g_state.plot_area.setYRange(splot::RangeD(g_state.orig_y_min, g_state.orig_y_max));
}

// =============================================================================
// Sokol Callbacks
// =============================================================================

void init() {
  stm_setup();

  sg_desc desc = {};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  g_state.renderer.init();
  g_state.line_renderer.init();
  g_state.text_renderer.init();

  // Generate 1M points
  generateData();

  // Setup plot area with margin for stats overlay at top
  g_state.plot_area.setCanvasSize(1280, 720);
  g_state.plot_area.setMargins(60, 20, 100, 40);  // Top margin: 100px for stats
  resetView();

  // Set zoom base to prevent zooming/panning beyond data bounds
  g_state.plot_area.setZoomBase(splot::RectF::fromCoords(g_state.orig_x_min, g_state.orig_y_min,
                                                         g_state.orig_x_max, g_state.orig_y_max));

  // Setup grid with dark theme colors
  g_state.grid = std::make_unique<splot::PlotGrid>(&g_state.plot_area.xScaleMap(),
                                                   &g_state.plot_area.yScaleMap());
  splot::GridConfig major_config;
  major_config.enabled = true;
  major_config.color = kGridColor.toUint32();
  major_config.alpha = 0.5F;
  major_config.line_width = 1.0F;
  g_state.grid->setMajorGridConfig(major_config);

  splot::GridConfig minor_config;
  minor_config.enabled = false;
  g_state.grid->setMinorGridConfig(minor_config);

  // Setup axes with dark theme colors
  g_state.left_axis =
      std::make_unique<splot::PlotAxis>(splot::AxisPosition::LEFT, &g_state.plot_area.yScaleMap());
  g_state.left_axis->setAxisColor(kTextColor.toUint32());
  g_state.left_axis->setLabelColor(kTextColor.toUint32());

  g_state.bottom_axis = std::make_unique<splot::PlotAxis>(splot::AxisPosition::BOTTOM,
                                                          &g_state.plot_area.xScaleMap());
  g_state.bottom_axis->setAxisColor(kTextColor.toUint32());
  g_state.bottom_axis->setLabelColor(kTextColor.toUint32());

  // Setup magnifier for horizontal-only zoom
  g_state.magnifier = new splot::PlotMagnifier(g_state.plot_area);
  g_state.magnifier->setZoomMode(splot::ZoomMode::X_AXIS);
  g_state.magnifier->setZoomFactor(0.15);  // 15% per tick for smooth zoom
  g_state.magnifier->setMaxRange(g_state.orig_x_max - g_state.orig_x_min);  // Limit max zoom out

  // Setup panner for horizontal-only pan with left mouse button
  g_state.panner = new splot::PlotPanner(g_state.plot_area);
  g_state.panner->setPanButton(splot::PanButton::LEFT);
  g_state.panner->setPanMode(splot::PanMode::X_AXIS);

  g_state.last_time = stm_now();
  g_state.frame_times.resize(static_cast<size_t>(AppState::kFpsWindowSize), 0.0);

  std::printf("\n=== Million Points Demo (M5.7) ===\n");
  std::printf("Rendering %zu points with M4 decimation\n", kNumPoints);
  std::printf("\nControls:\n");
  std::printf("  Mouse wheel: Horizontal zoom\n");
  std::printf("  Left drag:   Horizontal pan\n");
  std::printf("  S: Toggle sampling (decimation)\n");
  std::printf("  R: Reset zoom\n");
  std::printf("  Escape: Quit\n\n");
}

void frame() {
  // Update timing
  uint64_t now = stm_now();
  double dt = stm_sec(stm_diff(now, g_state.last_time));
  g_state.last_time = now;

  // Update FPS (rolling average)
  g_state.frame_times[static_cast<size_t>(g_state.frame_time_index)] = dt;
  g_state.frame_time_index = (g_state.frame_time_index + 1) % AppState::kFpsWindowSize;

  double total_time = 0.0;
  for (size_t i = 0; i < static_cast<size_t>(AppState::kFpsWindowSize); ++i) {
    total_time += g_state.frame_times[i];
  }
  if (total_time > 0.0) {
    g_state.fps = static_cast<double>(AppState::kFpsWindowSize) / total_time;
  }

  g_state.canvas_width = sapp_width();
  g_state.canvas_height = sapp_height();
  g_state.plot_area.setCanvasSize(g_state.canvas_width, g_state.canvas_height);

  // Begin frame
  g_state.renderer.setClearColor(kBackgroundColor);
  g_state.renderer.beginFrame();

  // 1. Render grid (clipped to plot area)
  splot::adapters::applyPlotAreaClip(g_state.plot_area);

  g_state.line_renderer.beginBatch();
  g_state.grid->render(g_state.line_renderer, g_state.plot_area, g_state.canvas_width,
                       g_state.canvas_height);
  g_state.line_renderer.draw(g_state.canvas_width, g_state.canvas_height);

  // 2. Render curve
  g_state.line_renderer.beginBatch();
  renderCurve();
  g_state.line_renderer.draw(g_state.canvas_width, g_state.canvas_height);

  // Clear clipping for overlay and axes
  splot::adapters::clearPlotAreaClip(g_state.canvas_width, g_state.canvas_height);

  // 3. Render axes (outside clip region)
  g_state.line_renderer.beginBatch();
  g_state.text_renderer.beginFrame(g_state.canvas_width, g_state.canvas_height);
  g_state.left_axis->render(g_state.line_renderer, g_state.text_renderer, g_state.plot_area,
                            g_state.canvas_width, g_state.canvas_height);
  g_state.bottom_axis->render(g_state.line_renderer, g_state.text_renderer, g_state.plot_area,
                              g_state.canvas_width, g_state.canvas_height);
  g_state.line_renderer.draw(g_state.canvas_width, g_state.canvas_height);

  // 4. Render stats overlay
  renderStatsOverlay();
  g_state.text_renderer.flush(g_state.canvas_width, g_state.canvas_height);

  g_state.renderer.endFrame();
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
          g_state.series.setDecimationEnabled(g_state.sampling_enabled);
          std::printf("Sampling: %s\n", g_state.sampling_enabled ? "ON" : "OFF");
          break;

        case SAPP_KEYCODE_R:
          resetView();
          std::printf("View reset\n");
          break;

        default:
          break;
      }
      break;

    case SAPP_EVENTTYPE_MOUSE_SCROLL: {
      splot::ScrollEvent scroll_evt = splot::adapters::fromSokol(e);
      g_state.magnifier->onScroll(scroll_evt);
      break;
    }

    case SAPP_EVENTTYPE_MOUSE_DOWN:
    case SAPP_EVENTTYPE_MOUSE_UP: {
      splot::MouseButtonEvent btn_evt = splot::adapters::mouseButtonFromSokol(e);
      g_state.panner->onMouseButton(btn_evt);
      break;
    }

    case SAPP_EVENTTYPE_MOUSE_MOVE: {
      splot::MouseMoveEvent move_evt = splot::adapters::mouseMoveFromSokol(e);
      g_state.panner->onMouseMove(move_evt);
      break;
    }

    default:
      break;
  }
}

void cleanup() {
  delete g_state.panner;
  delete g_state.magnifier;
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
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot - Million Points Demo (M5.7)";
  desc.high_dpi = true;
  desc.logger.func = slog_func;
  return desc;
}
