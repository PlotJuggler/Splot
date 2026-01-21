/**
 * @file test_scale_engine.cpp
 * @brief Unit tests for ScaleEngine class
 *
 * Tests cover:
 * - Nice number rounding (1, 2, 5 × 10^n)
 * - Tick calculation for various ranges
 * - Edge cases (zero range, inverted range, extreme values)
 * - Minor tick generation
 */

#include <gtest/gtest.h>
#include <splot/scale_engine.h>
#include <cmath>
#include <algorithm>

using namespace splot;

// =============================================================================
// Nice Number Tests
// =============================================================================

TEST(ScaleEngine, NiceNumberRounding) {
  ScaleEngine engine;

  // Rounding to nearest nice number (ceiling=false)
  // Nice numbers are: 1, 2, 5 × 10^n

  // Values near 1
  EXPECT_DOUBLE_EQ(engine.niceNumber(1.0, false), 1.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(1.1, false), 1.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(1.4, false), 1.0);

  // Values near 2
  EXPECT_DOUBLE_EQ(engine.niceNumber(1.6, false), 2.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(2.0, false), 2.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(2.5, false), 2.0);

  // Values near 5
  EXPECT_DOUBLE_EQ(engine.niceNumber(3.5, false), 5.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(5.0, false), 5.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(7.0, false), 5.0);

  // Values near 10
  EXPECT_DOUBLE_EQ(engine.niceNumber(8.0, false), 10.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(10.0, false), 10.0);
}

TEST(ScaleEngine, NiceNumberCeiling) {
  ScaleEngine engine;

  // Rounding up (ceiling=true)
  // Should always round up to next nice number

  EXPECT_DOUBLE_EQ(engine.niceNumber(1.0, true), 1.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(1.1, true), 2.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(2.0, true), 2.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(2.1, true), 5.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(5.0, true), 5.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(5.1, true), 10.0);
}

TEST(ScaleEngine, NiceNumberDecades) {
  ScaleEngine engine;

  // Test across different orders of magnitude
  EXPECT_DOUBLE_EQ(engine.niceNumber(0.01, false), 0.01);
  EXPECT_DOUBLE_EQ(engine.niceNumber(0.1, false), 0.1);
  EXPECT_DOUBLE_EQ(engine.niceNumber(10.0, false), 10.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(100.0, false), 100.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(1000.0, false), 1000.0);

  // Test 2 × 10^n
  EXPECT_DOUBLE_EQ(engine.niceNumber(0.02, false), 0.02);
  EXPECT_DOUBLE_EQ(engine.niceNumber(0.2, false), 0.2);
  EXPECT_DOUBLE_EQ(engine.niceNumber(20.0, false), 20.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(200.0, false), 200.0);

  // Test 5 × 10^n
  EXPECT_DOUBLE_EQ(engine.niceNumber(0.05, false), 0.05);
  EXPECT_DOUBLE_EQ(engine.niceNumber(0.5, false), 0.5);
  EXPECT_DOUBLE_EQ(engine.niceNumber(50.0, false), 50.0);
  EXPECT_DOUBLE_EQ(engine.niceNumber(500.0, false), 500.0);
}

TEST(ScaleEngine, NiceNumberSmallValues) {
  ScaleEngine engine;

  // Very small values
  EXPECT_NEAR(engine.niceNumber(1e-6, false), 1e-6, 1e-16);
  EXPECT_NEAR(engine.niceNumber(2e-6, false), 2e-6, 1e-16);
  EXPECT_NEAR(engine.niceNumber(5e-6, false), 5e-6, 1e-16);
  EXPECT_NEAR(engine.niceNumber(1.5e-6, false), 2e-6, 1e-16);
}

TEST(ScaleEngine, NiceNumberLargeValues) {
  ScaleEngine engine;

  // Very large values
  EXPECT_NEAR(engine.niceNumber(1e9, false), 1e9, 1.0);
  EXPECT_NEAR(engine.niceNumber(2e9, false), 2e9, 1.0);
  EXPECT_NEAR(engine.niceNumber(5e9, false), 5e9, 1.0);
}

// =============================================================================
// Basic Tick Calculation Tests
// =============================================================================

