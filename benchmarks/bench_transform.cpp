/**
 * @file bench_transform.cpp
 * @brief Benchmark for ScaleMap and PlotArea coordinate transforms - Milestone M2.1
 *
 * Measures:
 * - ScaleMap transform/invTransform performance
 * - PlotArea dataToPixel/pixelToData performance
 * - Batch transform throughput
 *
 * Target from IMPLEMENTATION_PLAN.md:
 * - 10M transforms/second
 */

#include <splot/scale_map.h>
#include <splot/plot_area.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using Clock = std::chrono::high_resolution_clock;
using Duration = std::chrono::duration<double, std::micro>;

// Prevent compiler from optimizing away the computation
// Uses inline assembly or memory barrier to force the compiler to keep the value
template <typename T>
inline void doNotOptimize(T const& value) {
#if defined(__GNUC__) || defined(__clang__)
  asm volatile("" : : "r,m"(value) : "memory");
#else
  // MSVC fallback - cast to volatile
  static volatile T sink;
  sink = value;
#endif
}

// Test result tracking
struct BenchResult {
  const char* name;
  double throughput;  // transforms per second
  double target;      // target transforms per second
  bool passed;
};

std::vector<BenchResult> results;

void recordResult(const char* name, double throughput, double target) {
  bool passed = throughput >= target;
  static std::vector<std::string> nameStorage;
  nameStorage.push_back(name);
  results.push_back({ nameStorage.back().c_str(), throughput, target, passed });
  printf("  %-40s %10.2f M/s  (target: %.0f M/s)  [%s]\n", name, throughput / 1e6, target / 1e6,
         passed ? "PASS" : "FAIL");
}

// =============================================================================
// ScaleMap Benchmarks
// =============================================================================

void benchScaleMapTransform(size_t count) {
  splot::ScaleMap map;
  map.setDataRange(splot::RangeD{ 0.0, 1000.0 });
  map.setPixelRange(splot::RangeD{ 0.0, 1920.0 });

  // Generate test data
  std::vector<double> inputs(count);
  std::mt19937 rng(42);
  std::uniform_real_distribution<double> dist(0.0, 1000.0);
  for (auto& v : inputs) {
    v = dist(rng);
  }

  // Benchmark transform
  double sum = 0.0;
  auto start = Clock::now();
  for (size_t i = 0; i < count; ++i) {
    sum += map.transform(inputs[i]);
  }
  auto end = Clock::now();
  doNotOptimize(sum);

  double timeUs = std::chrono::duration_cast<Duration>(end - start).count();
  double throughput = static_cast<double>(count) / (timeUs * 1e-6);

  char name[64];
  snprintf(name, sizeof(name), "ScaleMap.transform (%zuK)", count / 1000);
  recordResult(name, throughput, 10e6);  // 10M/s target
}

void benchScaleMapInvTransform(size_t count) {
  splot::ScaleMap map;
  map.setDataRange(splot::RangeD{ 0.0, 1000.0 });
  map.setPixelRange(splot::RangeD{ 0.0, 1920.0 });

  std::vector<double> inputs(count);
  std::mt19937 rng(42);
  std::uniform_real_distribution<double> dist(0.0, 1920.0);
  for (auto& v : inputs) {
    v = dist(rng);
  }

  double sum = 0.0;
  auto start = Clock::now();
  for (size_t i = 0; i < count; ++i) {
    sum += map.invTransform(inputs[i]);
  }
  auto end = Clock::now();
  doNotOptimize(sum);

  double timeUs = std::chrono::duration_cast<Duration>(end - start).count();
  double throughput = static_cast<double>(count) / (timeUs * 1e-6);

  char name[64];
  snprintf(name, sizeof(name), "ScaleMap.invTransform (%zuK)", count / 1000);
  recordResult(name, throughput, 10e6);
}

void benchScaleMapInverted(size_t count) {
  splot::ScaleMap map;
  map.setDataRange(splot::RangeD{ 0.0, 1000.0 });
  map.setPixelRange(splot::RangeD{ 0.0, 1920.0 });
  map.setInverted(true);

  std::vector<double> inputs(count);
  std::mt19937 rng(42);
  std::uniform_real_distribution<double> dist(0.0, 1000.0);
  for (auto& v : inputs) {
    v = dist(rng);
  }

  double sum = 0.0;
  auto start = Clock::now();
  for (size_t i = 0; i < count; ++i) {
    sum += map.transform(inputs[i]);
  }
  auto end = Clock::now();
  doNotOptimize(sum);

  double timeUs = std::chrono::duration_cast<Duration>(end - start).count();
  double throughput = static_cast<double>(count) / (timeUs * 1e-6);

  char name[64];
  snprintf(name, sizeof(name), "ScaleMap.transform inverted (%zuK)", count / 1000);
  recordResult(name, throughput, 10e6);
}

// =============================================================================
// PlotArea Benchmarks
// =============================================================================

