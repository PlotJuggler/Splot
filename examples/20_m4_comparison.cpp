/**
 * @file 20_m4_comparison.cpp
 * @brief M4 Decimated vs Raw Comparison
 *
 * Demonstrates the visual fidelity of M4 decimation by comparing
 * decimated rendering (left) against raw point rendering (right).
 *
 * M4 stores 4 values per pixel column (first, min, max, last),
 * preserving temporal order and eliminating false pixel artifacts.
 *
 * Research basis: Jugel et al., 2014 VLDB - M4 produces 0 false pixels.
 *
 * Controls:
 * - D: Toggle decimation on/off (left side only)
 * - Up/Down: Increase/decrease frequency (to see detail differences)
 * - Left/Right: Increase/decrease point count
 * - Escape: Quit
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"
#include "sokol_time.h"

#include "splot/color.h"
#include "splot/point.h"
#include "splot/renderer.h"
#include "splot/line_renderer.h"
#include "splot/m4_decimation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

// Constants
constexpr float PI = 3.14159265358979F;
constexpr float LINE_WIDTH = 0.1F;

splot::Renderer renderer;
splot::LineRenderer line_renderer;

// Data arrays
std::vector<float> x_data;
std::vector<float> y_data;

// Parameters
size_t point_count = 100000;      // Number of points to generate
float signal_frequency = 500.0F;  // Hz - higher shows more difference
bool use_decimation = true;
uint64_t last_time = 0;

// Performance tracking
double last_frame_time = 0.0;
int frame_count = 0;

/**
 * @brief Generate a challenging test signal
 *
 * The signal has high frequency components that will reveal differences
 * between decimated and raw rendering. Key features:
 * - High frequency sine wave
 * - Rapid transitions
 */
void generateTestSignal(size_t count, float frequency) {
  x_data.resize(count);
  y_data.resize(count);

  float time_span = 2.0F;  // 2 seconds of data
  float dt = time_span / static_cast<float>(count);

  for (size_t i = 0; i < count; ++i) {
    float t = static_cast<float>(i) * dt;
    x_data[i] = t;

    // Multi-frequency signal with sharp transitions
    float base = 0.4F * std::sin(t * 2.0F * PI * frequency);

    // Add harmonics to create complex waveform
    float harmonic1 = 0.2F * std::sin(t * 2.0F * PI * frequency * 2.0F);
    float harmonic2 = 0.1F * std::sin(t * 2.0F * PI * frequency * 3.0F);

    // Add sawtooth-like component (creates rapid up/down transitions)
    float sawtooth = 0.15F * (2.0F * std::fmod(t * frequency * 0.5F, 1.0F) - 1.0F);

    y_data[i] = base + harmonic1 + harmonic2 + sawtooth;
  }
}

void setupData() {
  generateTestSignal(point_count, signal_frequency);
}

void renderM4Side(int fb_width) {
  if (x_data.empty()) {
    return;
  }

  float x_min = x_data.front();
  float x_max = x_data.back();
  if (x_max <= x_min) {
    return;
  }

  size_t pixel_count = static_cast<size_t>(fb_width / 2);  // Half screen

  if (use_decimation) {
    // Render using M4 decimation
    auto lines = splot::computeM4Lines(x_data.data(), y_data.data(), x_data.size(), pixel_count,
                                       splot::RangeF(x_min, x_max));
    if (lines.empty()) {
      return;
    }

    for (size_t i = 0; i < lines.size(); ++i) {
      float norm_x = (lines[i].x_first - x_min) / (x_max - x_min);
      float screen_x = -0.95F + norm_x * 0.9F;  // Left half of screen

      float y_first = lines[i].first * 0.4F;
      float y_min = lines[i].min * 0.4F;
      float y_max = lines[i].max * 0.4F;
      float y_last = lines[i].last * 0.4F;

      // M4 pattern: first -> min -> max -> last within column
      if (y_first != y_min) {
        float pts[4] = { screen_x, y_first, screen_x, y_min };
        line_renderer.addLineStrip(pts, 2, splot::Color::rgb(0.3F, 0.9F, 0.3F), LINE_WIDTH);
      }
      if (y_min != y_max) {
        float pts[4] = { screen_x, y_min, screen_x, y_max };
        line_renderer.addLineStrip(pts, 2, splot::Color::rgb(0.3F, 0.9F, 0.3F), LINE_WIDTH);
      }
      if (y_max != y_last) {
        float pts[4] = { screen_x, y_max, screen_x, y_last };
        line_renderer.addLineStrip(pts, 2, splot::Color::rgb(0.3F, 0.9F, 0.3F), LINE_WIDTH);
      }

      // Connect to next: last -> first of next
      if (i + 1 < lines.size()) {
        float next_norm_x = (lines[i + 1].x_first - x_min) / (x_max - x_min);
        float next_x = -0.95F + next_norm_x * 0.9F;
        float next_first = lines[i + 1].first * 0.4F;
        float conn[4] = { screen_x, y_last, next_x, next_first };
        line_renderer.addLineStrip(conn, 2, splot::Color::rgb(0.3F, 0.9F, 0.3F), LINE_WIDTH);
      }
    }
  } else {
    // Decimation off: render raw data on left side too
    for (size_t i = 0; i + 1 < x_data.size(); ++i) {
      float norm_x0 = (x_data[i] - x_min) / (x_max - x_min);
      float norm_x1 = (x_data[i + 1] - x_min) / (x_max - x_min);
      float sx0 = -0.95F + norm_x0 * 0.9F;
      float sx1 = -0.95F + norm_x1 * 0.9F;
      float sy0 = y_data[i] * 0.4F;
      float sy1 = y_data[i + 1] * 0.4F;
      float pts[4] = { sx0, sy0, sx1, sy1 };
      line_renderer.addLineStrip(pts, 2, splot::Color::rgba(0.3F, 0.9F, 0.3F, 1.0F), LINE_WIDTH);
    }
  }
}