TEST(ScaleEngine, BasicTickCalculation) {
  ScaleEngine engine;

  // Range [0, 100] with 5 ticks
  TickResult result = engine.calculate(0.0, 100.0, 5);

  // Should have approximately 5 major ticks
  EXPECT_GE(result.major_ticks.size(), 4u);
  EXPECT_LE(result.major_ticks.size(), 7u);

  // First tick should be at or near 0
  EXPECT_LE(result.major_ticks.front(), 0.0);

  // Last tick should be at or beyond 100
  EXPECT_GE(result.major_ticks.back(), 100.0);

  // Major interval should be a nice number (10, 20, or 25 for this range)
  EXPECT_TRUE(result.major_interval == 10.0 || result.major_interval == 20.0 ||
              result.major_interval == 25.0 || result.major_interval == 50.0)
      << "Major interval was: " << result.major_interval;

  // Ticks should be sorted
  EXPECT_TRUE(std::is_sorted(result.major_ticks.begin(), result.major_ticks.end()));
}

TEST(ScaleEngine, NegativeRange) {
  ScaleEngine engine;

  // Range [-50, 50] - symmetric around 0
  TickResult result = engine.calculate(-50.0, 50.0, 5);

  // Should include 0 as a tick
  bool hasZero = false;
  for (double tick : result.major_ticks) {
    if (std::abs(tick) < 1e-10) {
      hasZero = true;
      break;
    }
  }
  EXPECT_TRUE(hasZero) << "Ticks should include 0 for symmetric range";

  // Ticks should span the range
  EXPECT_LE(result.major_ticks.front(), -50.0);
  EXPECT_GE(result.major_ticks.back(), 50.0);
}

TEST(ScaleEngine, SmallRange) {
  ScaleEngine engine;

  // Range [0, 1] with 5 ticks
  TickResult result = engine.calculate(0.0, 1.0, 5);

  EXPECT_GE(result.major_ticks.size(), 4u);
  EXPECT_LE(result.major_ticks.size(), 7u);

  // Interval should be something like 0.1, 0.2, or 0.25
  EXPECT_GT(result.major_interval, 0.0);
  EXPECT_LE(result.major_interval, 0.5);
}

TEST(ScaleEngine, LargeRange) {
  ScaleEngine engine;

  // Range [0, 1000000] with 5 ticks
  TickResult result = engine.calculate(0.0, 1000000.0, 5);

  EXPECT_GE(result.major_ticks.size(), 4u);
  EXPECT_LE(result.major_ticks.size(), 7u);

  // Interval should be a large nice number
  EXPECT_GE(result.major_interval, 100000.0);
}

TEST(ScaleEngine, NonZeroOrigin) {
  ScaleEngine engine;

  // Range [1000, 1100] - offset from origin
  TickResult result = engine.calculate(1000.0, 1100.0, 5);

  EXPECT_GE(result.major_ticks.size(), 4u);
  EXPECT_LE(result.major_ticks.size(), 7u);

  // First tick should be at or below 1000
  EXPECT_LE(result.major_ticks.front(), 1000.0);

  // Last tick should be at or above 1100
  EXPECT_GE(result.major_ticks.back(), 1100.0);

  // All ticks should be in reasonable proximity to the range
  for (double tick : result.major_ticks) {
    EXPECT_GE(tick, 900.0);
    EXPECT_LE(tick, 1200.0);
  }
}

TEST(ScaleEngine, VerySmallRange) {
  ScaleEngine engine;

  // Range [0, 1e-6] - tiny values
  TickResult result = engine.calculate(0.0, 1e-6, 5);

  EXPECT_GE(result.major_ticks.size(), 4u);
  EXPECT_LE(result.major_ticks.size(), 7u);

  // Interval should be appropriately small
  EXPECT_GT(result.major_interval, 0.0);
  EXPECT_LT(result.major_interval, 1e-5);
}

// =============================================================================
// Minor Ticks Tests
// =============================================================================

