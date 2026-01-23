/**
 * @file 20_m4_comparison.cpp
 * @brief M4 Algorithm vs Min-Max Comparison - Milestone M5.5
 *
 * Demonstrates the difference between M4 (error-free) and Min-Max decimation.
 * M4 stores 4 values per pixel column (first, min, max, last) instead of 2,
 * eliminating false pixel artifacts by preserving temporal order.
 *
 * Research basis: Jugel et al., 2014 VLDB - M4 produces 0 false pixels
 * vs ~30 for min-max only.
 *
 * Controls:
 * - M: Toggle between M4 and Min-Max mode
 * - D: Toggle decimation (compare decimated vs raw)
 * - Up/Down: Increase/decrease frequency (to see artifact differences)
 * - Left/Right: Increase/decrease point count
 * - Escape: Quit
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"
#include "sokol_time.h"

#include "splot/renderer.h"
#include "splot/line_renderer.h"
#include "splot/decimated_series.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

// Constants
constexpr float PI = 3.14159265358979F;
constexpr float LINE_WIDTH = 0.1F;

splot::Renderer renderer;
splot::LineRenderer line_renderer;

// Series for comparison
splot::DecimatedSeries series_m4;
splot::DecimatedSeries series_minmax;

// Parameters
size_t point_count = 100000;      // Number of points to generate
float signal_frequency = 500.0F;  // Hz - higher shows more difference
bool use_decimation = true;
bool use_m4 = true;
uint64_t last_time = 0;

// Performance tracking
double last_frame_time = 0.0;
int frame_count = 0;

/**
 * @brief Generate a challenging test signal
 *
 * The signal has high frequency components that will reveal differences
 * between M4 and Min-Max decimation. Key features:
 * - High frequency sine wave
 * - Rapid transitions that cause false pixels in min-max
 */
void generateTestSignal(splot::DecimatedSeries& series, size_t count, float frequency) {
  std::vector<float> x(count);
  std::vector<float> y(count);

  float time_span = 2.0F;  // 2 seconds of data
  float dt = time_span / static_cast<float>(count);

  for (size_t i = 0; i < count; ++i) {
    float t = static_cast<float>(i) * dt;
    x[i] = t;

    // Multi-frequency signal with sharp transitions
    // This creates situations where min-max loses temporal information
    float base = 0.4F * std::sin(t * 2.0F * PI * frequency);

    // Add harmonics to create complex waveform
    float harmonic1 = 0.2F * std::sin(t * 2.0F * PI * frequency * 2.0F);
    float harmonic2 = 0.1F * std::sin(t * 2.0F * PI * frequency * 3.0F);

    // Add sawtooth-like component (creates rapid up/down transitions)
    float sawtooth = 0.15F * (2.0F * std::fmod(t * frequency * 0.5F, 1.0F) - 1.0F);

    y[i] = base + harmonic1 + harmonic2 + sawtooth;
  }

  series.setData(x.data(), y.data(), count);
}

void setupSeries() {
  // Generate test signals for both series
  generateTestSignal(series_m4, point_count, signal_frequency);
  generateTestSignal(series_minmax, point_count, signal_frequency);

  // Configure decimation modes
  series_m4.setDecimationEnabled(use_decimation);
  series_m4.setM4Enabled(use_m4);

  series_minmax.setDecimationEnabled(use_decimation);
  series_minmax.setM4Enabled(false);  // Always use min-max for comparison
}

