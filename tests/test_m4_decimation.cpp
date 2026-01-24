/**
 * @file test_m4_decimation.cpp
 * @brief Unit tests for on-the-fly M4 decimation
 */

#include <gtest/gtest.h>
#include <splot/m4_decimation.h>

#include <cmath>
#include <vector>

using namespace splot;

// =============================================================================
// Basic Functionality
// =============================================================================

TEST(M4Decimation, BasicCorrectness) {
  // 10 points, monotonic X, request 2 pixel columns
  // Points: (0,1), (1,5), (2,3), (3,7), (4,2), (5,8), (6,4), (7,6), (8,0), (9,9)
  std::vector<float> x = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };
  std::vector<float> y = { 1, 5, 3, 7, 2, 8, 4, 6, 0, 9 };

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 2, RangeF(0.0F, 9.0F));

  // With 2 pixel columns over range [0,9], scale = 2/9 ≈ 0.222
  // Using rounding (Qwt-style):
  //   x=0,1,2 -> pixel 0 (lround < 0.5)
  //   x=3..9  -> pixel 1 (lround >= 0.5, clamped to max_pixel=1)
  // Column 0: indices 0-2, y={1,5,3}
  //   first=1, min=1, max=5, last=3
  // Column 1: indices 3-9, y={7,2,8,4,6,0,9}
  //   first=7, min=0, max=9, last=9
  ASSERT_EQ(lines.size(), 2U);

  EXPECT_FLOAT_EQ(lines[0].first, 1.0F);
  EXPECT_FLOAT_EQ(lines[0].min, 1.0F);
  EXPECT_FLOAT_EQ(lines[0].max, 5.0F);
  EXPECT_FLOAT_EQ(lines[0].last, 3.0F);
  EXPECT_FLOAT_EQ(lines[0].x_first, 0.0F);
  EXPECT_FLOAT_EQ(lines[0].x_last, 2.0F);

  EXPECT_FLOAT_EQ(lines[1].first, 7.0F);
  EXPECT_FLOAT_EQ(lines[1].min, 0.0F);
  EXPECT_FLOAT_EQ(lines[1].max, 9.0F);
  EXPECT_FLOAT_EQ(lines[1].last, 9.0F);
  EXPECT_FLOAT_EQ(lines[1].x_first, 3.0F);
  EXPECT_FLOAT_EQ(lines[1].x_last, 9.0F);
}

TEST(M4Decimation, SinglePixelColumn) {
  std::vector<float> x = { 0, 1, 2, 3, 4 };
  std::vector<float> y = { 10, 20, 5, 30, 15 };

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 1, RangeF(0.0F, 4.0F));

  // All points in one column
  ASSERT_EQ(lines.size(), 1U);
  EXPECT_FLOAT_EQ(lines[0].first, 10.0F);
  EXPECT_FLOAT_EQ(lines[0].min, 5.0F);
  EXPECT_FLOAT_EQ(lines[0].max, 30.0F);
  EXPECT_FLOAT_EQ(lines[0].last, 15.0F);
}

// =============================================================================
// Edge Cases
// =============================================================================

TEST(M4Decimation, EmptyData) {
  auto lines = computeM4Lines(nullptr, nullptr, 0, 100, RangeF(0.0F, 10.0F));
  EXPECT_TRUE(lines.empty());
}

TEST(M4Decimation, ZeroPixelCount) {
  std::vector<float> x = { 0, 1, 2 };
  std::vector<float> y = { 1, 2, 3 };

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 0, RangeF(0.0F, 2.0F));
  EXPECT_TRUE(lines.empty());
}

TEST(M4Decimation, TooFewPointsPerPixel) {
  // 100 points, 1000 pixels -> < 2 points per pixel -> returns empty
  std::vector<float> x(100), y(100);
  for (size_t i = 0; i < 100; ++i) {
    x[i] = static_cast<float>(i);
    y[i] = static_cast<float>(i);
  }

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 1000, RangeF(0.0F, 99.0F));
  EXPECT_TRUE(lines.empty());
}