TEST(ScaleEngine, MinorTicks) {
  ScaleEngine engine;

  TickResult result = engine.calculate(0.0, 100.0, 5);

  // Should have minor ticks
  EXPECT_GT(result.minor_ticks.size(), 0u);

  // Minor interval should be smaller than major interval
  EXPECT_GT(result.minor_interval, 0.0);
  EXPECT_LT(result.minor_interval, result.major_interval);

  // Minor ticks should be sorted
  EXPECT_TRUE(std::is_sorted(result.minor_ticks.begin(), result.minor_ticks.end()));

  // Minor ticks should not duplicate major ticks
  for (double minor : result.minor_ticks) {
    bool coincideWithMajor = false;
    for (double major : result.major_ticks) {
      if (std::abs(minor - major) < 1e-10) {
        coincideWithMajor = true;
        break;
      }
    }
    EXPECT_FALSE(coincideWithMajor) << "Minor tick " << minor << " coincides with a major tick";
  }
}

TEST(ScaleEngine, MinorTicksBetweenMajors) {
  ScaleEngine engine;

  TickResult result = engine.calculate(0.0, 100.0, 5);

  // Count minor ticks between first two major ticks
  if (result.major_ticks.size() >= 2) {
    double major1 = result.major_ticks[0];
    double major2 = result.major_ticks[1];

    int minorsInBetween = 0;
    for (double minor : result.minor_ticks) {
      if (minor > major1 && minor < major2) {
        minorsInBetween++;
      }
    }

    // Should have some minor ticks between majors
    EXPECT_GT(minorsInBetween, 0);
  }
}

// =============================================================================
// Edge Cases Tests
// =============================================================================

TEST(ScaleEngine, ZeroRange) {
  ScaleEngine engine;

  // Range [50, 50] - zero width
  TickResult result = engine.calculate(50.0, 50.0, 5);

  // Should handle gracefully - might return empty or single tick
  // Should not crash or produce invalid results
  EXPECT_GE(result.major_ticks.size(), 0u);

  // If ticks are produced, they should be near 50
  for (double tick : result.major_ticks) {
    EXPECT_NEAR(tick, 50.0, 100.0);  // Reasonable tolerance
  }
}

TEST(ScaleEngine, InvertedRange) {
  ScaleEngine engine;

  // Range [100, 0] - max < min
  TickResult result = engine.calculate(100.0, 0.0, 5);

  // Should handle gracefully - either swap or produce valid ticks
  // Implementation may swap min/max internally
  EXPECT_GE(result.major_ticks.size(), 0u);

  // If ticks are produced, they should span [0, 100]
  if (!result.major_ticks.empty()) {
    // Check that we have reasonable tick values
    for (double tick : result.major_ticks) {
      EXPECT_GE(tick, -20.0);
      EXPECT_LE(tick, 120.0);
    }
  }
}

TEST(ScaleEngine, NegativeValues) {
  ScaleEngine engine;

  // Range [-200, -100] - all negative
  TickResult result = engine.calculate(-200.0, -100.0, 5);

  EXPECT_GE(result.major_ticks.size(), 4u);
  EXPECT_LE(result.major_ticks.size(), 7u);

  // All ticks should be negative
  for (double tick : result.major_ticks) {
    EXPECT_LE(tick, 0.0);
  }

  // Should span the range
  EXPECT_LE(result.major_ticks.front(), -200.0);
  EXPECT_GE(result.major_ticks.back(), -100.0);
}

TEST(ScaleEngine, VeryCloseValues) {
  ScaleEngine engine;

  // Range [1.0, 1.000001] - extremely close values
  TickResult result = engine.calculate(1.0, 1.000001, 5);

  // Should produce valid ticks despite tiny range
  EXPECT_GE(result.major_ticks.size(), 0u);

  // Major interval should be positive and tiny
  if (result.major_interval > 0) {
    EXPECT_LT(result.major_interval, 1e-3);
  }
}

// =============================================================================
// Different Target Tick Counts
// =============================================================================

TEST(ScaleEngine, FewTicks) {
  ScaleEngine engine;

  // Request only 2-3 ticks
  TickResult result = engine.calculate(0.0, 100.0, 2);

  // Should have approximately 2-4 major ticks
  EXPECT_GE(result.major_ticks.size(), 2u);
  EXPECT_LE(result.major_ticks.size(), 5u);
}

