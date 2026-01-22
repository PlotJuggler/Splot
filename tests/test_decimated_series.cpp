/**
 * @file test_decimated_series.cpp
 * @brief Unit tests for DecimatedSeries wrapper
 *
 * DecimatedSeries combines MinMaxTree with X values to provide
 * efficient decimation for rendering.
 */

#include <gtest/gtest.h>
#include <splot/decimated_series.h>
#include <cmath>
#include <vector>

using namespace splot;

// =============================================================================
// Construction Tests
// =============================================================================

TEST(DecimatedSeries, DefaultConstruction) {
  DecimatedSeries series;
  EXPECT_EQ(series.size(), 0u);
}

TEST(DecimatedSeries, ConstructWithCapacity) {
  DecimatedSeries series(1000);
  EXPECT_EQ(series.size(), 0u);
  EXPECT_GE(series.capacity(), 1000u);
}

// =============================================================================
// Data Setting Tests
// =============================================================================

TEST(DecimatedSeries, SetDataFromArrays) {
  DecimatedSeries series;
  std::vector<float> x = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f };
  std::vector<float> y = { 1.0f, 2.0f, 3.0f, 2.0f, 1.0f };

  series.setData(x.data(), y.data(), x.size());

  EXPECT_EQ(series.size(), 5u);
}

TEST(DecimatedSeries, SetDataClearsOldData) {
  DecimatedSeries series;
  std::vector<float> x1 = { 0.0f, 1.0f, 2.0f };
  std::vector<float> y1 = { 1.0f, 2.0f, 3.0f };
  series.setData(x1.data(), y1.data(), x1.size());

  std::vector<float> x2 = { 0.0f, 1.0f };
  std::vector<float> y2 = { 5.0f, 6.0f };
  series.setData(x2.data(), y2.data(), x2.size());

  EXPECT_EQ(series.size(), 2u);
}

TEST(DecimatedSeries, XRange) {
  DecimatedSeries series;
  std::vector<float> x = { 1.0f, 2.0f, 3.0f, 4.0f, 5.0f };
  std::vector<float> y = { 10.0f, 20.0f, 30.0f, 20.0f, 10.0f };
  series.setData(x.data(), y.data(), x.size());

  EXPECT_FLOAT_EQ(series.xMin(), 1.0f);
  EXPECT_FLOAT_EQ(series.xMax(), 5.0f);
}

TEST(DecimatedSeries, YRange) {
  DecimatedSeries series;
  std::vector<float> x = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f };
  std::vector<float> y = { 10.0f, 20.0f, 5.0f, 30.0f, 15.0f };
  series.setData(x.data(), y.data(), x.size());

  EXPECT_FLOAT_EQ(series.yMin(), 5.0f);
  EXPECT_FLOAT_EQ(series.yMax(), 30.0f);
}

// =============================================================================
// Append Tests
// =============================================================================

TEST(DecimatedSeries, AppendSinglePoint) {
  DecimatedSeries series;
  series.append(1.0f, 10.0f);

  EXPECT_EQ(series.size(), 1u);
  EXPECT_FLOAT_EQ(series.xMin(), 1.0f);
  EXPECT_FLOAT_EQ(series.xMax(), 1.0f);
}

TEST(DecimatedSeries, AppendMultiplePoints) {
  DecimatedSeries series;
  series.append(0.0f, 5.0f);
  series.append(1.0f, 10.0f);
  series.append(2.0f, 3.0f);

  EXPECT_EQ(series.size(), 3u);
  EXPECT_FLOAT_EQ(series.xMin(), 0.0f);
  EXPECT_FLOAT_EQ(series.xMax(), 2.0f);
  EXPECT_FLOAT_EQ(series.yMin(), 3.0f);
  EXPECT_FLOAT_EQ(series.yMax(), 10.0f);
}

TEST(DecimatedSeries, AppendBatch) {
  DecimatedSeries series;
  std::vector<float> x = { 0.0f, 1.0f, 2.0f };
  std::vector<float> y = { 5.0f, 10.0f, 7.0f };

  series.appendBatch(x.data(), y.data(), x.size());

  EXPECT_EQ(series.size(), 3u);
  EXPECT_FLOAT_EQ(series.xMax(), 2.0f);
}

