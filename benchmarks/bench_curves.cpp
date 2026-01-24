/**
 * @file bench_curves.cpp
 * @brief Benchmark for curve rendering performance - Milestone M2.2
 *
 * Tests all 6 curve styles with configurable point counts.
 * Target: 1M points at 50fps (20ms frame time)
 *
 * Command-line usage:
 *   ./bench_curves                              # Interactive mode, Lines style
 *   ./bench_curves --style Dots                 # Interactive mode, Dots style
 *   ./bench_curves --style Dots -o dots.png    # Screenshot and exit
 *   ./bench_curves --style Dots -o dots.png --points 100000
 *   ./bench_curves --style 2 -o out.png        # Style by number (1-6)
 *
 * Interactive controls:
 * - 1-6: Select curve style
 * - Space: Toggle animation
 * - Escape: Quit
 */

// Include CLI11 BEFORE Sokol to avoid macro conflicts
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#include <CLI11.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#define SOKOL_IMPL
#define SOKOL_NO_ENTRY  // We define our own main() to use CLI11
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"
#include "sokol_time.h"

#include "splot/color.h"
#include "splot/curve_attributes.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_curve.h"
#include "splot/plot_exporter.h"
#include "splot/plot_series_data.h"
#include "splot/renderer.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace {

constexpr float PI = 3.14159265358979F;
constexpr uint32_t DEFAULT_POINT_COUNT = 1'000'000;

struct AppState {
  splot::Renderer renderer;
  splot::LineRenderer lineRenderer;
  splot::MarkerRenderer markerRenderer;
  splot::PlotArea plotArea;
  splot::PlotExporter exporter;
  std::unique_ptr<splot::PlotCurve<>> curve;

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

  // CLI options
  std::string screenshotFile;
  std::string styleArg = "Lines";
  int screenshotFrameDelay = 5;  // Wait N frames before screenshot
  bool screenshotMode = false;
};

AppState state;

const char* styleNames[] = { "Lines", "Dots", "LinesAndDots", "Steps", "StepsInverted", "Sticks" };

const char* getStyleName(splot::CurveStyleType style) {
  return styleNames[static_cast<int>(style)];
}

splot::CurveStyleType parseStyle(const std::string& style_str) {
  // Try parsing as number (1-6)
  if (style_str.length() == 1 && style_str[0] >= '1' && style_str[0] <= '6') {
    return static_cast<splot::CurveStyleType>(style_str[0] - '1');
  }

  // Try parsing as name (case-insensitive)
  std::string lower = style_str;
  std::transform(lower.begin(), lower.end(), lower.begin(),
                 [](unsigned char c) { return std::tolower(c); });

  if (lower == "lines" || lower == "line") {
    return splot::CurveStyleType::Lines;
  }
  if (lower == "dots" || lower == "dot") {
    return splot::CurveStyleType::Dots;
  }
  if (lower == "linesanddots") {
    return splot::CurveStyleType::LinesAndDots;
  }
  if (lower == "steps" || lower == "step") {
    return splot::CurveStyleType::Steps;
  }
  if (lower == "stepsinverted") {
    return splot::CurveStyleType::StepsInverted;
  }
  if (lower == "sticks" || lower == "stick") {
    return splot::CurveStyleType::Sticks;
  }

  // Default to Lines
  return splot::CurveStyleType::Lines;
}

void generateData(uint32_t count) {
  std::vector<double> xData(count);
  std::vector<double> yData(count);

  // Generate simple sinusoidal test data (no noise for easy visual comparison)
  for (uint32_t i = 0; i < count; ++i) {
    double t = static_cast<double>(i) / static_cast<double>(count - 1) * 100.0;
    xData[i] = t;
    // Simple sine wave - 10 complete cycles across the plot
    yData[i] = std::sin(t * 2.0 * static_cast<double>(PI) / 10.0);
  }

  auto data = std::make_unique<splot::VectorSeriesData>();
  std::deque<double> xd(xData.begin(), xData.end());
  std::deque<double> yd(yData.begin(), yData.end());
  data->setData(std::move(xd), std::move(yd));
  state.curve = std::make_unique<splot::PlotCurve<>>(std::move(data));
  state.curve->setStyle(state.currentStyle);
  state.curve->setColor(0.2F, 0.6F, 1.0F);
  state.curve->setLineWidth(1.5F);
  state.curve->setMarkerSize(4.0F);
  state.curve->setMarkerShape(splot::MarkerShape::Circle);

  // Auto-scale plot area
  splot::RectF data_bounds = state.curve->data().bounds();
  state.plotArea.autoScale(data_bounds, 0.05);

  std::printf("Generated %u data points\n", count);
}

void renderPlot(int canvas_width, int canvas_height) {
  state.plotArea.setCanvasSize(canvas_width, canvas_height);

  state.lineRenderer.beginBatch();
  state.markerRenderer.beginBatch();

  state.curve->render(state.plotArea, state.lineRenderer, state.markerRenderer);

  state.lineRenderer.draw(canvas_width, canvas_height);
  state.markerRenderer.draw(canvas_width, canvas_height);
}

void doScreenshot() {
  std::printf("Taking screenshot: %s\n", state.screenshotFile.c_str());
  bool success = state.exporter.exportPNG(state.screenshotFile, 1280, 720, renderPlot);
  if (success) {
    std::printf("Screenshot saved: %s\n", state.screenshotFile.c_str());
  } else {
    std::printf("Failed to save screenshot: %s\n", state.screenshotFile.c_str());
  }
  std::exit(success ? 0 : 1);
}

