/**
 * @file test_scale_map.cpp
 * @brief Unit tests for ScaleMap class
 *
 * Tests cover:
 * - Basic linear transformation (data → pixel)
 * - Inverse transformation (pixel → data)
 * - Round-trip accuracy
 * - Inverted axes
 * - Extreme ranges
 * - Edge cases (zero range, negative values)
 */

#include <gtest/gtest.h>
#include <splot/scale_map.h>
#include <cmath>
#include <limits>

using namespace splot;

// =============================================================================
// Basic Transformation Tests
// =============================================================================

TEST(ScaleMap, DefaultConstruction) {
  ScaleMap map;
  // Default should have some reasonable range
  EXPECT_NE(map.dataMin(), map.dataMax());
  EXPECT_NE(map.pixelMin(), map.pixelMax());
}

TEST(ScaleMap, SetDataRange) {
  ScaleMap map;
  map.setDataRange(0.0, 100.0);
  EXPECT_DOUBLE_EQ(map.dataMin(), 0.0);
  EXPECT_DOUBLE_EQ(map.dataMax(), 100.0);
}

TEST(ScaleMap, SetPixelRange) {
  ScaleMap map;
  map.setPixelRange(0.0, 800.0);
  EXPECT_DOUBLE_EQ(map.pixelMin(), 0.0);
  EXPECT_DOUBLE_EQ(map.pixelMax(), 800.0);
}

TEST(ScaleMap, TransformDataToPixel) {
  ScaleMap map;
  map.setDataRange(0.0, 100.0);
  map.setPixelRange(0.0, 1000.0);

  // 0 data -> 0 pixel
  EXPECT_DOUBLE_EQ(map.transform(0.0), 0.0);
  // 100 data -> 1000 pixel
  EXPECT_DOUBLE_EQ(map.transform(100.0), 1000.0);
  // 50 data -> 500 pixel (midpoint)
  EXPECT_DOUBLE_EQ(map.transform(50.0), 500.0);
  // 25 data -> 250 pixel
  EXPECT_DOUBLE_EQ(map.transform(25.0), 250.0);
}

TEST(ScaleMap, InvTransformPixelToData) {
  ScaleMap map;
  map.setDataRange(0.0, 100.0);
  map.setPixelRange(0.0, 1000.0);

  // 0 pixel -> 0 data
  EXPECT_DOUBLE_EQ(map.invTransform(0.0), 0.0);
  // 1000 pixel -> 100 data
  EXPECT_DOUBLE_EQ(map.invTransform(1000.0), 100.0);
  // 500 pixel -> 50 data (midpoint)
  EXPECT_DOUBLE_EQ(map.invTransform(500.0), 50.0);
}

// =============================================================================
// Round-Trip Tests
// =============================================================================

TEST(ScaleMap, RoundTripDataToPixelToData) {
  ScaleMap map;
  map.setDataRange(-50.0, 150.0);
  map.setPixelRange(100.0, 900.0);

  // Test multiple values
  std::vector<double> test_values = { -50.0, 0.0, 50.0, 100.0, 150.0, 75.5, -25.3 };
  for (double data : test_values) {
    double pixel = map.transform(data);
    double back = map.invTransform(pixel);
    EXPECT_NEAR(back, data, 1e-10) << "Failed for data=" << data;
  }
}

TEST(ScaleMap, RoundTripPixelToDataToPixel) {
  ScaleMap map;
  map.setDataRange(-50.0, 150.0);
  map.setPixelRange(100.0, 900.0);

  std::vector<double> test_values = { 100.0, 500.0, 900.0, 300.0, 750.5 };
  for (double pixel : test_values) {
    double data = map.invTransform(pixel);
    double back = map.transform(data);
    EXPECT_NEAR(back, pixel, 1e-10) << "Failed for pixel=" << pixel;
  }
}

// =============================================================================
// Inverted Axes Tests
// =============================================================================