// =============================================================================
// Vertical Lines (Decimation) Tests
// =============================================================================

TEST(DecimatedSeries, GetVerticalLinesEmptySeries) {
  DecimatedSeries series;
  auto lines = series.getVerticalLines(100, splot::RangeF(0.0f, 10.0f));

  EXPECT_TRUE(lines.empty());
}

TEST(DecimatedSeries, GetVerticalLinesNarrowRange) {
  DecimatedSeries series;
  // Create data spanning x = [0, 10]
  std::vector<float> x, y;
  for (int i = 0; i <= 100; ++i) {
    x.push_back(static_cast<float>(i) * 0.1f);  // 0.0 to 10.0
    y.push_back(std::sin(static_cast<float>(i) * 0.1f));
  }
  series.setData(x.data(), y.data(), x.size());

  // Query only part of the range
  auto lines = series.getVerticalLines(10, splot::RangeF(2.0f, 4.0f));

  // Should get approximately 10 vertical lines for the visible range
  EXPECT_GE(lines.size(), 1u);
  EXPECT_LE(lines.size(), 20u);

  // Check that all returned lines are within the queried x range
  for (const auto& line : lines) {
    EXPECT_GE(line.x, 2.0f - 0.2f);  // Small tolerance
    EXPECT_LE(line.x, 4.0f + 0.2f);
  }
}

TEST(DecimatedSeries, GetVerticalLinesFullRange) {
  DecimatedSeries series;
  std::vector<float> x = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f };
  std::vector<float> y = { 1.0f, 5.0f, 2.0f, 8.0f, 3.0f };
  series.setData(x.data(), y.data(), x.size());

  // Request 5 pixels, one per data point
  auto lines = series.getVerticalLines(5, splot::RangeF(0.0f, 4.0f));

  // Should get vertical lines, each containing min/max for its pixel
  EXPECT_FALSE(lines.empty());
}

TEST(DecimatedSeries, GetVerticalLinesDecimatesLargeDataset) {
  DecimatedSeries series;
  const size_t dataSize = 100000;
  std::vector<float> x(dataSize), y(dataSize);

  for (size_t i = 0; i < dataSize; ++i) {
    x[i] = static_cast<float>(i);
    y[i] = std::sin(static_cast<float>(i) * 0.001f) * 100.0f;
  }
  series.setData(x.data(), y.data(), dataSize);

  // Request 1000 pixels for 100000 points - should decimate heavily
  auto lines = series.getVerticalLines(1000, splot::RangeF(0.0f, static_cast<float>(dataSize - 1)));

  // Should get roughly 1000 lines (one per pixel)
  EXPECT_GE(lines.size(), 500u);
  EXPECT_LE(lines.size(), 1500u);

  // Verify min/max makes sense
  float global_min = std::numeric_limits<float>::infinity();
  float global_max = -std::numeric_limits<float>::infinity();
  for (const auto& line : lines) {
    global_min = std::min(global_min, line.y_min);
    global_max = std::max(global_max, line.y_max);
    EXPECT_LE(line.y_min, line.y_max);
  }
  EXPECT_LT(global_min, 0.0F);  // sin should go negative
  EXPECT_GT(global_max, 0.0F);  // sin should go positive
}

TEST(DecimatedSeries, GetVerticalLinesSinglePoint) {
  DecimatedSeries series;
  series.append(5.0f, 10.0f);

  auto lines = series.getVerticalLines(100, splot::RangeF(0.0f, 10.0f));

  // Should get at least one line for the single point
  EXPECT_GE(lines.size(), 1u);
}

TEST(DecimatedSeries, GetVerticalLinesZeroPixels) {
  DecimatedSeries series;
  std::vector<float> x = { 0.0f, 1.0f, 2.0f };
  std::vector<float> y = { 1.0f, 2.0f, 3.0f };
  series.setData(x.data(), y.data(), x.size());

  auto lines = series.getVerticalLines(0, splot::RangeF(0.0f, 2.0f));

  EXPECT_TRUE(lines.empty());
}

