/**
 * @file 04_decimation.cpp
 * @brief M4 decimation example - on-the-fly decimation
 *
 * Demonstrates:
 * - On-the-fly M4 decimation using computeM4Lines()
 * - FIFO streaming pattern (push back new, pop front old) - typical PlotJuggler usage
 * - Zero-copy decimation: raw float arrays decimated each frame
 *
 * Controls:
 * - Up/Down: Increase/decrease window size (100K steps)
 * - Left/Right: Increase/decrease batch size
 * - D: Toggle decimation on/off
 * - S: Toggle streaming (FIFO mode)
 * - R: Reset all series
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

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <deque>

namespace {

// Constants
constexpr float PI = 3.14159265358979F;
constexpr float LINE_WIDTH = 0.1F;

splot::Renderer renderer;
splot::LineRenderer line_renderer;

// =============================================================================
// FIFO Series - Sliding window with ring buffer behavior
// =============================================================================

struct FifoSeries {
  std::deque<float> x_data;
  std::deque<float> y_data;
  bool decimation_enabled = true;
  size_t max_points = 100000;  // Window size
  float time_cursor = 0.0F;    // Current time for generating new points

  void setMaxPoints(size_t max_pts) {
    max_points = max_pts;
    trim();
  }

  void clear() {
    x_data.clear();
    y_data.clear();
    time_cursor = 0.0F;
  }

  void setDecimationEnabled(bool enabled) {
    decimation_enabled = enabled;
  }

  // Append new points and trim old ones (FIFO)
  void appendBatch(const float* x, const float* y, size_t count) {
    // Add new points to back
    for (size_t i = 0; i < count; ++i) {
      x_data.push_back(x[i]);
      y_data.push_back(y[i]);
    }

    // Trim old points from front if over capacity
    trim();
  }

  void trim() {
    while (x_data.size() > max_points) {
      x_data.pop_front();
      y_data.pop_front();
    }
  }

  size_t size() const {
    return x_data.size();
  }

  float xMin() const {
    return x_data.empty() ? 0.0F : x_data.front();
  }
  float xMax() const {
    return x_data.empty() ? 0.0F : x_data.back();
  }
};

// Four FIFO series with different signal characteristics
FifoSeries series_smooth;      // Smooth sine wave
FifoSeries series_noisy;       // Very noisy signal
FifoSeries series_multi_freq;  // Multi-frequency
FifoSeries series_square;      // Square wave with noise

// Global parameters
size_t window_size = 100000;  // Points per series (adjustable)
size_t batch_size = 1000;     // Points per frame per series
bool use_decimation = true;
bool streaming = true;  // Start streaming for profiling
uint64_t last_time = 0;

// Performance tracking
double last_frame_time = 0.0;
int frame_count = 0;
size_t total_points_per_frame = 0;

// =============================================================================
// Signal Generators (simulate different sensor types)
// =============================================================================

void generateSmoothBatch(FifoSeries& s, size_t count) {
  std::vector<float> x(count);
  std::vector<float> y(count);
  float time_step = 0.0001F;

  for (size_t i = 0; i < count; ++i) {
    float t = s.time_cursor + static_cast<float>(i) * time_step;
    x[i] = t;
    // Smooth sine wave
    y[i] = 0.12F * std::sin(t * 2.0F * PI * 5.0F);
  }

  s.time_cursor += static_cast<float>(count) * time_step;
  s.appendBatch(x.data(), y.data(), count);
}

void generateNoisyBatch(FifoSeries& s, size_t count) {
  std::vector<float> x(count);
  std::vector<float> y(count);
  float time_step = 0.0001F;

  for (size_t i = 0; i < count; ++i) {
    float t = s.time_cursor + static_cast<float>(i) * time_step;
    x[i] = t;
    // Heavy noise with slight underlying structure
    float base = 0.03F * std::sin(t * 2.0F * PI * 2.0F);
    float noise = (static_cast<float>(rand()) / static_cast<float>(RAND_MAX) - 0.5F) * 0.3F;
    y[i] = base + noise;
  }

  s.time_cursor += static_cast<float>(count) * time_step;
  s.appendBatch(x.data(), y.data(), count);
}

void generateMultiFreqBatch(FifoSeries& s, size_t count) {
  std::vector<float> x(count);
  std::vector<float> y(count);
  float time_step = 0.0001F;

  for (size_t i = 0; i < count; ++i) {
    float t = s.time_cursor + static_cast<float>(i) * time_step;
    x[i] = t;
    // Multiple frequency components
    float val = 0.08F * std::sin(t * 2.0F * PI * 5.0F);
    val += 0.04F * std::sin(t * 2.0F * PI * 17.0F);
    val += 0.02F * std::sin(t * 2.0F * PI * 47.0F);
    val += 0.01F * std::sin(t * 2.0F * PI * 131.0F);
    y[i] = val;
  }

  s.time_cursor += static_cast<float>(count) * time_step;
  s.appendBatch(x.data(), y.data(), count);
}

void generateSquareBatch(FifoSeries& s, size_t count) {
  std::vector<float> x(count);
  std::vector<float> y(count);
  float time_step = 0.0001F;

  for (size_t i = 0; i < count; ++i) {
    float t = s.time_cursor + static_cast<float>(i) * time_step;
    x[i] = t;
    // Square wave with noise (simulates digital signal)
    float square = (std::fmod(t * 3.0F, 1.0F) < 0.5F) ? 0.1F : -0.1F;
    float noise = (static_cast<float>(rand()) / static_cast<float>(RAND_MAX) - 0.5F) * 0.02F;
    y[i] = square + noise;
  }

  s.time_cursor += static_cast<float>(count) * time_step;
  s.appendBatch(x.data(), y.data(), count);
}

// =============================================================================
// Rendering
// =============================================================================

void renderFifoSeries(const FifoSeries& fifo, int fb_width, const splot::Color& color,
                      float y_offset) {
  if (fifo.size() == 0) {
    return;
  }

  float x_min = fifo.xMin();
  float x_max = fifo.xMax();
  if (x_max <= x_min) {
    return;
  }

  // Copy deque data to contiguous vectors for M4 computation
  std::vector<float> x_vec(fifo.x_data.begin(), fifo.x_data.end());
  std::vector<float> y_vec(fifo.y_data.begin(), fifo.y_data.end());

  size_t pixel_count = static_cast<size_t>(fb_width);
  splot::RangeF range(x_min, x_max);

  if (fifo.decimation_enabled) {
    auto lines =
        splot::computeM4Lines(x_vec.data(), y_vec.data(), x_vec.size(), pixel_count, range);

    if (!lines.empty()) {
      // Render M4 lines: within each column draw first->min->max->last,
      // between columns connect last of prev to first of next
      for (size_t i = 0; i < lines.size(); ++i) {
        const auto& col = lines[i];

        // Normalize X to screen coordinates
        float norm_x_first = (col.x_first - x_min) / (x_max - x_min);
        float norm_x_last = (col.x_last - x_min) / (x_max - x_min);
        float sx_first = -0.95F + norm_x_first * 1.9F;
        float sx_last = -0.95F + norm_x_last * 1.9F;

        // Draw within-column path: first -> min -> max -> last
        float col_pts[8] = { sx_first, col.first + y_offset, sx_first, col.min + y_offset,
                             sx_last,  col.max + y_offset,   sx_last,  col.last + y_offset };
        line_renderer.addLineStrip(col_pts, 4, color, LINE_WIDTH);

        // Connect to next column: last of this -> first of next
        if (i + 1 < lines.size()) {
          const auto& next_col = lines[i + 1];
          float norm_next_x = (next_col.x_first - x_min) / (x_max - x_min);
          float sx_next = -0.95F + norm_next_x * 1.9F;

          float conn[4] = { sx_last, col.last + y_offset, sx_next, next_col.first + y_offset };
          line_renderer.addLineStrip(conn, 2, color, LINE_WIDTH);
        }
      }
      return;
    }
  }

  // Fallback: render raw points as consecutive segments
  for (size_t i = 0; i + 1 < x_vec.size(); ++i) {
    float norm_x0 = (x_vec[i] - x_min) / (x_max - x_min);
    float norm_x1 = (x_vec[i + 1] - x_min) / (x_max - x_min);
    float sx0 = -0.95F + norm_x0 * 1.9F;
    float sx1 = -0.95F + norm_x1 * 1.9F;

    float seg[4] = { sx0, y_vec[i] + y_offset, sx1, y_vec[i + 1] + y_offset };
    line_renderer.addLineStrip(seg, 2, color, LINE_WIDTH);
  }
}

// =============================================================================
// Initialization and Main Loop
// =============================================================================

void resetAllSeries() {
  series_smooth.clear();
  series_noisy.clear();
  series_multi_freq.clear();
  series_square.clear();

  series_smooth.setMaxPoints(window_size);
  series_noisy.setMaxPoints(window_size);
  series_multi_freq.setMaxPoints(window_size);
  series_square.setMaxPoints(window_size);

  series_smooth.setDecimationEnabled(use_decimation);
  series_noisy.setDecimationEnabled(use_decimation);
  series_multi_freq.setDecimationEnabled(use_decimation);
  series_square.setDecimationEnabled(use_decimation);
}

void prefillSeries() {
  // Pre-fill all series to window_size so FIFO is at steady state
  printf("Pre-filling series to %zuK points each...\n", window_size / 1000);

  // Fill in batches of 10K for efficiency
  size_t fill_batch = 10000;
  size_t batches_needed = (window_size + fill_batch - 1) / fill_batch;

  for (size_t b = 0; b < batches_needed; ++b) {
    size_t count = std::min(fill_batch, window_size - b * fill_batch);
    generateSmoothBatch(series_smooth, count);
    generateNoisyBatch(series_noisy, count);
    generateMultiFreqBatch(series_multi_freq, count);
    generateSquareBatch(series_square, count);
  }

  printf("Pre-fill complete. Total: %zuK points\n",
         (series_smooth.size() + series_noisy.size() + series_multi_freq.size() +
          series_square.size()) /
             1000);
}

void init() {
  stm_setup();
  renderer.init();
  line_renderer.init();
  renderer.setClearColor(splot::Color::darkGray());
  last_time = stm_now();

  srand(42);  // Reproducible noise
  resetAllSeries();
  prefillSeries();  // Start with FIFO already full

  printf("\nM4 Decimation Demo - FIFO Streaming\n");
  printf("====================================\n");
  printf("4 curves with FIFO sliding window (PlotJuggler pattern):\n");
  printf("  - Green (top):    Smooth sine wave\n");
  printf("  - Yellow (upper): Very noisy signal\n");
  printf("  - Cyan (lower):   Multi-frequency\n");
  printf("  - Magenta (bot):  Square wave + noise\n");
  printf("\nWindow size: %zuK points per series\n", window_size / 1000);
  printf("Batch size: %zu points/frame/series\n", batch_size);
  printf("\nControls:\n");
  printf("  Up/Down: Change window size (+/- 100K)\n");
  printf("  Left/Right: Change batch size (+/- 500)\n");
  printf("  D: Toggle decimation (currently %s)\n", use_decimation ? "ON" : "OFF");
  printf("  S: Toggle streaming (currently %s)\n", streaming ? "ON" : "OFF");
  printf("  R: Reset all series\n");
  printf("  Escape: Quit\n");
}

void frame() {
  uint64_t now = stm_now();
  double dt = stm_sec(stm_diff(now, last_time));
  last_time = now;

  // FIFO streaming: append new batches, old points automatically trimmed
  if (streaming) {
    generateSmoothBatch(series_smooth, batch_size);
    generateNoisyBatch(series_noisy, batch_size);
    generateMultiFreqBatch(series_multi_freq, batch_size);
    generateSquareBatch(series_square, batch_size);
  }

  renderer.beginFrame();

  int fb_width = renderer.canvasWidth();
  int fb_height = renderer.canvasHeight();

  line_renderer.beginBatch();

  // Render all 4 FIFO series at different Y offsets
  renderFifoSeries(series_smooth, fb_width, splot::Color::rgb(0.3F, 0.9F, 0.3F),
                   0.6F);  // Green, top
  renderFifoSeries(series_noisy, fb_width, splot::Color::rgb(0.9F, 0.9F, 0.3F),
                   0.2F);  // Yellow, upper
  renderFifoSeries(series_multi_freq, fb_width, splot::Color::rgb(0.3F, 0.9F, 0.9F),
                   -0.2F);  // Cyan, lower
  renderFifoSeries(series_square, fb_width, splot::Color::rgb(0.9F, 0.3F, 0.9F),
                   -0.6F);  // Magenta, bottom

  line_renderer.draw(fb_width, fb_height);

  renderer.endFrame();

  // Performance tracking
  last_frame_time = dt;
  frame_count++;

  if (frame_count % 60 == 0) {
    total_points_per_frame = series_smooth.size() + series_noisy.size() + series_multi_freq.size() +
                             series_square.size();
    printf(
        "\rDecimation %s | Stream %s | Window: %zuK | Batch: %zu | Total: %zuK pts | Frame: %.2f ms     ",
        use_decimation ? "ON" : "OFF", streaming ? "ON" : "OFF", window_size / 1000, batch_size,
        total_points_per_frame / 1000, last_frame_time * 1000.0);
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
      case SAPP_KEYCODE_UP:
        window_size = std::min(window_size + 100000, size_t{ 10000000 });
        series_smooth.setMaxPoints(window_size);
        series_noisy.setMaxPoints(window_size);
        series_multi_freq.setMaxPoints(window_size);
        series_square.setMaxPoints(window_size);
        printf("\nWindow size: %zuK points\n", window_size / 1000);
        break;
      case SAPP_KEYCODE_DOWN:
        if (window_size > 110000) {
          window_size -= 100000;
        } else {
          window_size = 10000;
        }
        series_smooth.setMaxPoints(window_size);
        series_noisy.setMaxPoints(window_size);
        series_multi_freq.setMaxPoints(window_size);
        series_square.setMaxPoints(window_size);
        printf("\nWindow size: %zuK points\n", window_size / 1000);
        break;
      case SAPP_KEYCODE_RIGHT:
        batch_size = std::min(batch_size + 500, size_t{ 10000 });
        printf("\nBatch size: %zu points/frame\n", batch_size);
        break;
      case SAPP_KEYCODE_LEFT:
        if (batch_size > 600) {
          batch_size -= 500;
        } else {
          batch_size = 100;
        }
        printf("\nBatch size: %zu points/frame\n", batch_size);
        break;
      case SAPP_KEYCODE_D:
        use_decimation = !use_decimation;
        series_smooth.setDecimationEnabled(use_decimation);
        series_noisy.setDecimationEnabled(use_decimation);
        series_multi_freq.setDecimationEnabled(use_decimation);
        series_square.setDecimationEnabled(use_decimation);
        printf("\nDecimation: %s\n", use_decimation ? "ON" : "OFF");
        break;
      case SAPP_KEYCODE_S:
      case SAPP_KEYCODE_SPACE:
        streaming = !streaming;
        printf("\nStreaming: %s\n", streaming ? "ON" : "OFF");
        break;
      case SAPP_KEYCODE_R:
        resetAllSeries();
        printf("\nAll series reset\n");
        break;
      default:
        break;
    }
  }
}

}  // anonymous namespace

sapp_desc sokol_main(int argc, char* argv[]) {
  // Parse command line: optional first argument is window size
  if (argc > 1) {
    long size = std::strtol(argv[1], nullptr, 10);
    if (size > 0) {
      window_size = static_cast<size_t>(size);
      printf("Window size: %zu\n", window_size);
    }
  }
  // Optional second argument is batch size
  if (argc > 2) {
    long size = std::strtol(argv[2], nullptr, 10);
    if (size > 0) {
      batch_size = static_cast<size_t>(size);
      printf("Batch size: %zu\n", batch_size);
    }
  }

  sapp_desc desc{};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot - M4 Decimation FIFO Streaming Demo";
  desc.icon.sokol_default = true;
  desc.logger.func = slog_func;
  desc.high_dpi = true;
  return desc;
}
