/**
 * @file bench_zoom.cpp
 * @brief Benchmark for PlotMagnifier zoom responsiveness - Milestone M3.1
 *
 * Measures:
 * - PlotMagnifier::onScroll() latency
 * - Zoom operation throughput
 * - Different zoom modes performance
 *
 * Target from IMPLEMENTATION_PLAN.md M3.1:
 * - Zoom latency < 20ms (for 50 Hz responsiveness)
 */

#include <splot/plot_magnifier.h>
#include <splot/plot_area.h>
#include <splot/input_events.h>

#include <chrono>
#include <cstdio>
#include <vector>
#include <random>

using Clock = std::chrono::high_resolution_clock;
using Duration = std::chrono::duration<double, std::micro>;

// Prevent compiler from optimizing away the computation
template <typename T>
inline void doNotOptimize(T const& value) {
#if defined(__GNUC__) || defined(__clang__)
  asm volatile("" : : "r,m"(value) : "memory");
#else
  static volatile T sink;
  sink = value;
#endif
}

// Test result tracking
struct BenchResult {
  const char* name;
  double latency_us;  // latency in microseconds
  double target_us;   // target latency in microseconds
  bool passed;
};

std::vector<BenchResult> results;

void recordResult(const char* name, double latency_us, double target_us) {
  bool passed = latency_us <= target_us;
  results.push_back({ name, latency_us, target_us, passed });
  printf("  %-40s %10.2f us  (target: %.0f us)  [%s]\n", name, latency_us, target_us,
         passed ? "PASS" : "FAIL");
}

// =============================================================================
// PlotMagnifier Benchmarks
// =============================================================================

void benchZoomLatency(size_t iterations) {
  splot::PlotArea area;
  area.setCanvasSize(1920, 1080);
  area.setMargins(splot::Margins{ 60, 40, 40, 60 });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  splot::PlotMagnifier magnifier(area);

  // Create scroll event
  splot::ScrollEvent evt{};
  evt.x = 960.0;  // Center of canvas
  evt.y = 540.0;
  evt.dx = 0.0;
  evt.dy = 1.0;  // Zoom in
  evt.timestamp = 0;

  // Warmup
  for (size_t i = 0; i < 100; ++i) {
    evt.dy = (i % 2 == 0) ? 1.0 : -1.0;  // Alternate zoom in/out
    magnifier.onScroll(evt);
  }

  // Reset range
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  // Benchmark
  auto start = Clock::now();
  for (size_t i = 0; i < iterations; ++i) {
    evt.dy = (i % 2 == 0) ? 1.0 : -1.0;  // Alternate zoom in/out
    magnifier.onScroll(evt);
    doNotOptimize(area.xScaleMap().dataRange().min);  // Prevent optimization
  }
  auto end = Clock::now();

  double elapsed_us = std::chrono::duration<double, std::micro>(end - start).count();
  double latency_us = elapsed_us / static_cast<double>(iterations);

  recordResult("PlotMagnifier::onScroll() latency", latency_us, 20000.0);  // 20ms = 20000us
}

void benchZoomAtDifferentPositions(size_t iterations) {
  splot::PlotArea area;
  area.setCanvasSize(1920, 1080);
  area.setMargins(splot::Margins{ 60, 40, 40, 60 });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  splot::PlotMagnifier magnifier(area);

  // Generate random positions
  std::mt19937 rng(42);
  std::uniform_real_distribution<double> dist_x(0.0, 1920.0);
  std::uniform_real_distribution<double> dist_y(0.0, 1080.0);

  std::vector<splot::ScrollEvent> events(iterations);
  for (size_t i = 0; i < iterations; ++i) {
    events[i].x = dist_x(rng);
    events[i].y = dist_y(rng);
    events[i].dx = 0.0;
    events[i].dy = (i % 2 == 0) ? 1.0 : -1.0;
    events[i].timestamp = 0;
  }

  // Warmup
  for (size_t i = 0; i < 100; ++i) {
    magnifier.onScroll(events[i % events.size()]);
  }

  // Reset
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  // Benchmark
  auto start = Clock::now();
  for (size_t i = 0; i < iterations; ++i) {
    magnifier.onScroll(events[i]);
    doNotOptimize(area.xScaleMap().dataRange().min);
  }
  auto end = Clock::now();

  double elapsed_us = std::chrono::duration<double, std::micro>(end - start).count();
  double latency_us = elapsed_us / static_cast<double>(iterations);

  recordResult("Zoom at random positions", latency_us, 20000.0);
}

