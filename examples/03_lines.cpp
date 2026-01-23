/**
 * @file 03_lines.cpp
 * @brief Antialiased line rendering example - Milestone M1.3
 *
 * Demonstrates:
 * - LineRenderer with fragment shader antialiasing
 * - Multiple sinusoidal curves at different line widths
 * - Line strip rendering for time-series data
 *
 * Controls:
 * - Up/Down: Increase/decrease all line widths
 * - Space: Toggle animation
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

#include <cmath>
#include <cstdio>

namespace {

splot::Renderer renderer;
splot::LineRenderer lineRenderer;

float baseWidth = 2.0f;
bool animate = true;
float animTime = 0.0f;
uint64_t lastTime = 0;

// Colors for different curves (like a typical plotting app)
struct CurveStyle {
  float r, g, b;
  float widthMultiplier;
  float frequency;
  float phase;
  float amplitude;
};

constexpr int NUM_CURVES = 6;
CurveStyle curves[NUM_CURVES] = {
  { 1.0f, 0.3f, 0.3f, 1.0f, 1.0f, 0.0f, 0.25f },   // Red - base frequency
  { 0.3f, 1.0f, 0.3f, 1.5f, 2.0f, 0.5f, 0.20f },   // Green - 2x frequency
  { 0.3f, 0.3f, 1.0f, 2.0f, 3.0f, 1.0f, 0.15f },   // Blue - 3x frequency
  { 1.0f, 1.0f, 0.3f, 0.5f, 0.5f, 0.3f, 0.30f },   // Yellow - 0.5x frequency
  { 1.0f, 0.3f, 1.0f, 1.25f, 1.5f, 0.7f, 0.18f },  // Magenta
  { 0.3f, 1.0f, 1.0f, 0.75f, 2.5f, 1.5f, 0.12f },  // Cyan
};

constexpr int POINTS_PER_CURVE = 200;

void init() {
  stm_setup();
  renderer.init();
  lineRenderer.init();
  renderer.setClearColor(splot::Color::darkGray());
  lastTime = stm_now();

  printf("Sinusoidal Line Rendering Demo (M1.3)\n");
  printf("Shows %d curves with different widths and frequencies\n", NUM_CURVES);
  printf("Controls: Up/Down = Width, Space = Animation, Escape = Quit\n");
  printf("Current base width: %.1f px\n", static_cast<double>(baseWidth));
}

void frame() {
  uint64_t now = stm_now();
  double dt = stm_sec(stm_diff(now, lastTime));
  lastTime = now;

  if (animate) {
    animTime += static_cast<float>(dt);
  }

  renderer.beginFrame();

  int fbWidth = renderer.canvasWidth();
  int fbHeight = renderer.canvasHeight();

  lineRenderer.beginBatch();

  // Draw each sinusoidal curve
  for (int c = 0; c < NUM_CURVES; ++c) {
    const CurveStyle& style = curves[c];
    float lineWidth = baseWidth * style.widthMultiplier;

    // Generate points for this curve
    float points[POINTS_PER_CURVE * 2];

    for (int i = 0; i < POINTS_PER_CURVE; ++i) {
      float t = static_cast<float>(i) / static_cast<float>(POINTS_PER_CURVE - 1);
      float x = -0.95f + t * 1.9f;  // X from -0.95 to +0.95

      // Y: sinusoidal with animation
      float y = style.amplitude * std::sin(t * 6.28318f * style.frequency + style.phase +
                                           animTime * (0.5f + style.frequency * 0.3f));

      // Offset each curve vertically to prevent overlap
      float yOffset = 0.7f - static_cast<float>(c) * 0.28f;
      y += yOffset;

      points[i * 2] = x;
      points[i * 2 + 1] = y;
    }

    lineRenderer.addLineStrip(points, POINTS_PER_CURVE,
                              splot::Color::rgb(style.r, style.g, style.b), lineWidth);
  }

  lineRenderer.draw(fbWidth, fbHeight);

  renderer.endFrame();
}

void cleanup() {
  lineRenderer.shutdown();
  renderer.shutdown();
}

void event(const sapp_event* ev) {
  if (ev->type == SAPP_EVENTTYPE_KEY_DOWN) {
    switch (ev->key_code) {
      case SAPP_KEYCODE_ESCAPE:
        sapp_request_quit();
        break;
      case SAPP_KEYCODE_UP:
        baseWidth = std::fmin(baseWidth + 0.5f, 10.0f);
        printf("Base line width: %.1f px\n", static_cast<double>(baseWidth));
        break;
      case SAPP_KEYCODE_DOWN:
        baseWidth = std::fmax(baseWidth - 0.5f, 0.5f);
        printf("Base line width: %.1f px\n", static_cast<double>(baseWidth));
        break;
      case SAPP_KEYCODE_SPACE:
        animate = !animate;
        printf("Animation: %s\n", animate ? "ON" : "OFF");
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
  desc.window_title = "Splot - Sinusoidal Lines Demo (M1.3)";
  desc.icon.sokol_default = true;
  desc.logger.func = slog_func;
  desc.high_dpi = true;
  return desc;
}