TEST(DecimatedSeries, GetVerticalLinesRangeOutsideData) {
  DecimatedSeries series;
  std::vector<float> x = { 0.0f, 1.0f, 2.0f };
  std::vector<float> y = { 1.0f, 2.0f, 3.0f };
  series.setData(x.data(), y.data(), x.size());

  // Query a range completely outside the data
  auto lines = series.getVerticalLines(100, splot::RangeF(10.0f, 20.0f));

  EXPECT_TRUE(lines.empty());
}

// =============================================================================
// Clear Tests
// =============================================================================

TEST(DecimatedSeries, Clear) {
  DecimatedSeries series;
  std::vector<float> x = { 0.0f, 1.0f, 2.0f };
  std::vector<float> y = { 1.0f, 2.0f, 3.0f };
  series.setData(x.data(), y.data(), x.size());

  series.clear();

  EXPECT_EQ(series.size(), 0u);
}

// =============================================================================
// Index Lookup Tests
// =============================================================================

TEST(DecimatedSeries, FindIndexForX) {
  DecimatedSeries series;
  std::vector<float> x = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f };
  std::vector<float> y = { 1.0f, 2.0f, 3.0f, 4.0f, 5.0f };
  series.setData(x.data(), y.data(), x.size());

  // Exact matches
  EXPECT_EQ(series.findIndexForX(0.0f), 0u);
  EXPECT_EQ(series.findIndexForX(2.0f), 2u);
  EXPECT_EQ(series.findIndexForX(4.0f), 4u);

  // Interpolated (returns lower bound index)
  EXPECT_EQ(series.findIndexForX(0.5f), 0u);
  EXPECT_EQ(series.findIndexForX(1.5f), 1u);
}

// =============================================================================
// Streaming Performance Test
// =============================================================================

TEST(DecimatedSeries, StreamingAppendPerformance) {
  DecimatedSeries series;

  // Simulate streaming: append 10000 points one at a time
  for (int i = 0; i < 10000; ++i) {
    series.append(static_cast<float>(i), std::sin(static_cast<float>(i) * 0.01f));
  }

  EXPECT_EQ(series.size(), 10000u);

  // Verify decimation still works
  series.setDecimationEnabled(true);
  auto lines = series.getVerticalLines(100, splot::RangeF(0.0f, 9999.0f));
  EXPECT_GE(lines.size(), 50u);
  EXPECT_LE(lines.size(), 200u);
}

// =============================================================================
// Explicit Decimation Mode Tests
// =============================================================================

TEST(DecimatedSeries, DecimationDisabledByDefault) {
  DecimatedSeries series;
  EXPECT_FALSE(series.isDecimationEnabled());
}

TEST(DecimatedSeries, EnableDecimation) {
  DecimatedSeries series;
  std::vector<float> x = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f };
  std::vector<float> y = { 1.0f, 5.0f, 2.0f, 8.0f, 3.0f };
  series.setData(x.data(), y.data(), x.size());

  series.setDecimationEnabled(true);
  EXPECT_TRUE(series.isDecimationEnabled());

  // Y range should still work via tree
  EXPECT_FLOAT_EQ(series.yMin(), 1.0f);
  EXPECT_FLOAT_EQ(series.yMax(), 8.0f);
}

TEST(DecimatedSeries, DisableDecimation) {
  DecimatedSeries series;
  std::vector<float> x = { 0.0f, 1.0f, 2.0f };
  std::vector<float> y = { 1.0f, 5.0f, 3.0f };
  series.setData(x.data(), y.data(), x.size());

  series.setDecimationEnabled(true);
  EXPECT_TRUE(series.isDecimationEnabled());

  series.setDecimationEnabled(false);
  EXPECT_FALSE(series.isDecimationEnabled());

  // Y range should still work via linear scan
  EXPECT_FLOAT_EQ(series.yMin(), 1.0f);
  EXPECT_FLOAT_EQ(series.yMax(), 5.0f);
}