TEST(M4Decimation, ExactlyTwoPointsPerPixel) {
  // 2000 points, 1000 pixels -> exactly 2 points per pixel (threshold)
  std::vector<float> x(2000), y(2000);
  for (size_t i = 0; i < 2000; ++i) {
    x[i] = static_cast<float>(i);
    y[i] = std::sin(static_cast<float>(i) * 0.01F);
  }

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 1000, RangeF(0.0F, 1999.0F));
  EXPECT_FALSE(lines.empty());
  EXPECT_LE(lines.size(), 1000U);
}

TEST(M4Decimation, RangeCompletelyOutsideData) {
  std::vector<float> x = { 0, 1, 2, 3, 4 };
  std::vector<float> y = { 1, 2, 3, 4, 5 };

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 10, RangeF(100.0F, 200.0F));
  EXPECT_TRUE(lines.empty());
}

TEST(M4Decimation, RangePartiallyOverlapsData) {
  std::vector<float> x = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };
  std::vector<float> y = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };

  // Range [5, 15] overlaps data [0, 9] at [5, 9]
  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 2, RangeF(5.0F, 15.0F));
  // 5 visible points, 2 pixel columns, >= 2 pts/pixel threshold met
  EXPECT_FALSE(lines.empty());
}

TEST(M4Decimation, InvalidRange) {
  std::vector<float> x = { 0, 1, 2, 3 };
  std::vector<float> y = { 1, 2, 3, 4 };

  // min > max
  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 10, RangeF(10.0F, 5.0F));
  EXPECT_TRUE(lines.empty());
}

// =============================================================================
// Data Quality
// =============================================================================

TEST(M4Decimation, PreservesExtremes) {
  // Verify M4 captures the actual min and max of the data
  std::vector<float> x(10000), y(10000);
  for (size_t i = 0; i < 10000; ++i) {
    x[i] = static_cast<float>(i);
    y[i] = std::sin(static_cast<float>(i) * 0.01F);
  }

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 100, RangeF(0.0F, 9999.0F));
  ASSERT_FALSE(lines.empty());

  // Find global min/max from M4 output
  float global_min = lines[0].min;
  float global_max = lines[0].max;
  for (const auto& line : lines) {
    if (line.min < global_min) {
      global_min = line.min;
    }
    if (line.max > global_max) {
      global_max = line.max;
    }
  }

  // Should capture the full sine range [-1, 1] approximately
  EXPECT_LE(global_min, -0.99F);
  EXPECT_GE(global_max, 0.99F);
}

TEST(M4Decimation, FirstLastConnectivity) {
  // Verify that consecutive M4 lines have compatible first/last values
  // for connecting between columns
  std::vector<float> x(1000), y(1000);
  for (size_t i = 0; i < 1000; ++i) {
    x[i] = static_cast<float>(i);
    y[i] = static_cast<float>(i) * 0.1F;  // Linear data
  }

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 10, RangeF(0.0F, 999.0F));
  ASSERT_GT(lines.size(), 1U);

  // For linear data, last of column N should be close to first of column N+1
  for (size_t i = 0; i + 1 < lines.size(); ++i) {
    // The gap between consecutive columns should be small for linear data
    float gap = std::abs(lines[i].last - lines[i + 1].first);
    // With 100 points per column and linear data going 0.1 per point,
    // max gap is about 0.1 * (points between last of col N and first of col N+1)
    EXPECT_LT(gap, 20.0F) << "Gap too large between columns " << i << " and " << i + 1;
  }
}

TEST(M4Decimation, ConstantData) {
  // All Y values are the same
  std::vector<float> x(1000), y(1000, 42.0F);
  for (size_t i = 0; i < 1000; ++i) {
    x[i] = static_cast<float>(i);
  }

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 10, RangeF(0.0F, 999.0F));
  ASSERT_FALSE(lines.empty());

  for (const auto& line : lines) {
    EXPECT_FLOAT_EQ(line.first, 42.0F);
    EXPECT_FLOAT_EQ(line.min, 42.0F);
    EXPECT_FLOAT_EQ(line.max, 42.0F);
    EXPECT_FLOAT_EQ(line.last, 42.0F);
  }
}

