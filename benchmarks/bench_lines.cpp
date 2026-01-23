/**
 * @file bench_lines.cpp
 * @brief Benchmark for measuring antialiased line rendering performance - Milestone M1.3
 *
 * Target: 100,000 line segments at 60fps (16.67ms frame time)
 *
 * Press keys to change segment count:
 * - 1: 1,000 segments
 * - 2: 10,000 segments
 * - 3: 50,000 segments
 * - 4: 100,000 segments
 * - Space: Toggle animation
 * - C: Cycle cap styles
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"
#include "sokol_time.h"

#include "splot/renderer.h"
#include "splot/line_renderer.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {

splot::Renderer renderer;
splot::LineRenderer lineRenderer;

struct LineData {
  float x0, y0, x1, y1;
  float r, g, b;
  float width;
};

std::vector<LineData> lineData;
uint32_t segmentCount = 100000;                     // Start at 100K to test target
splot::LineCap currentCap = splot::LineCap::NoCap;  // Plotting default: no caps
bool animate = true;
float animTime = 0.0f;

// Timing
uint64_t lastTime = 0;
double frameTimeMs = 0.0;
double avgFrameTimeMs = 0.0;
int frameCount = 0;
double totalFrameTime = 0.0;

const char* capName(splot::LineCap cap) {
  switch (cap) {
    case splot::LineCap::NoCap:
      return "NoCap";
    case splot::LineCap::Round:
      return "Round";
    case splot::LineCap::Square:
      return "Square";
    case splot::LineCap::Butt:
      return "Butt";
    default:
      return "Unknown";
  }
}

void generateLines(uint32_t count) {
  lineData.clear();
  lineData.reserve(count);

  // Generate lines in a grid pattern
  const int cols = static_cast<int>(std::sqrt(static_cast<float>(count)));
  const int rows = (static_cast<int>(count) + cols - 1) / cols;
  const float spacingX = 2.0f / static_cast<float>(cols + 1);
  const float spacingY = 2.0f / static_cast<float>(rows + 1);
  const float lineLen = spacingX * 0.4f;

  uint32_t generated = 0;
  for (int row = 0; row < rows && generated < count; ++row) {
    for (int col = 0; col < cols && generated < count; ++col) {
      float cx = -1.0f + spacingX * static_cast<float>(col + 1);
      float cy = 1.0f - spacingY * static_cast<float>(row + 1);

      // Random-ish angle based on position
      float angle = static_cast<float>(col * 17 + row * 31) * 0.1f;

      LineData ld;
      ld.x0 = cx - std::cos(angle) * lineLen * 0.5f;
      ld.y0 = cy - std::sin(angle) * lineLen * 0.5f;
      ld.x1 = cx + std::cos(angle) * lineLen * 0.5f;
      ld.y1 = cy + std::sin(angle) * lineLen * 0.5f;

      // Color based on position
      ld.r = static_cast<float>(col) / static_cast<float>(cols);
      ld.g = static_cast<float>(row) / static_cast<float>(rows);
      ld.b = 0.5f + 0.5f * std::sin(angle);

      // Width varies from 1 to 3 pixels
      ld.width = 1.0f + 2.0f * static_cast<float>((col + row) % 3) / 2.0f;

      lineData.push_back(ld);
      ++generated;
    }
  }

  printf("Generated %u line segments\n", count);
}

void init() {
  // Force unbuffered output for benchmark results
  setvbuf(stdout, nullptr, _IONBF, 0);

  stm_setup();
  renderer.init();
  lineRenderer.init();
  renderer.setClearColor(splot::Color::darkGray());
  generateLines(segmentCount);
  lastTime = stm_now();
  printf("Line Rendering Benchmark\n");
  printf("Controls: 1-4 = Segment count, Space = Animation, C = Cycle caps\n");
  printf("Target: 100K segments @ 60fps (<16.67ms)\n\n");
  fflush(stdout);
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
    const char* status = avgFrameTimeMs < 16.67 ? "PASS" : "FAIL";
    printf("Segments: %u | Cap: %s | Avg frame: %.2f ms | FPS: %.1f | %s\n", segmentCount,
           capName(currentCap), avgFrameTimeMs, fps, status);
  }

  // Animation
  if (animate) {
    animTime += static_cast<float>(frameTimeMs) * 0.001f;
  }

  renderer.beginFrame();

  int fbWidth = renderer.canvasWidth();
  int fbHeight = renderer.canvasHeight();

  lineRenderer.setLineCap(currentCap);
  lineRenderer.beginBatch();

  // Add all line segments with optional animation
  float offset = animate ? std::sin(animTime) * 0.01f : 0.0f;

  for (const auto& ld : lineData) {
    lineRenderer.addSegment(splot::Point2F(ld.x0 + offset, ld.y0),
                            splot::Point2F(ld.x1 + offset, ld.y1),
                            splot::Color::rgb(ld.r, ld.g, ld.b), ld.width);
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
      case SAPP_KEYCODE_1:
        segmentCount = 1000;
        generateLines(segmentCount);
        break;
      case SAPP_KEYCODE_2:
        segmentCount = 10000;
        generateLines(segmentCount);
        break;
      case SAPP_KEYCODE_3:
        segmentCount = 50000;
        generateLines(segmentCount);
        break;
      case SAPP_KEYCODE_4:
        segmentCount = 100000;
        generateLines(segmentCount);
        break;
      case SAPP_KEYCODE_SPACE:
        animate = !animate;
        printf("Animation: %s\n", animate ? "ON" : "OFF");
        break;
      case SAPP_KEYCODE_C:
        // Cycle through cap styles
        switch (currentCap) {
          case splot::LineCap::NoCap:
            currentCap = splot::LineCap::Round;
            break;
          case splot::LineCap::Round:
            currentCap = splot::LineCap::Square;
            break;
          case splot::LineCap::Square:
            currentCap = splot::LineCap::Butt;
            break;
          case splot::LineCap::Butt:
            currentCap = splot::LineCap::NoCap;
            break;
        }
        printf("Cap style: %s\n", capName(currentCap));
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
  desc.window_title = "Splot - Line Rendering Benchmark";
  desc.icon.sokol_default = true;
  desc.logger.func = slog_func;
  desc.high_dpi = true;
  desc.swap_interval = 0;  // Disable vsync for accurate timing
  return desc;
}