void renderSeries(const splot::DecimatedSeries& series, int fb_width, float r, float g, float b,
                  float y_offset, bool use_m4_rendering) {
  if (series.size() == 0) {
    return;
  }

  float x_min = series.xMin();
  float x_max = series.xMax();
  if (x_max <= x_min) {
    return;
  }

  size_t pixel_count = static_cast<size_t>(fb_width / 2);  // Half screen for each

  if (use_m4_rendering && series.isM4Enabled()) {
    // Render using M4 lines
    auto lines = series.getM4Lines(pixel_count, splot::RangeF(x_min, x_max));
    if (lines.empty()) {
      return;
    }

    for (size_t i = 0; i < lines.size(); ++i) {
      float norm_x = (lines[i].x_first - x_min) / (x_max - x_min);
      float screen_x = -0.95F + norm_x * 0.9F;  // Left half of screen

      float y_first = lines[i].first * 0.4F + y_offset;
      float y_min = lines[i].min * 0.4F + y_offset;
      float y_max = lines[i].max * 0.4F + y_offset;
      float y_last = lines[i].last * 0.4F + y_offset;

      // M4 pattern: first -> min -> max -> last within column
      if (y_first != y_min) {
        float pts[4] = { screen_x, y_first, screen_x, y_min };
        line_renderer.addLineStrip(pts, 2, r, g, b, 1.0F, LINE_WIDTH);
      }
      if (y_min != y_max) {
        float pts[4] = { screen_x, y_min, screen_x, y_max };
        line_renderer.addLineStrip(pts, 2, r, g, b, 1.0F, LINE_WIDTH);
      }
      if (y_max != y_last) {
        float pts[4] = { screen_x, y_max, screen_x, y_last };
        line_renderer.addLineStrip(pts, 2, r, g, b, 1.0F, LINE_WIDTH);
      }

      // Connect to next: last -> first of next
      if (i + 1 < lines.size()) {
        float next_norm_x = (lines[i + 1].x_first - x_min) / (x_max - x_min);
        float next_x = -0.95F + next_norm_x * 0.9F;
        float next_first = lines[i + 1].first * 0.4F + y_offset;
        float conn[4] = { screen_x, y_last, next_x, next_first };
        line_renderer.addLineStrip(conn, 2, r, g, b, 1.0F, LINE_WIDTH);
      }
    }
  } else {
    // Render using Min-Max lines
    auto lines = series.getVerticalLines(pixel_count, splot::RangeF(x_min, x_max));
    if (lines.empty()) {
      return;
    }

    // Offset X for right side of screen when showing min-max comparison
    float x_offset = use_m4_rendering ? 0.0F : 1.0F;

    for (size_t i = 0; i < lines.size(); ++i) {
      float norm_x = (lines[i].x - x_min) / (x_max - x_min);
      float screen_x = -0.95F + x_offset + norm_x * 0.9F;

      float y_min_val = lines[i].y_min * 0.4F + y_offset;
      float y_max_val = lines[i].y_max * 0.4F + y_offset;

      // Draw vertical segment
      if (y_min_val != y_max_val) {
        float pts[4] = { screen_x, y_min_val, screen_x, y_max_val };
        line_renderer.addLineStrip(pts, 2, r, g, b, 1.0F, LINE_WIDTH);
      }

      // Connect to next
      if (i + 1 < lines.size()) {
        float next_norm_x = (lines[i + 1].x - x_min) / (x_max - x_min);
        float next_x = -0.95F + x_offset + next_norm_x * 0.9F;
        float next_max = lines[i + 1].y_max * 0.4F + y_offset;
        float conn[4] = { screen_x, y_max_val, next_x, next_max };
        line_renderer.addLineStrip(conn, 2, r, g, b, 1.0F, LINE_WIDTH);
      }
    }
  }
}

void init() {
  stm_setup();
  renderer.init();
  line_renderer.init();
  renderer.setClearColor(splot::Color::darkGray());
  last_time = stm_now();

  setupSeries();

  printf("\nM4 Algorithm vs Min-Max Comparison (M5.5)\n");
  printf("==========================================\n");
  printf("Left: M4 (error-free) | Right: Min-Max (may have artifacts)\n");
  printf("\nM4 stores 4 values per pixel (first, min, max, last)\n");
  printf("Min-Max stores 2 values per pixel (min, max)\n");
  printf("\nM4 preserves temporal order, eliminating false pixels.\n");
  printf("\nControls:\n");
  printf("  M: Toggle M4 mode (currently %s)\n", use_m4 ? "ON" : "OFF");
  printf("  D: Toggle decimation (currently %s)\n", use_decimation ? "ON" : "OFF");
  printf("  Up/Down: Change frequency (+/- 100 Hz)\n");
  printf("  Left/Right: Change point count (+/- 50K)\n");
  printf("  Escape: Quit\n");
  printf("\nPoints: %zuK | Frequency: %.0f Hz\n", point_count / 1000,
         static_cast<double>(signal_frequency));
}