void init() {
  setvbuf(stdout, nullptr, _IONBF, 0);

  stm_setup();
  state.renderer.init();
  state.lineRenderer.init();
  state.markerRenderer.init();
  state.renderer.setClearColor(splot::Color::darkGray());
  state.exporter.setBackgroundColor(splot::Color::darkGray());

  // Set up plot area
  state.plotArea.setCanvasSize(1280, 720);
  state.plotArea.setMargins(splot::Margins{ 60, 40, 40, 60 });

  // Parse style from CLI arg
  state.currentStyle = parseStyle(state.styleArg);

  generateData(state.pointCount);
  state.lastTime = stm_now();

  if (!state.screenshotMode) {
    std::printf("\n=== Curve Rendering Benchmark (M2.2) ===\n");
    std::printf("Style: %s | Points: %u\n", getStyleName(state.currentStyle), state.pointCount);
    std::printf("Controls:\n");
    std::printf("  1-6: Select style (1=Lines, 2=Dots, 3=LinesAndDots, 4=Steps, 5=StepsInverted, "
                "6=Sticks)\n");
    std::printf("  Space: Toggle animation\n");
    std::printf("  Escape: Quit\n\n");
    std::printf("Target: 1M points @ 50fps (<20ms frame time)\n\n");
  } else {
    std::printf("Screenshot mode: style=%s, points=%u, output=%s\n",
                getStyleName(state.currentStyle), state.pointCount, state.screenshotFile.c_str());
  }
  std::fflush(stdout);
}

void frame() {
  // Timing
  uint64_t now = stm_now();
  state.frameTimeMs = stm_ms(stm_diff(now, state.lastTime));
  state.lastTime = now;

  // Running average (every 60 frames)
  state.totalFrameTime += state.frameTimeMs;
  state.frameCount++;

  if (!state.screenshotMode && state.frameCount >= 60) {
    state.avgFrameTimeMs = state.totalFrameTime / static_cast<double>(state.frameCount);
    state.totalFrameTime = 0.0;
    state.frameCount = 0;

    double fps = 1000.0 / state.avgFrameTimeMs;
    const char* status = state.avgFrameTimeMs < 20.0 ? "PASS" : "FAIL";
    std::printf("Style: %-14s | Points: %7u | Frame: %6.2f ms | FPS: %5.1f | %s\n",
                getStyleName(state.currentStyle), state.pointCount, state.avgFrameTimeMs, fps,
                status);
    std::fflush(stdout);
  }

  // Animation (shifts the data slightly)
  if (state.animate) {
    state.animTime += static_cast<float>(state.frameTimeMs) * 0.001F;
  }

  state.renderer.beginFrame();

  int fbWidth = state.renderer.canvasWidth();
  int fbHeight = state.renderer.canvasHeight();

  renderPlot(fbWidth, fbHeight);

  state.renderer.endFrame();

  // Screenshot mode: take screenshot after a few frames (to let GPU stabilize)
  if (state.screenshotMode && state.frameCount >= state.screenshotFrameDelay) {
    doScreenshot();
  }
}

void cleanup() {
  state.curve.reset();
  state.markerRenderer.shutdown();
  state.lineRenderer.shutdown();
  state.renderer.shutdown();
}

void event(const sapp_event* ev) {
  if (ev->type == SAPP_EVENTTYPE_KEY_DOWN) {
    switch (ev->key_code) {
      case SAPP_KEYCODE_ESCAPE:
        sapp_request_quit();
        break;
      case SAPP_KEYCODE_1:
        state.currentStyle = splot::CurveStyleType::Lines;
        state.curve->setStyle(state.currentStyle);
        std::printf("Style: Lines\n");
        break;
      case SAPP_KEYCODE_2:
        state.currentStyle = splot::CurveStyleType::Dots;
        state.curve->setStyle(state.currentStyle);
        std::printf("Style: Dots\n");
        break;
      case SAPP_KEYCODE_3:
        state.currentStyle = splot::CurveStyleType::LinesAndDots;
        state.curve->setStyle(state.currentStyle);
        std::printf("Style: LinesAndDots\n");
        break;
      case SAPP_KEYCODE_4:
        state.currentStyle = splot::CurveStyleType::Steps;
        state.curve->setStyle(state.currentStyle);
        std::printf("Style: Steps\n");
        break;
      case SAPP_KEYCODE_5:
        state.currentStyle = splot::CurveStyleType::StepsInverted;
        state.curve->setStyle(state.currentStyle);
        std::printf("Style: StepsInverted\n");
        break;
      case SAPP_KEYCODE_6:
        state.currentStyle = splot::CurveStyleType::Sticks;
        state.curve->setStyle(state.currentStyle);
        std::printf("Style: Sticks\n");
        break;
      case SAPP_KEYCODE_SPACE:
        state.animate = !state.animate;
        std::printf("Animation: %s\n", state.animate ? "ON" : "OFF");
        break;
      default:
        break;
    }
    std::fflush(stdout);
  }
}

}  // anonymous namespace

int main(int argc, char* argv[]) {
  CLI::App app{ "Curve Rendering Benchmark - Tests curve styles with large datasets" };

  app.add_option("-s,--style", state.styleArg,
                 "Curve style: Lines, Dots, LinesAndDots, Steps, StepsInverted, Sticks (or 1-6)")
      ->default_val("Lines");
  app.add_option("-o,--output", state.screenshotFile, "Take screenshot and exit (PNG file path)");
  app.add_option("-p,--points", state.pointCount, "Number of data points")
      ->default_val(DEFAULT_POINT_COUNT);
  app.add_option("--frames", state.screenshotFrameDelay, "Frames to wait before screenshot")
      ->default_val(5);

  try {
    app.parse(argc, argv);
  } catch (const CLI::ParseError& e) {
    return app.exit(e);
  }

  // Enable screenshot mode if output file specified
  if (!state.screenshotFile.empty()) {
    state.screenshotMode = true;
  }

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

  sapp_run(&desc);
  return 0;
}