void benchZoomXAxisOnly(size_t iterations) {
  splot::PlotArea area;
  area.setCanvasSize(1920, 1080);
  area.setMargins(splot::Margins{ 60, 40, 40, 60 });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  splot::PlotMagnifier magnifier(area);
  magnifier.setZoomMode(splot::ZoomMode::X_AXIS);

  splot::ScrollEvent evt{};
  evt.x = 960.0;
  evt.y = 540.0;
  evt.dx = 0.0;
  evt.dy = 1.0;
  evt.timestamp = 0;

  // Warmup
  for (size_t i = 0; i < 100; ++i) {
    evt.dy = (i % 2 == 0) ? 1.0 : -1.0;
    magnifier.onScroll(evt);
  }

  // Reset
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  // Benchmark
  auto start = Clock::now();
  for (size_t i = 0; i < iterations; ++i) {
    evt.dy = (i % 2 == 0) ? 1.0 : -1.0;
    magnifier.onScroll(evt);
    doNotOptimize(area.xScaleMap().dataRange().min);
  }
  auto end = Clock::now();

  double elapsed_us = std::chrono::duration<double, std::micro>(end - start).count();
  double latency_us = elapsed_us / static_cast<double>(iterations);

  recordResult("Zoom X-axis only", latency_us, 20000.0);
}

void benchZoomYAxisOnly(size_t iterations) {
  splot::PlotArea area;
  area.setCanvasSize(1920, 1080);
  area.setMargins(splot::Margins{ 60, 40, 40, 60 });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  splot::PlotMagnifier magnifier(area);
  magnifier.setZoomMode(splot::ZoomMode::Y_AXIS);

  splot::ScrollEvent evt{};
  evt.x = 960.0;
  evt.y = 540.0;
  evt.dx = 0.0;
  evt.dy = 1.0;
  evt.timestamp = 0;

  // Warmup
  for (size_t i = 0; i < 100; ++i) {
    evt.dy = (i % 2 == 0) ? 1.0 : -1.0;
    magnifier.onScroll(evt);
  }

  // Reset
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  // Benchmark
  auto start = Clock::now();
  for (size_t i = 0; i < iterations; ++i) {
    evt.dy = (i % 2 == 0) ? 1.0 : -1.0;
    magnifier.onScroll(evt);
    doNotOptimize(area.yScaleMap().dataRange().min);
  }
  auto end = Clock::now();

  double elapsed_us = std::chrono::duration<double, std::micro>(end - start).count();
  double latency_us = elapsed_us / static_cast<double>(iterations);

  recordResult("Zoom Y-axis only", latency_us, 20000.0);
}

void benchZoomWithLimits(size_t iterations) {
  splot::PlotArea area;
  area.setCanvasSize(1920, 1080);
  area.setMargins(splot::Margins{ 60, 40, 40, 60 });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  splot::PlotMagnifier magnifier(area);
  magnifier.setMinRange(0.1);
  magnifier.setMaxRange(100.0);

  splot::ScrollEvent evt{};
  evt.x = 960.0;
  evt.y = 540.0;
  evt.dx = 0.0;
  evt.dy = 1.0;
  evt.timestamp = 0;

  // Warmup
  for (size_t i = 0; i < 100; ++i) {
    evt.dy = (i % 2 == 0) ? 1.0 : -1.0;
    magnifier.onScroll(evt);
  }

  // Reset
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  // Benchmark
  auto start = Clock::now();
  for (size_t i = 0; i < iterations; ++i) {
    evt.dy = (i % 2 == 0) ? 1.0 : -1.0;
    magnifier.onScroll(evt);
    doNotOptimize(area.xScaleMap().dataRange().min);
  }
  auto end = Clock::now();

  double elapsed_us = std::chrono::duration<double, std::micro>(end - start).count();
  double latency_us = elapsed_us / static_cast<double>(iterations);

  recordResult("Zoom with limits", latency_us, 20000.0);
}

// =============================================================================
// Main
// =============================================================================

int main() {
  printf("\n=== Zoom Responsiveness Benchmark (M3.1) ===\n\n");
  printf("Target: < 20ms (20000 us) zoom latency for 50 Hz responsiveness\n\n");

  const size_t iterations = 10000;

  printf("Running benchmarks (%zu iterations each)...\n\n", iterations);

  benchZoomLatency(iterations);
  benchZoomAtDifferentPositions(iterations);
  benchZoomXAxisOnly(iterations);
  benchZoomYAxisOnly(iterations);
  benchZoomWithLimits(iterations);

  // Summary
  printf("\n=== Summary ===\n");
  size_t passed = 0;
  size_t total = results.size();
  for (const auto& r : results) {
    if (r.passed) {
      ++passed;
    }
  }

  printf("Passed: %zu / %zu\n", passed, total);

  if (passed == total) {
    printf("\n✓ All zoom benchmarks PASSED - Zoom is responsive enough for 50 Hz\n");
    return 0;
  }

  printf("\n✗ Some zoom benchmarks FAILED - Zoom may not meet 50 Hz target\n");
  return 1;
}