TEST(M4Decimation, XCoordinatesMonotonic) {
  // Verify output x_first values are monotonically increasing
  std::vector<float> x(10000), y(10000);
  for (size_t i = 0; i < 10000; ++i) {
    x[i] = static_cast<float>(i) * 0.5F;
    y[i] = std::sin(static_cast<float>(i) * 0.02F);
  }

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 100, RangeF(0.0F, 4999.0F));
  ASSERT_GT(lines.size(), 1U);

  for (size_t i = 1; i < lines.size(); ++i) {
    EXPECT_GT(lines[i].x_first, lines[i - 1].x_first) << "x_first not monotonic at index " << i;
  }
}

TEST(M4Decimation, XLastGreaterOrEqualXFirst) {
  // x_last should always be >= x_first within each column
  std::vector<float> x(5000), y(5000);
  for (size_t i = 0; i < 5000; ++i) {
    x[i] = static_cast<float>(i);
    y[i] = std::sin(static_cast<float>(i) * 0.05F);
  }

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 50, RangeF(0.0F, 4999.0F));
  ASSERT_FALSE(lines.empty());

  for (size_t i = 0; i < lines.size(); ++i) {
    EXPECT_GE(lines[i].x_last, lines[i].x_first) << "x_last < x_first at column " << i;
  }
}

TEST(M4Decimation, MinMaxBounds) {
  // first and last should always be between min and max
  std::vector<float> x(5000), y(5000);
  for (size_t i = 0; i < 5000; ++i) {
    x[i] = static_cast<float>(i);
    y[i] = std::sin(static_cast<float>(i) * 0.03F) * 10.0F;
  }

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 50, RangeF(0.0F, 4999.0F));
  ASSERT_FALSE(lines.empty());

  for (size_t i = 0; i < lines.size(); ++i) {
    EXPECT_LE(lines[i].min, lines[i].first) << "min > first at column " << i;
    EXPECT_LE(lines[i].min, lines[i].last) << "min > last at column " << i;
    EXPECT_GE(lines[i].max, lines[i].first) << "max < first at column " << i;
    EXPECT_GE(lines[i].max, lines[i].last) << "max < last at column " << i;
    EXPECT_LE(lines[i].min, lines[i].max) << "min > max at column " << i;
  }
}

// =============================================================================
// Robustness: Non-Monotonic Data
// =============================================================================

TEST(M4Decimation, NonMonotonicDataReturnsEmpty) {
  // Non-monotonic X data: binary search precondition is violated
  // Function must return empty (safe fallback) rather than produce garbage
  std::vector<float> x = { 0, 5, 2, 8, 1, 9, 3, 7, 4, 6 };
  std::vector<float> y = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 2, RangeF(0.0F, 9.0F));
  EXPECT_TRUE(lines.empty()) << "Non-monotonic data must return empty (safe fallback)";
}

TEST(M4Decimation, ReverseOrderDataReturnsEmpty) {
  // Completely reversed X data
  std::vector<float> x = { 9, 8, 7, 6, 5, 4, 3, 2, 1, 0 };
  std::vector<float> y = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 2, RangeF(0.0F, 9.0F));
  EXPECT_TRUE(lines.empty()) << "Reverse-ordered data must return empty";
}

TEST(M4Decimation, AlmostMonotonicWithOneViolation) {
  // One violation in the middle
  std::vector<float> x(1000);
  std::vector<float> y(1000);
  for (size_t i = 0; i < 1000; ++i) {
    x[i] = static_cast<float>(i);
    y[i] = static_cast<float>(i);
  }
  // Single violation
  x[500] = 400.0F;

  auto lines = computeM4Lines(x.data(), y.data(), x.size(), 10, RangeF(0.0F, 999.0F));
  EXPECT_TRUE(lines.empty()) << "Data with monotonicity violation must return empty";
}
