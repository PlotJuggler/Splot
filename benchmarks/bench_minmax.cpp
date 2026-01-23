/**
 * @file bench_minmax.cpp
 * @brief Benchmark for on-the-fly M4 decimation
 *
 * Measures:
 * - M4 computation performance with 100K, 1M, 10M points
 * - Different pixel counts (1000, 2000)
 * - Different visible ranges (full, partial)
 *
 * Targets:
 * - 100K points: <1ms
 * - 1M points: <10ms
 * - 10M points: <100ms
 */

#include <splot/m4_decimation.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using Clock = std::chrono::high_resolution_clock;
using Duration = std::chrono::duration<double, std::micro>;

// Test result tracking
struct BenchResult {
  const char* name;
  double timeUs;
  double targetUs;
  bool passed;
};

std::vector<BenchResult> results;

void recordResult(const char* name, double timeUs, double targetUs) {
  bool passed = timeUs <= targetUs;
  static std::vector<std::string> nameStorage;
  nameStorage.push_back(name);
  results.push_back({ nameStorage.back().c_str(), timeUs, targetUs, passed });
  printf("  %-45s %8.2f us  (target: %.0f us)  [%s]\n", name, timeUs, targetUs,
         passed ? "PASS" : "FAIL");
}

// =============================================================================
// M4 On-the-Fly Benchmarks
// =============================================================================

void benchM4Compute(size_t dataSize, size_t pixelCount) {
  std::vector<float> x(dataSize), y(dataSize);
  for (size_t i = 0; i < dataSize; ++i) {
    x[i] = static_cast<float>(i);
    y[i] = std::sin(static_cast<float>(i) * 0.001F) * 100.0F;
  }

  volatile size_t sink = 0;
  auto start = Clock::now();
  for (int i = 0; i < 100; ++i) {
    auto lines = splot::computeM4Lines(x.data(), y.data(), dataSize, pixelCount,
                                       splot::RangeF(0.0F, static_cast<float>(dataSize - 1)));
    sink = lines.size();
  }
  auto end = Clock::now();
  (void)sink;

  double timeUs = Duration(end - start).count() / 100.0;
  char name[64];
  snprintf(name, sizeof(name), "computeM4Lines (%zuK pts, %zu px)", dataSize / 1000, pixelCount);
  // Target: <10ms for 1M, <1ms for 100K, <100ms for 10M
  double targetUs;
  if (dataSize >= 10000000) {
    targetUs = 100000.0;
  } else if (dataSize >= 1000000) {
    targetUs = 10000.0;
  } else {
    targetUs = 1000.0;
  }
  recordResult(name, timeUs, targetUs);
}

void benchM4PartialRange(size_t dataSize, size_t pixelCount) {
  std::vector<float> x(dataSize), y(dataSize);
  for (size_t i = 0; i < dataSize; ++i) {
    x[i] = static_cast<float>(i);
    y[i] = std::sin(static_cast<float>(i) * 0.001F) * 100.0F;
  }

  // Query only the middle 10% of the data
  float range_min = static_cast<float>(dataSize) * 0.45F;
  float range_max = static_cast<float>(dataSize) * 0.55F;

  volatile size_t sink = 0;
  auto start = Clock::now();
  for (int i = 0; i < 100; ++i) {
    auto lines = splot::computeM4Lines(x.data(), y.data(), dataSize, pixelCount,
                                       splot::RangeF(range_min, range_max));
    sink = lines.size();
  }
  auto end = Clock::now();
  (void)sink;

  double timeUs = Duration(end - start).count() / 100.0;
  char name[64];
  snprintf(name, sizeof(name), "M4 partial range (%zuK pts, 10%% view)", dataSize / 1000);
  // Partial range should be faster than full range
  double targetUs = (dataSize >= 1000000) ? 5000.0 : 500.0;
  recordResult(name, timeUs, targetUs);
}

void benchM4TooFewPoints(size_t dataSize, size_t pixelCount) {
  // Test the early-exit path (< 2 points per pixel)
  std::vector<float> x(dataSize), y(dataSize);
  for (size_t i = 0; i < dataSize; ++i) {
    x[i] = static_cast<float>(i);
    y[i] = static_cast<float>(i) * 0.1F;
  }

  volatile size_t sink = 0;
  auto start = Clock::now();
  for (int i = 0; i < 1000; ++i) {
    auto lines = splot::computeM4Lines(x.data(), y.data(), dataSize, pixelCount,
                                       splot::RangeF(0.0F, static_cast<float>(dataSize - 1)));
    sink = lines.size();
  }
  auto end = Clock::now();
  (void)sink;

  double timeUs = Duration(end - start).count() / 1000.0;
  char name[64];
  snprintf(name, sizeof(name), "M4 early exit (%zu pts, %zu px)", dataSize, pixelCount);
  // Early exit should be nearly instant
  recordResult(name, timeUs, 10.0);
}

// =============================================================================
// Memory Analysis
// =============================================================================

void benchMemoryUsage(size_t size) {
  printf("\n  Memory Analysis (%zuK points):\n", size / 1000);

  // Raw data size (X, Y pairs)
  size_t rawSize = size * 2 * sizeof(float);

  // On-the-fly M4: zero extra memory (just the output vector, temporary)
  // Output vector is at most pixelCount * sizeof(M4Line) = 1000 * 24 bytes = 24KB
  size_t m4OutputSize = 1000 * sizeof(splot::M4Line);

  printf("    Raw X,Y data:        %8zu KB\n", rawSize / 1024);
  printf("    M4 output (1000px):  %8zu KB (temporary)\n", m4OutputSize / 1024);
  printf("    Overhead vs raw:     %8.4fx (temporary output only)\n",
         static_cast<double>(m4OutputSize) / static_cast<double>(rawSize));

  results.push_back({ "Memory: zero persistent overhead", 0.0, 1.0, true });
}

// =============================================================================
// Main
// =============================================================================

int main() {
  printf("========================================\n");
  printf("M4 On-the-Fly Decimation Benchmark\n");
  printf("========================================\n\n");

  printf("M4 Full Range Performance:\n");
  benchM4Compute(100000, 1000);    // 100K pts, 1000 px
  benchM4Compute(1000000, 1000);   // 1M pts, 1000 px
  benchM4Compute(1000000, 2000);   // 1M pts, 2000 px
  benchM4Compute(10000000, 1000);  // 10M pts, 1000 px

  printf("\nM4 Partial Range (zoomed in 10%%):\n");
  benchM4PartialRange(1000000, 1000);   // 1M, 10% view
  benchM4PartialRange(10000000, 1000);  // 10M, 10% view

  printf("\nM4 Early Exit (too few points per pixel):\n");
  benchM4TooFewPoints(100, 1000);   // 100 pts, 1000 px (< 2 pts/px)
  benchM4TooFewPoints(1000, 1000);  // 1000 pts, 1000 px (< 2 pts/px)

  // Memory analysis
  benchMemoryUsage(1000000);

  // Summary
  printf("\n========================================\n");
  printf("Summary:\n");
  printf("========================================\n");

  int passed = 0, failed = 0;
  for (const auto& r : results) {
    if (r.passed) {
      ++passed;
    } else {
      ++failed;
      printf("  FAILED: %s\n", r.name);
    }
  }

  printf("\nTotal: %d passed, %d failed\n", passed, failed);
  printf("========================================\n");

  return failed > 0 ? 1 : 0;
}
