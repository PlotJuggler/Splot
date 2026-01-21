/**
 * @file bench_curves.cpp
 * @brief Benchmark for curve rendering performance - Milestone M2.2
 *
 * Tests all 6 curve styles with 1M points.
 * Target: 1M points at 50fps (20ms frame time)
 *
 * Controls:
 * - 1-6: Select curve style
 * - Space: Toggle animation
 * - Escape: Quit
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"
#include "sokol_time.h"

#include "splot/curve_attributes.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_curve.h"
#include "splot/plot_series_data.h"
#include "splot/renderer.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

namespace {

constexpr float PI = 3.14159265358979F;
constexpr uint32_t DEFAULT_POINT_COUNT = 1'000'000;

splot::Renderer renderer;
splot::LineRenderer lineRenderer;
splot::MarkerRenderer markerRenderer;
splot::PlotArea plotArea;
std::unique_ptr<splot::PlotCurve> curve;

// Current settings
uint32_t pointCount = DEFAULT_POINT_COUNT;
splot::CurveStyleType currentStyle = splot::CurveStyleType::Lines;
bool animate = false;
float animTime = 0.0F;

// Timing
uint64_t lastTime = 0;
double frameTimeMs = 0.0;
double avgFrameTimeMs = 0.0;
int frameCount = 0;
double totalFrameTime = 0.0;

const char* styleNames[] = { "Lines", "Dots", "LinesAndDots", "Steps", "StepsInverted", "Sticks" };

const char* getStyleName(splot::CurveStyleType style) {
  return styleNames[static_cast<int>(style)];
}

void generateData(uint32_t count) {
  std::vector<double> xData(count);
  std::vector<double> yData(count);

  // Generate sinusoidal test data
  for (uint32_t i = 0; i < count; ++i) {
    double t = static_cast<double>(i) / static_cast<double>(count - 1) * 100.0;
    xData[i] = t;
    // Multi-frequency sine wave with noise
    yData[i] = std::sin(t * 2.0 * static_cast<double>(PI) / 10.0) +
               0.3 * std::sin(t * 2.0 * static_cast<double>(PI) / 2.0) +
               0.1 * (static_cast<double>(static_cast<int>(i * 12345) % 1000) / 1000.0 - 0.5);
  }

  auto data = std::make_unique<splot::VectorSeriesData>(std::move(xData), std::move(yData));
  curve = std::make_unique<splot::PlotCurve>(std::move(data));
  curve->setStyle(currentStyle);
  curve->setColor(0.2F, 0.6F, 1.0F);
  curve->setLineWidth(1.5F);
  curve->setMarkerSize(4.0F);
  curve->setMarkerShape(splot::MarkerShape::Circle);

  // Auto-scale plot area
  double xMin = 0.0;
  double xMax = 0.0;
  double yMin = 0.0;
  double yMax = 0.0;
  curve->data().bounds(xMin, xMax, yMin, yMax);
  plotArea.autoScale(xMin, xMax, yMin, yMax, 0.05);

  printf("Generated %u data points\n", count);
}

void init() {
  setvbuf(stdout, nullptr, _IONBF, 0);

  stm_setup();
  renderer.init();
  lineRenderer.init();
  markerRenderer.init();
  renderer.setClearColor(splot::Color::darkGray());

  // Set up plot area
  plotArea.setCanvasSize(1280, 720);
  plotArea.setMargins(60, 40, 40, 60);

  generateData(pointCount);
  lastTime = stm_now();

  printf("\n=== Curve Rendering Benchmark (M2.2) ===\n");
  printf("Controls:\n");
  printf("  1-6: Select style (1=Lines, 2=Dots, 3=LinesAndDots, 4=Steps, 5=StepsInverted, "
         "6=Sticks)\n");
  printf("  Space: Toggle animation\n");
  printf("  Escape: Quit\n\n");
  printf("Target: 1M points @ 50fps (<20ms frame time)\n\n");
  fflush(stdout);
}

void frame() {
  // Timing
  uint64_t now = stm_now();
  frameTimeMs = stm_ms(stm_diff(now, lastTime));
  lastTime = now;

  // Running average (every 60 frames)
  totalFrameTime += frameTimeMs;
  frameCount++;
  if (frameCount >= 60) {
    avgFrameTimeMs = totalFrameTime / static_cast<double>(frameCount);
    totalFrameTime = 0.0;
    frameCount = 0;

    double fps = 1000.0 / avgFrameTimeMs;
    const char* status = avgFrameTimeMs < 20.0 ? "PASS" : "FAIL";
    printf("Style: %-14s | Points: %7u | Frame: %6.2f ms | FPS: %5.1f | %s\n",
           getStyleName(currentStyle), pointCount, avgFrameTimeMs, fps, status);
    fflush(stdout);
  }

  // Animation (shifts the data slightly)
  if (animate) {
    animTime += static_cast<float>(frameTimeMs) * 0.001F;
  }

  renderer.beginFrame();

  int fbWidth = renderer.framebufferWidth();
  int fbHeight = renderer.framebufferHeight();

  // Update plot area if resized
  static int lastWidth = 0;
  static int lastHeight = 0;
  if (fbWidth != lastWidth || fbHeight != lastHeight) {
    plotArea.setCanvasSize(fbWidth, fbHeight);
    lastWidth = fbWidth;
    lastHeight = fbHeight;
  }

  // Render the curve
  lineRenderer.beginBatch();
  markerRenderer.beginBatch();

  curve->render(plotArea, lineRenderer, markerRenderer);

  lineRenderer.draw(fbWidth, fbHeight);
  markerRenderer.draw(fbWidth, fbHeight);

  renderer.endFrame();
}

void cleanup() {
  curve.reset();
  markerRenderer.shutdown();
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
        currentStyle = splot::CurveStyleType::Lines;
        curve->setStyle(currentStyle);
        printf("Style: Lines\n");
        break;
      case SAPP_KEYCODE_2:
        currentStyle = splot::CurveStyleType::Dots;
        curve->setStyle(currentStyle);
        printf("Style: Dots\n");
        break;
      case SAPP_KEYCODE_3:
        currentStyle = splot::CurveStyleType::LinesAndDots;
        curve->setStyle(currentStyle);
        printf("Style: LinesAndDots\n");
        break;
      case SAPP_KEYCODE_4:
        currentStyle = splot::CurveStyleType::Steps;
        curve->setStyle(currentStyle);
        printf("Style: Steps\n");
        break;
      case SAPP_KEYCODE_5:
        currentStyle = splot::CurveStyleType::StepsInverted;
        curve->setStyle(currentStyle);
        printf("Style: StepsInverted\n");
        break;
      case SAPP_KEYCODE_6:
        currentStyle = splot::CurveStyleType::Sticks;
        curve->setStyle(currentStyle);
        printf("Style: Sticks\n");
        break;
      case SAPP_KEYCODE_SPACE:
        animate = !animate;
        printf("Animation: %s\n", animate ? "ON" : "OFF");
        break;
      default:
        break;
    }
    fflush(stdout);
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
  desc.window_title = "Splot - Curve Rendering Benchmark (M2.2)";
  desc.icon.sokol_default = true;
  desc.logger.func = slog_func;
  desc.high_dpi = true;
  desc.swap_interval = 0;  // Disable vsync for accurate timing
  return desc;
}