TEST(DecimatedSeries, RawDataAccessX) {
  DecimatedSeries series;
  std::vector<float> x = { 1.0f, 2.0f, 3.0f };
  std::vector<float> y = { 10.0f, 20.0f, 30.0f };
  series.setData(x.data(), y.data(), x.size());

  EXPECT_FLOAT_EQ(series.getX(0), 1.0f);
  EXPECT_FLOAT_EQ(series.getX(1), 2.0f);
  EXPECT_FLOAT_EQ(series.getX(2), 3.0f);
}

TEST(DecimatedSeries, RawDataAccessY) {
  DecimatedSeries series;
  std::vector<float> x = { 1.0f, 2.0f, 3.0f };
  std::vector<float> y = { 10.0f, 20.0f, 30.0f };
  series.setData(x.data(), y.data(), x.size());

  EXPECT_FLOAT_EQ(series.getY(0), 10.0f);
  EXPECT_FLOAT_EQ(series.getY(1), 20.0f);
  EXPECT_FLOAT_EQ(series.getY(2), 30.0f);
}

TEST(DecimatedSeries, GetVerticalLinesWithoutDecimation) {
  DecimatedSeries series;
  std::vector<float> x = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f };
  std::vector<float> y = { 1.0f, 5.0f, 2.0f, 8.0f, 3.0f };
  series.setData(x.data(), y.data(), x.size());

  // Decimation disabled - should still work (linear scan fallback)
  EXPECT_FALSE(series.isDecimationEnabled());
  auto lines = series.getVerticalLines(5, splot::RangeF(0.0f, 4.0f));

  // Should still return valid vertical lines
  EXPECT_FALSE(lines.empty());
}

TEST(DecimatedSeries, YRangeWithoutDecimation) {
  DecimatedSeries series;
  std::vector<float> x = { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f };
  std::vector<float> y = { 10.0f, 20.0f, 5.0f, 30.0f, 15.0f };
  series.setData(x.data(), y.data(), x.size());

  // Decimation disabled - yMin/yMax should use linear scan
  EXPECT_FALSE(series.isDecimationEnabled());
  EXPECT_FLOAT_EQ(series.yMin(), 5.0f);
  EXPECT_FLOAT_EQ(series.yMax(), 30.0f);
}

TEST(DecimatedSeries, AppendRebuildsTreeIfEnabled) {
  DecimatedSeries series;
  series.setDecimationEnabled(true);

  series.append(0.0f, 5.0f);
  series.append(1.0f, 10.0f);
  series.append(2.0f, 3.0f);

  // Tree should have been updated with appends
  EXPECT_FLOAT_EQ(series.yMin(), 3.0f);
  EXPECT_FLOAT_EQ(series.yMax(), 10.0f);
}

TEST(DecimatedSeries, SetDataRebuildsTreeIfEnabled) {
  DecimatedSeries series;
  series.setDecimationEnabled(true);

  std::vector<float> x = { 0.0f, 1.0f, 2.0f };
  std::vector<float> y = { 5.0f, 15.0f, 10.0f };
  series.setData(x.data(), y.data(), x.size());

  EXPECT_FLOAT_EQ(series.yMin(), 5.0f);
  EXPECT_FLOAT_EQ(series.yMax(), 15.0f);
}

TEST(DecimatedSeries, EnableDecimationOnExistingData) {
  DecimatedSeries series;
  std::vector<float> x = { 0.0f, 1.0f, 2.0f, 3.0f };
  std::vector<float> y = { 5.0f, 15.0f, 10.0f, 20.0f };
  series.setData(x.data(), y.data(), x.size());

  // Data exists but no tree yet
  EXPECT_FALSE(series.isDecimationEnabled());

  // Enable decimation - should build tree from existing data
  series.setDecimationEnabled(true);
  EXPECT_TRUE(series.isDecimationEnabled());

  // Verify tree was built correctly
  EXPECT_FLOAT_EQ(series.yMin(), 5.0f);
  EXPECT_FLOAT_EQ(series.yMax(), 20.0f);
}