TEST(ScaleMap, InvertedAxis) {
  ScaleMap map;
  map.setDataRange(0.0, 100.0);
  map.setPixelRange(0.0, 1000.0);
  map.setInverted(true);

  EXPECT_TRUE(map.isInverted());

  // With inverted Y axis: 0 data -> 1000 pixel, 100 data -> 0 pixel
  EXPECT_DOUBLE_EQ(map.transform(0.0), 1000.0);
  EXPECT_DOUBLE_EQ(map.transform(100.0), 0.0);
  EXPECT_DOUBLE_EQ(map.transform(50.0), 500.0);
}

TEST(ScaleMap, InvertedAxisInvTransform) {
  ScaleMap map;
  map.setDataRange(0.0, 100.0);
  map.setPixelRange(0.0, 1000.0);
  map.setInverted(true);

  EXPECT_DOUBLE_EQ(map.invTransform(0.0), 100.0);
  EXPECT_DOUBLE_EQ(map.invTransform(1000.0), 0.0);
  EXPECT_DOUBLE_EQ(map.invTransform(500.0), 50.0);
}

TEST(ScaleMap, InvertedRoundTrip) {
  ScaleMap map;
  map.setDataRange(-100.0, 100.0);
  map.setPixelRange(0.0, 800.0);
  map.setInverted(true);

  std::vector<double> test_values = { -100.0, -50.0, 0.0, 50.0, 100.0, 33.33 };
  for (double data : test_values) {
    double pixel = map.transform(data);
    double back = map.invTransform(pixel);
    EXPECT_NEAR(back, data, 1e-10) << "Failed for data=" << data;
  }
}

// =============================================================================
// Extreme Range Tests
// =============================================================================

TEST(ScaleMap, VerySmallRange) {
  ScaleMap map;
  map.setDataRange(1e-15, 2e-15);
  map.setPixelRange(0.0, 1000.0);

  double mid = 1.5e-15;
  EXPECT_DOUBLE_EQ(map.transform(mid), 500.0);
  EXPECT_NEAR(map.invTransform(500.0), mid, 1e-25);
}

TEST(ScaleMap, VeryLargeRange) {
  ScaleMap map;
  map.setDataRange(0.0, 1e15);
  map.setPixelRange(0.0, 1000.0);

  EXPECT_DOUBLE_EQ(map.transform(5e14), 500.0);
  EXPECT_DOUBLE_EQ(map.invTransform(500.0), 5e14);
}

TEST(ScaleMap, NegativeToPositiveRange) {
  ScaleMap map;
  map.setDataRange(-1e10, 1e10);
  map.setPixelRange(0.0, 1000.0);

  EXPECT_DOUBLE_EQ(map.transform(0.0), 500.0);
  EXPECT_DOUBLE_EQ(map.transform(-1e10), 0.0);
  EXPECT_DOUBLE_EQ(map.transform(1e10), 1000.0);
}

TEST(ScaleMap, ExtremeRangeRoundTrip) {
  ScaleMap map;
  map.setDataRange(1e-15, 1e15);
  map.setPixelRange(0.0, 1000.0);

  // Test with log-distributed values
  std::vector<double> test_values = { 1e-15, 1e-10, 1e-5, 1.0, 1e5, 1e10, 1e15 };
  for (double data : test_values) {
    double pixel = map.transform(data);
    double back = map.invTransform(pixel);
    // Use relative tolerance for extreme values
    double rel_error = std::abs(back - data) / std::max(std::abs(data), 1e-20);
    EXPECT_LT(rel_error, 1e-10) << "Failed for data=" << data;
  }
}

// =============================================================================
// Edge Case Tests
// =============================================================================

TEST(ScaleMap, ZeroDataRange) {
  ScaleMap map;
  map.setDataRange(50.0, 50.0);  // Zero range
  map.setPixelRange(0.0, 1000.0);

  // Should handle gracefully - either clamp, return midpoint, or NaN
  double result = map.transform(50.0);
  // At minimum, shouldn't crash and shouldn't be wildly wrong
  EXPECT_FALSE(std::isnan(result)) << "Transform should handle zero data range";
}