void renderRawSide(int /*fb_width*/) {
  if (x_data.empty()) {
    return;
  }

  float x_min = x_data.front();
  float x_max = x_data.back();
  if (x_max <= x_min) {
    return;
  }

  // Render all raw points on right side
  for (size_t i = 0; i + 1 < x_data.size(); ++i) {
    float norm_x0 = (x_data[i] - x_min) / (x_max - x_min);
    float norm_x1 = (x_data[i + 1] - x_min) / (x_max - x_min);
    float sx0 = 0.05F + norm_x0 * 0.9F;  // Right half of screen
    float sx1 = 0.05F + norm_x1 * 0.9F;
    float sy0 = y_data[i] * 0.4F;
    float sy1 = y_data[i + 1] * 0.4F;
    float pts[4] = { sx0, sy0, sx1, sy1 };
    line_renderer.addLineStrip(pts, 2, splot::Color::rgb(0.3F, 0.9F, 0.9F), LINE_WIDTH);
  }
}

void init() {
  stm_setup();
  renderer.init();
  line_renderer.init();
  renderer.setClearColor(splot::Color::darkGray());
  last_time = stm_now();

  setupData();

  printf("\nM4 Decimated vs Raw Comparison\n");
  printf("==============================\n");
  printf("Left: M4 decimated | Right: Raw (all points)\n");
  printf("\nM4 stores 4 values per pixel (first, min, max, last)\n");
  printf("preserving temporal order and eliminating false pixels.\n");
  printf("\nControls:\n");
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

  // Render M4 (left side) - green
  renderM4Side(fb_width);

  // Render Raw (right side) - cyan
  renderRawSide(fb_width);

  // Draw center dividing line
  float div[4] = { 0.0F, -0.95F, 0.0F, 0.95F };
  line_renderer.addLineStrip(div, 2, splot::Color::rgb(0.5F, 0.5F, 0.5F), LINE_WIDTH * 2.0F);

  line_renderer.draw(fb_width, fb_height);

  renderer.endFrame();

  last_frame_time = dt;
  frame_count++;

  if (frame_count % 60 == 0) {
    printf("\rDecimation: %s | Points: %zuK | Freq: %.0f Hz | Frame: %.2f ms     ",
           use_decimation ? "ON" : "OFF", point_count / 1000, static_cast<double>(signal_frequency),
           last_frame_time * 1000.0);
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
      case SAPP_KEYCODE_D:
        use_decimation = !use_decimation;
        printf("\nDecimation: %s\n", use_decimation ? "ON" : "OFF");
        break;
      case SAPP_KEYCODE_UP:
        signal_frequency = std::min(signal_frequency + 100.0F, 5000.0F);
        setupData();
        printf("\nFrequency: %.0f Hz\n", static_cast<double>(signal_frequency));
        break;
      case SAPP_KEYCODE_DOWN:
        signal_frequency = std::max(signal_frequency - 100.0F, 50.0F);
        setupData();
        printf("\nFrequency: %.0f Hz\n", static_cast<double>(signal_frequency));
        break;
      case SAPP_KEYCODE_RIGHT:
        point_count = std::min(point_count + 50000, size_t{ 1000000 });
        setupData();
        printf("\nPoints: %zuK\n", point_count / 1000);
        break;
      case SAPP_KEYCODE_LEFT:
        if (point_count > 60000) {
          point_count -= 50000;
        } else {
          point_count = 10000;
        }
        setupData();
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
  desc.window_title = "Splot - M4 Decimated vs Raw Comparison";
  desc.icon.sokol_default = true;
  desc.logger.func = slog_func;
  desc.high_dpi = true;
  return desc;
}
