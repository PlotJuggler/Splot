/**
 * @file bench_draw_calls.cpp
 * @brief Benchmark for measuring triangle rendering performance - Milestone M1.2
 *
 * Target: 10,000 triangles at 60fps (16.67ms frame time)
 *
 * Press keys to change triangle count:
 * - 1: 1,000 triangles
 * - 2: 10,000 triangles
 * - 3: 50,000 triangles
 * - 4: 100,000 triangles
 * - Space: Toggle animation
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"
#include "sokol_time.h"

#include "splot/renderer.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

splot::Renderer renderer;
std::vector<splot::Vertex> vertices;

uint32_t triangleCount = 10000;
bool animate = true;
float animTime = 0.0f;

// Timing
uint64_t lastTime = 0;
double frameTimeMs = 0.0;
double avgFrameTimeMs = 0.0;
int frameCount = 0;
double totalFrameTime = 0.0;

void generateTriangles(uint32_t count) {
  vertices.clear();
  vertices.reserve(count * 3);

  // Generate triangles in a grid pattern
  const float size = 0.02f;  // Triangle size
  const int cols = static_cast<int>(std::sqrt(static_cast<float>(count)));
  const int rows = (static_cast<int>(count) + cols - 1) / cols;
  const float spacing = 2.0f / static_cast<float>(cols + 1);

  uint32_t generated = 0;
  for (int row = 0; row < rows && generated < count; ++row) {
    for (int col = 0; col < cols && generated < count; ++col) {
      float cx = -1.0f + spacing * static_cast<float>(col + 1);
      float cy = 1.0f - spacing * static_cast<float>(row + 1);

      // Color based on position
      float r = static_cast<float>(col) / static_cast<float>(cols);
      float g = static_cast<float>(row) / static_cast<float>(rows);
      float b = 0.5f;

      vertices.push_back({ cx, cy + size, r, g, b, 1.0f });
      vertices.push_back({ cx + size, cy - size, r, g, b, 1.0f });
      vertices.push_back({ cx - size, cy - size, r, g, b, 1.0f });

      ++generated;
    }
  }

  printf("Generated %u triangles (%zu vertices)\n", count, vertices.size());
}

void init() {
  stm_setup();  // Initialize sokol_time
  renderer.init();
  renderer.setClearColor(splot::Color::darkGray());
  generateTriangles(triangleCount);
  lastTime = stm_now();
}

void frame() {
  // Timing
  uint64_t now = stm_now();
  frameTimeMs = stm_ms(stm_diff(now, lastTime));
  lastTime = now;

  // Running average
  totalFrameTime += frameTimeMs;
  frameCount++;
  if (frameCount >= 60) {
    avgFrameTimeMs = totalFrameTime / static_cast<double>(frameCount);
    totalFrameTime = 0.0;
    frameCount = 0;

    // Print stats
    double fps = 1000.0 / avgFrameTimeMs;
    printf("Triangles: %u | Avg frame: %.2f ms | FPS: %.1f\n", triangleCount, avgFrameTimeMs, fps);
  }

  // Animation
  if (animate) {
    animTime += static_cast<float>(frameTimeMs) * 0.001f;
  }

  renderer.beginFrame();

  // Apply simple animation offset to vertices
  if (animate && !vertices.empty()) {
    std::vector<splot::Vertex> animatedVerts = vertices;
    float offset = std::sin(animTime) * 0.01f;
    for (auto& v : animatedVerts) {
      v.x += offset;
    }
    renderer.drawTriangles(animatedVerts.data(), static_cast<uint32_t>(animatedVerts.size()));
  } else {
    renderer.drawTriangles(vertices.data(), static_cast<uint32_t>(vertices.size()));
  }

  renderer.endFrame();
}

void cleanup() {
  renderer.shutdown();
}

void event(const sapp_event* ev) {
  if (ev->type == SAPP_EVENTTYPE_KEY_DOWN) {
    switch (ev->key_code) {
      case SAPP_KEYCODE_ESCAPE:
        sapp_request_quit();
        break;
      case SAPP_KEYCODE_1:
        triangleCount = 1000;
        generateTriangles(triangleCount);
        break;
      case SAPP_KEYCODE_2:
        triangleCount = 10000;
        generateTriangles(triangleCount);
        break;
      case SAPP_KEYCODE_3:
        triangleCount = 50000;
        generateTriangles(triangleCount);
        break;
      case SAPP_KEYCODE_4:
        triangleCount = 100000;
        generateTriangles(triangleCount);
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
  desc.window_title = "Splot - Draw Calls Benchmark";
  desc.icon.sokol_default = true;
  desc.logger.func = slog_func;
  desc.high_dpi = true;
  desc.swap_interval = 0;  // Disable vsync for accurate timing
  return desc;
}