void frame() {
  uint64_t now = stm_now();
  double dt = stm_sec(stm_diff(now, last_time));
  last_time = now;

  renderer.beginFrame();

  int fb_width = renderer.canvasWidth();
  int fb_height = renderer.canvasHeight();

  line_renderer.beginBatch();

  // Render M4 series (left side) - green
  renderSeries(series_m4, fb_width, 0.3F, 0.9F, 0.3F, 0.0F, true);

  // Render Min-Max series (right side) - cyan
  renderSeries(series_minmax, fb_width, 0.3F, 0.9F, 0.9F, 0.0F, false);

  // Draw center dividing line
  float div[4] = { 0.0F, -0.95F, 0.0F, 0.95F };
  line_renderer.addLineStrip(div, 2, 0.5F, 0.5F, 0.5F, 1.0F, LINE_WIDTH * 2.0F);

  line_renderer.draw(fb_width, fb_height);

  renderer.endFrame();

  last_frame_time = dt;
  frame_count++;

  if (frame_count % 60 == 0) {
    printf("\rM4: %s | Decimation: %s | Points: %zuK | Freq: %.0f Hz | Frame: %.2f ms     ",
           use_m4 ? "ON" : "OFF", use_decimation ? "ON" : "OFF", point_count / 1000,
           static_cast<double>(signal_frequency), last_frame_time * 1000.0);
    fflush(stdout);
  }
}

void cleanup() {
  line_renderer.shutdown();
  renderer.shutdown();
  printf("\n");
}

void event(const sapp_event* ev) {
  if (ev->type == SAPP_EVENTTYPE_KEY_DOWN) {
    switch (ev->key_code) {
      case SAPP_KEYCODE_ESCAPE:
        sapp_request_quit();
        break;
      case SAPP_KEYCODE_M:
        use_m4 = !use_m4;
        series_m4.setM4Enabled(use_m4);
        printf("\nM4 mode: %s\n", use_m4 ? "ON" : "OFF");
        break;
      case SAPP_KEYCODE_D:
        use_decimation = !use_decimation;
        series_m4.setDecimationEnabled(use_decimation);
        series_minmax.setDecimationEnabled(use_decimation);
        printf("\nDecimation: %s\n", use_decimation ? "ON" : "OFF");
        break;
      case SAPP_KEYCODE_UP:
        signal_frequency = std::min(signal_frequency + 100.0F, 5000.0F);
        setupSeries();
        printf("\nFrequency: %.0f Hz\n", static_cast<double>(signal_frequency));
        break;
      case SAPP_KEYCODE_DOWN:
        signal_frequency = std::max(signal_frequency - 100.0F, 50.0F);
        setupSeries();
        printf("\nFrequency: %.0f Hz\n", static_cast<double>(signal_frequency));
        break;
      case SAPP_KEYCODE_RIGHT:
        point_count = std::min(point_count + 50000, size_t{ 1000000 });
        setupSeries();
        printf("\nPoints: %zuK\n", point_count / 1000);
        break;
      case SAPP_KEYCODE_LEFT:
        if (point_count > 60000) {
          point_count -= 50000;
        } else {
          point_count = 10000;
        }
        setupSeries();
        printf("\nPoints: %zuK\n", point_count / 1000);
        break;
      default:
        break;
    }
  }
}

}  // anonymous namespace

sapp_desc sokol_main([[maybe_unused]] int argc, [[maybe_unused]] char* argv[]) {
  sapp_desc desc{};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot - M4 vs Min-Max Comparison (M5.5)";
  desc.icon.sokol_default = true;
  desc.logger.func = slog_func;
  desc.high_dpi = true;
  return desc;
}
