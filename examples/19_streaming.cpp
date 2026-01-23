/**
 * @file 19_streaming.cpp
 * @brief High-performance streaming data example - Milestone M5.3
 *
 * Demonstrates:
 * - Efficient append-only streaming (no FIFO rebuild)
 * - Performance metrics at different data rates
 * - DirtyRange utility for tracking modified data
 * - Target: 100K points/second streaming rate
 *
 * Controls:
 * - Up/Down: Increase/decrease streaming rate
 * - D: Toggle decimation
 * - Space: Pause/resume streaming
 * - R: Reset and restart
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
#include "splot/dirty_range.h"
#include "splot/plot_area.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

// Constants
constexpr float PI = 3.14159265358979F;
constexpr float LINE_WIDTH = 2.0F;

splot::Renderer renderer;
splot::LineRenderer line_renderer;
splot::PlotArea plot_area;

// Streaming series
splot::DecimatedSeries series;
splot::DirtyRange dirty_range;

// Streaming parameters
size_t points_per_second = 100000;  // Target: 100K pts/sec
bool streaming = true;
bool use_decimation = true;
float time_cursor = 0.0F;

// Performance tracking
uint64_t last_time = 0;
double last_frame_time = 0.0;
double accumulated_time = 0.0;
size_t points_this_second = 0;
size_t total_points = 0;
double last_fps = 0.0;
double last_actual_rate = 0.0;
int frame_count = 0;

// Convert pixel to NDC
float pixelToNdcX(float px, int width) {
  return (px / static_cast<float>(width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py, int height) {
  return 1.0F - (py / static_cast<float>(height)) * 2.0F;
}

void renderCurve(int fb_width, int fb_height) {
  if (series.size() < 2) {
    return;
  }

  float x_min = series.xMin();
  float x_max = series.xMax();

  // Keep a sliding window of the last 10 seconds of data
  if (x_max - x_min > 10.0F) {
    x_min = x_max - 10.0F;
  }

  plot_area.setCanvasSize(fb_width, fb_height);
  plot_area.setXRange(splot::RangeD(static_cast<double>(x_min), static_cast<double>(x_max)));
  plot_area.setYRange(splot::RangeD(-1.5, 1.5));

  // Get vertical lines for rendering
  int plot_width = plot_area.width();
  if (plot_width <= 0) {
    return;
  }

  auto lines =
      series.getVerticalLines(static_cast<size_t>(plot_width), splot::RangeF(x_min, x_max));

  if (lines.empty()) {
    return;
  }

  // Convert to NDC and render
  splot::Color color = splot::Color::rgb8(51, 179, 255);

  for (size_t i = 0; i < lines.size(); ++i) {
    auto px = static_cast<float>(plot_area.dataToPixelX(static_cast<double>(lines[i].x)));
    auto py_min = static_cast<float>(plot_area.dataToPixelY(static_cast<double>(lines[i].y_min)));
    auto py_max = static_cast<float>(plot_area.dataToPixelY(static_cast<double>(lines[i].y_max)));

    // Draw vertical segment
    line_renderer.addSegment(pixelToNdcX(px, fb_width), pixelToNdcY(py_min, fb_height),
                             pixelToNdcX(px, fb_width), pixelToNdcY(py_max, fb_height), color,
                             LINE_WIDTH);

    // Connect to next vertical line
    if (i + 1 < lines.size()) {
      auto next_px =
          static_cast<float>(plot_area.dataToPixelX(static_cast<double>(lines[i + 1].x)));
      auto next_py_max =
          static_cast<float>(plot_area.dataToPixelY(static_cast<double>(lines[i + 1].y_max)));
      line_renderer.addSegment(pixelToNdcX(px, fb_width), pixelToNdcY(py_max, fb_height),
                               pixelToNdcX(next_px, fb_width), pixelToNdcY(next_py_max, fb_height),
                               color, LINE_WIDTH);
    }
  }
}

void generateStreamingData(double dt) {
  if (!streaming) {
    return;
  }

  // Calculate how many points to generate this frame
  double target_points = static_cast<double>(points_per_second) * dt;
  auto points_to_add = static_cast<size_t>(target_points);

  // Fractional accumulation for consistent rate
  static double fractional = 0.0;
  fractional += target_points - static_cast<double>(points_to_add);
  if (fractional >= 1.0) {
    points_to_add += 1;
    fractional -= 1.0;
  }

  if (points_to_add == 0) {
    return;
  }

  // Generate batch of points
  std::vector<float> x(points_to_add);
  std::vector<float> y(points_to_add);

  float time_step = 0.0001F;  // 10kHz sample rate equivalent
  for (size_t i = 0; i < points_to_add; ++i) {
    float t = time_cursor + static_cast<float>(i) * time_step;
    x[i] = t;

    // Complex signal with multiple components
    float signal = std::sin(t * 2.0F * PI * 2.0F);       // 2 Hz fundamental
    signal += 0.3F * std::sin(t * 2.0F * PI * 7.0F);     // 7 Hz harmonic
    signal += 0.1F * std::sin(t * 2.0F * PI * 23.0F);    // 23 Hz component
    signal += 0.05F * std::cos(t * 2.0F * PI * 100.0F);  // 100 Hz high-freq
    signal *= (0.8F + 0.2F * std::sin(t * 0.5F));        // Amplitude modulation
    y[i] = signal;
  }

  time_cursor += static_cast<float>(points_to_add) * time_step;

  // Track dirty range before appending
  size_t old_size = series.size();

  // Efficient batch append (O(k + log n) for MinMaxTree)
  series.appendBatch(x.data(), y.data(), points_to_add);

  // Mark the appended range as dirty
  dirty_range.markDirty(old_size, points_to_add);

  // Track actual throughput
  points_this_second += points_to_add;
  total_points += points_to_add;
}

void init() {
  stm_setup();
  renderer.init();
  line_renderer.init();
  renderer.setClearColor(splot::Color::fromHex("#1a1a26"));

  plot_area.setMargins(60, 20, 20, 40);

  // Initialize series with decimation enabled
  series.setDecimationEnabled(use_decimation);

  last_time = stm_now();

  printf("\n");
  printf("==============================================\n");
  printf("  Splot Streaming Performance Demo (M5.3)\n");
  printf("==============================================\n");
  printf("\n");
  printf("Target streaming rate: %zuK points/second\n", points_per_second / 1000);
  printf("Decimation: %s\n", use_decimation ? "ON (MinMaxTree)" : "OFF (raw)");
  printf("\n");
  printf("Controls:\n");
  printf("  Up/Down   : Adjust streaming rate (+/- 50K pts/sec)\n");
  printf("  D         : Toggle decimation\n");
  printf("  Space     : Pause/resume streaming\n");
  printf("  R         : Reset series\n");
  printf("  Escape    : Quit\n");
  printf("\n");
  printf("Performance Targets (M5.3):\n");
  printf("  - Streaming rate: 100K+ pts/sec\n");
  printf("  - Frame time: <20ms (50+ FPS)\n");
  printf("  - Points per curve: 1M+\n");
  printf("\n");
}

void frame() {
  uint64_t now = stm_now();
  double dt = stm_sec(stm_diff(now, last_time));
  last_time = now;

  // Generate streaming data
  generateStreamingData(dt);

  // Track frame timing
  accumulated_time += dt;
  frame_count++;

  // Update statistics every second
  if (accumulated_time >= 1.0) {
    last_fps = static_cast<double>(frame_count) / accumulated_time;
    last_actual_rate = static_cast<double>(points_this_second) / accumulated_time;
    last_frame_time = accumulated_time / static_cast<double>(frame_count) * 1000.0;

    accumulated_time = 0.0;
    frame_count = 0;
    points_this_second = 0;
  }

  // Render
  renderer.beginFrame();

  int fb_width = renderer.canvasWidth();
  int fb_height = renderer.canvasHeight();

  line_renderer.beginBatch();
  renderCurve(fb_width, fb_height);
  line_renderer.draw(fb_width, fb_height);

  renderer.endFrame();

  // Clear dirty range after rendering
  dirty_range.clear();

  // Print statistics
  static int print_counter = 0;
  if (++print_counter >= 10) {  // Every 10 frames
    print_counter = 0;

    const char* status = streaming ? "STREAMING" : "PAUSED";
    const char* decim = use_decimation ? "ON" : "OFF";
    size_t dirty_count = dirty_range.count();

    printf("\r[%s] Target: %zuK/s | Actual: %.1fK/s | Total: %.1fM pts | "
           "FPS: %.1f (%.1fms) | Decim: %s | Dirty: %zu      ",
           status, points_per_second / 1000, last_actual_rate / 1000.0,
           static_cast<double>(total_points) / 1000000.0, last_fps, last_frame_time, decim,
           dirty_count);
    fflush(stdout);
  }
}

void cleanup() {
  line_renderer.shutdown();
  renderer.shutdown();
  printf("\n\n");
  printf("Final statistics:\n");
  printf("  Total points streamed: %.2fM\n", static_cast<double>(total_points) / 1000000.0);
  printf("  Average streaming rate: %.1fK pts/sec\n", last_actual_rate / 1000.0);
  printf("  Final FPS: %.1f\n", last_fps);
}

void event(const sapp_event* ev) {
  if (ev->type == SAPP_EVENTTYPE_KEY_DOWN) {
    switch (ev->key_code) {
      case SAPP_KEYCODE_ESCAPE:
        sapp_request_quit();
        break;
      case SAPP_KEYCODE_UP:
        points_per_second = std::min(points_per_second + 50000, size_t{ 1000000 });
        printf("\nTarget rate: %zuK pts/sec\n", points_per_second / 1000);
        break;
      case SAPP_KEYCODE_DOWN:
        if (points_per_second > 60000) {
          points_per_second -= 50000;
        } else {
          points_per_second = 10000;
        }
        printf("\nTarget rate: %zuK pts/sec\n", points_per_second / 1000);
        break;
      case SAPP_KEYCODE_D:
        use_decimation = !use_decimation;
        series.setDecimationEnabled(use_decimation);
        printf("\nDecimation: %s\n", use_decimation ? "ON" : "OFF");
        break;
      case SAPP_KEYCODE_SPACE:
        streaming = !streaming;
        printf("\nStreaming: %s\n", streaming ? "ON" : "OFF");
        break;
      case SAPP_KEYCODE_R:
        series.clear();
        time_cursor = 0.0F;
        total_points = 0;
        points_this_second = 0;
        series.setDecimationEnabled(use_decimation);
        printf("\nSeries reset\n");
        break;
      default:
        break;
    }
  }
}

}  // anonymous namespace

sapp_desc sokol_main(int argc, char* argv[]) {
  // Parse command line for custom rate
  if (argc > 1) {
    long rate = std::strtol(argv[1], nullptr, 10);
    if (rate > 0) {
      points_per_second = static_cast<size_t>(rate);
    }
  }

  sapp_desc desc{};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot - Streaming Performance (M5.3)";
  desc.icon.sokol_default = true;
  desc.logger.func = slog_func;
  desc.high_dpi = true;
  return desc;
}