TEST(ScaleMap, NegativePixelRange) {
  ScaleMap map;
  map.setDataRange(0.0, 100.0);
  map.setPixelRange(1000.0, 0.0);  // Reversed pixel range (like OpenGL Y)

  EXPECT_DOUBLE_EQ(map.transform(0.0), 1000.0);
  EXPECT_DOUBLE_EQ(map.transform(100.0), 0.0);
  EXPECT_DOUBLE_EQ(map.transform(50.0), 500.0);
}

TEST(ScaleMap, TransformOutsideRange) {
  ScaleMap map;
  map.setDataRange(0.0, 100.0);
  map.setPixelRange(0.0, 1000.0);

  // Values outside the data range should extrapolate
  EXPECT_DOUBLE_EQ(map.transform(-50.0), -500.0);
  EXPECT_DOUBLE_EQ(map.transform(150.0), 1500.0);
}

TEST(ScaleMap, InvTransformOutsideRange) {
  ScaleMap map;
  map.setDataRange(0.0, 100.0);
  map.setPixelRange(0.0, 1000.0);

  // Values outside the pixel range should extrapolate
  EXPECT_DOUBLE_EQ(map.invTransform(-500.0), -50.0);
  EXPECT_DOUBLE_EQ(map.invTransform(1500.0), 150.0);
}

// =============================================================================
// Non-Zero Offset Tests
// =============================================================================

TEST(ScaleMap, NonZeroPixelOffset) {
  ScaleMap map;
  map.setDataRange(0.0, 100.0);
  map.setPixelRange(100.0, 900.0);  // 800 pixel range starting at 100

  EXPECT_DOUBLE_EQ(map.transform(0.0), 100.0);
  EXPECT_DOUBLE_EQ(map.transform(100.0), 900.0);
  EXPECT_DOUBLE_EQ(map.transform(50.0), 500.0);
}

TEST(ScaleMap, NonZeroDataOffset) {
  ScaleMap map;
  map.setDataRange(200.0, 400.0);  // Offset data range
  map.setPixelRange(0.0, 1000.0);

  EXPECT_DOUBLE_EQ(map.transform(200.0), 0.0);
  EXPECT_DOUBLE_EQ(map.transform(400.0), 1000.0);
  EXPECT_DOUBLE_EQ(map.transform(300.0), 500.0);
}

// =============================================================================
// Convenience Methods Tests
// =============================================================================

TEST(ScaleMap, DataRangeSize) {
  ScaleMap map;
  map.setDataRange(-50.0, 150.0);
  EXPECT_DOUBLE_EQ(map.dataRange(), 200.0);
}

TEST(ScaleMap, PixelRangeSize) {
  ScaleMap map;
  map.setPixelRange(100.0, 900.0);
  EXPECT_DOUBLE_EQ(map.pixelRange(), 800.0);
}

TEST(ScaleMap, Scale) {
  ScaleMap map;
  map.setDataRange(0.0, 100.0);
  map.setPixelRange(0.0, 1000.0);
  // Scale = pixel_range / data_range = 10
  EXPECT_DOUBLE_EQ(map.scale(), 10.0);
}

// =============================================================================
// Bounds Setting Tests
// =============================================================================

TEST(ScaleMap, SetBoundsSimultaneously) {
  ScaleMap map;
  map.setRanges(0.0, 100.0, 0.0, 800.0);

  EXPECT_DOUBLE_EQ(map.dataMin(), 0.0);
  EXPECT_DOUBLE_EQ(map.dataMax(), 100.0);
  EXPECT_DOUBLE_EQ(map.pixelMin(), 0.0);
  EXPECT_DOUBLE_EQ(map.pixelMax(), 800.0);
}
