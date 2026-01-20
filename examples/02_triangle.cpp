/**
 * @file 02_triangle.cpp
 * @brief Colored triangle example - Milestone M1.2
 *
 * Demonstrates:
 * - Using the Renderer class
 * - Drawing colored triangles
 * - Basic vertex specification
 */

// Sokol implementation - must be in exactly one .cpp file per executable
#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/renderer.h"

#include <cmath>

namespace {

splot::Renderer renderer;

void init() {
  renderer.init();
  renderer.setClearColor(splot::Color::darkGray());
}

void frame() {
  renderer.beginFrame();

  // Draw a colorful triangle in the center
  splot::Vertex vertices[] = {
    // Position (x, y)     Color (r, g, b, a)
    { 0.0f, 0.5f, 1.0f, 0.0f, 0.0f, 1.0f },    // Top - Red
    { 0.5f, -0.5f, 0.0f, 1.0f, 0.0f, 1.0f },   // Bottom right - Green
    { -0.5f, -0.5f, 0.0f, 0.0f, 1.0f, 1.0f },  // Bottom left - Blue
  };

  renderer.drawTriangles(vertices, 3);

  // Draw a second smaller triangle
  splot::Vertex vertices2[] = {
    { 0.0f, -0.2f, 1.0f, 1.0f, 0.0f, 1.0f },   // Yellow
    { 0.2f, -0.6f, 0.0f, 1.0f, 1.0f, 1.0f },   // Cyan
    { -0.2f, -0.6f, 1.0f, 0.0f, 1.0f, 1.0f },  // Magenta
  };

  renderer.drawTriangles(vertices2, 3);

  renderer.endFrame();
}

void cleanup() {
  renderer.shutdown();
}

void event(const sapp_event* ev) {
  if (ev->type == SAPP_EVENTTYPE_KEY_DOWN) {
    if (ev->key_code == SAPP_KEYCODE_ESCAPE) {
      sapp_request_quit();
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
  desc.window_title = "Splot - Triangle Example";
  desc.icon.sokol_default = true;
  desc.logger.func = slog_func;
  desc.high_dpi = true;
  return desc;
}