void benchPlotAreaTransform(size_t count) {
  splot::PlotArea area;
  area.setCanvasSize(1920, 1080);
  area.setMargins(splot::Margins{ 60, 20, 20, 40 });
  area.setXRange(splot::RangeD(0.0, 1000.0));
  area.setYRange(splot::RangeD(-100.0, 100.0));

  std::vector<double> xInputs(count);
  std::vector<double> yInputs(count);
  std::mt19937 rng(42);
  std::uniform_real_distribution<double> xDist(0.0, 1000.0);
  std::uniform_real_distribution<double> yDist(-100.0, 100.0);
  for (size_t i = 0; i < count; ++i) {
    xInputs[i] = xDist(rng);
    yInputs[i] = yDist(rng);
  }

  double sum = 0.0;
  auto start = Clock::now();
  for (size_t i = 0; i < count; ++i) {
    sum += area.dataToPixelX(xInputs[i]);
    sum += area.dataToPixelY(yInputs[i]);
  }
  auto end = Clock::now();
  doNotOptimize(sum);

  double timeUs = std::chrono::duration_cast<Duration>(end - start).count();
  // 2 transforms per iteration
  double throughput = static_cast<double>(count * 2) / (timeUs * 1e-6);

  char name[64];
  snprintf(name, sizeof(name), "PlotArea.dataToPixel X+Y (%zuK pts)", count / 1000);
  recordResult(name, throughput, 10e6);
}

void benchPlotAreaInvTransform(size_t count) {
  splot::PlotArea area;
  area.setCanvasSize(1920, 1080);
  area.setMargins(splot::Margins{ 60, 20, 20, 40 });
  area.setXRange(splot::RangeD(0.0, 1000.0));
  area.setYRange(splot::RangeD(-100.0, 100.0));

  std::vector<double> pxInputs(count);
  std::vector<double> pyInputs(count);
  std::mt19937 rng(42);
  std::uniform_real_distribution<double> pxDist(60.0, 1900.0);
  std::uniform_real_distribution<double> pyDist(20.0, 1040.0);
  for (size_t i = 0; i < count; ++i) {
    pxInputs[i] = pxDist(rng);
    pyInputs[i] = pyDist(rng);
  }

  double sum = 0.0;
  auto start = Clock::now();
  for (size_t i = 0; i < count; ++i) {
    sum += area.pixelToDataX(pxInputs[i]);
    sum += area.pixelToDataY(pyInputs[i]);
  }
  auto end = Clock::now();
  doNotOptimize(sum);

  double timeUs = std::chrono::duration_cast<Duration>(end - start).count();
  double throughput = static_cast<double>(count * 2) / (timeUs * 1e-6);

  char name[64];
  snprintf(name, sizeof(name), "PlotArea.pixelToData X+Y (%zuK pts)", count / 1000);
  recordResult(name, throughput, 10e6);
}

// =============================================================================
// Streaming Simulation: Continuous transform during data updates
// =============================================================================

void benchStreamingTransform() {
  splot::PlotArea area;
  area.setCanvasSize(1920, 1080);
  area.setMargins(splot::Margins{ 60, 20, 20, 40 });

  // Simulate 1 second of 50Hz rendering with 1000 points per frame
  const size_t pointsPerFrame = 1000;
  const size_t totalFrames = 50;                                    // 1 second worth
  const size_t totalTransforms = totalFrames * pointsPerFrame * 2;  // X + Y

  std::vector<double> xData(pointsPerFrame);
  std::vector<double> yData(pointsPerFrame);
  std::mt19937 rng(42);
  std::uniform_real_distribution<double> xDist(0.0, 1000.0);
  std::uniform_real_distribution<double> yDist(-100.0, 100.0);

  double sum = 0.0;
  auto start = Clock::now();

  for (size_t frame = 0; frame < totalFrames; ++frame) {
    // Update data range (simulating scrolling)
    double xMin = static_cast<double>(frame) * 10.0;
    double xMax = xMin + 1000.0;
    area.setXRange(splot::RangeD(xMin, xMax));

    // Generate frame data
    for (size_t i = 0; i < pointsPerFrame; ++i) {
      xData[i] = xMin + xDist(rng);
      yData[i] = yDist(rng);
    }

    // Transform all points
    for (size_t i = 0; i < pointsPerFrame; ++i) {
      sum += area.dataToPixelX(xData[i]);
      sum += area.dataToPixelY(yData[i]);
    }
  }

  auto end = Clock::now();
  doNotOptimize(sum);

  double timeUs = std::chrono::duration_cast<Duration>(end - start).count();
  double throughput = static_cast<double>(totalTransforms) / (timeUs * 1e-6);
  double frameTimeUs = timeUs / static_cast<double>(totalFrames);

  printf("  Streaming simulation: %zu frames, %.2f us/frame transform time\n", totalFrames,
         frameTimeUs);
  recordResult("Streaming transform (50Hz, 1K pts)", throughput, 10e6);
}

// =============================================================================
// Main
// =============================================================================

int main() {
  printf("\n=== ScaleMap/PlotArea Transform Benchmark (M2.1) ===\n\n");

  printf("ScaleMap benchmarks:\n");
  benchScaleMapTransform(100000);
  benchScaleMapTransform(1000000);
  benchScaleMapInvTransform(100000);
  benchScaleMapInvTransform(1000000);
  benchScaleMapInverted(1000000);

  printf("\nPlotArea benchmarks:\n");
  benchPlotAreaTransform(100000);
  benchPlotAreaTransform(1000000);
  benchPlotAreaInvTransform(100000);
  benchPlotAreaInvTransform(1000000);

  printf("\nStreaming simulation:\n");
  benchStreamingTransform();

  printf("\n=== Summary ===\n\n");

  int passed = 0;
  int failed = 0;
  for (const auto& r : results) {
    if (r.passed) {
      ++passed;
    } else {
      ++failed;
    }
  }

  printf("Passed: %d / %zu\n", passed, results.size());
  if (failed > 0) {
    printf("FAILED: %d tests did not meet targets\n", failed);
    return 1;
  }

  printf("\nAll benchmarks PASSED!\n");
  return 0;
}