TEST(ScaleEngine, ManyTicks) {
  ScaleEngine engine;

  // Request 10 ticks
  TickResult result = engine.calculate(0.0, 100.0, 10);

  // Should have approximately 8-12 major ticks
  EXPECT_GE(result.major_ticks.size(), 6u);
  EXPECT_LE(result.major_ticks.size(), 15u);
}

TEST(ScaleEngine, SingleTick) {
  ScaleEngine engine;

  // Request just 1 tick
  TickResult result = engine.calculate(0.0, 100.0, 1);

  // Should have at least 1-2 ticks
  EXPECT_GE(result.major_ticks.size(), 1u);
}

// =============================================================================
// Consistency Tests
// =============================================================================

TEST(ScaleEngine, TicksEvenlySpaced) {
  ScaleEngine engine;

  TickResult result = engine.calculate(0.0, 100.0, 5);

  // Major ticks should be evenly spaced
  if (result.major_ticks.size() >= 3) {
    double expectedInterval = result.major_interval;
    for (size_t i = 1; i < result.major_ticks.size(); ++i) {
      double actualInterval = result.major_ticks[i] - result.major_ticks[i - 1];
      EXPECT_NEAR(actualInterval, expectedInterval, 1e-10)
          << "Ticks not evenly spaced at index " << i;
    }
  }
}

TEST(ScaleEngine, MajorIntervalMatchesTicks) {
  ScaleEngine engine;

  TickResult result = engine.calculate(0.0, 100.0, 5);

  if (result.major_ticks.size() >= 2) {
    double actualInterval = result.major_ticks[1] - result.major_ticks[0];
    EXPECT_NEAR(actualInterval, result.major_interval, 1e-10);
  }
}

TEST(ScaleEngine, MinorIntervalDividesMajor) {
  ScaleEngine engine;

  TickResult result = engine.calculate(0.0, 100.0, 5);

  if (result.minor_interval > 0 && result.major_interval > 0) {
    // Minor interval should divide evenly into major interval
    double ratio = result.major_interval / result.minor_interval;
    double roundedRatio = std::round(ratio);
    EXPECT_NEAR(ratio, roundedRatio, 0.01)
        << "Minor interval " << result.minor_interval
        << " doesn't divide evenly into major interval " << result.major_interval;

    // Common ratios are 2, 4, 5, or 10
    EXPECT_TRUE(roundedRatio == 2 || roundedRatio == 4 || roundedRatio == 5 || roundedRatio == 10)
        << "Unusual minor/major ratio: " << roundedRatio;
  }
}

// =============================================================================
// Real-World Scenarios
// =============================================================================

TEST(ScaleEngine, TimeSeriesRange) {
  ScaleEngine engine;

  // Typical time range: 0 to 60 seconds
  TickResult result = engine.calculate(0.0, 60.0, 6);

  // Should get nice intervals like 10 or 15 seconds
  EXPECT_TRUE(result.major_interval == 10.0 || result.major_interval == 15.0 ||
              result.major_interval == 20.0)
      << "Interval was: " << result.major_interval;
}

TEST(ScaleEngine, TemperatureRange) {
  ScaleEngine engine;

  // Temperature range: -20 to 40 degrees
  TickResult result = engine.calculate(-20.0, 40.0, 6);

  // Should include 0
  bool hasZero = false;
  for (double tick : result.major_ticks) {
    if (std::abs(tick) < 1e-10) {
      hasZero = true;
      break;
    }
  }
  EXPECT_TRUE(hasZero);
}

TEST(ScaleEngine, PercentageRange) {
  ScaleEngine engine;

  // Percentage: 0 to 100
  TickResult result = engine.calculate(0.0, 100.0, 5);

  // Should include 0 and 100 (or close)
  EXPECT_LE(result.major_ticks.front(), 0.0);
  EXPECT_GE(result.major_ticks.back(), 100.0);
}

TEST(ScaleEngine, ScientificDataRange) {
  ScaleEngine engine;

  // Scientific data with offset: 1.234e-5 to 1.567e-5
  TickResult result = engine.calculate(1.234e-5, 1.567e-5, 5);

  EXPECT_GE(result.major_ticks.size(), 4u);

  // Ticks should span the data range
  EXPECT_LE(result.major_ticks.front(), 1.234e-5);
  EXPECT_GE(result.major_ticks.back(), 1.567e-5);
}
