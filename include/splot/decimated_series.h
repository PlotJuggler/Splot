/**
 * @file decimated_series.h
 * @brief DecimatedSeries - efficient time series storage with Min-Max decimation
 *
 * Wraps MinMaxTree to provide efficient range queries for rendering.
 * Given a pixel count and x range, returns vertical line segments
 * representing the min-max envelope of the data.
 */

#ifndef SPLOT_DECIMATED_SERIES_H
#define SPLOT_DECIMATED_SERIES_H

#include <splot/minmax_tree.h>
#include <splot/m4_tree.h>
#include <vector>
#include <memory>
#include <cstddef>

namespace splot {

/**
 * @brief A vertical line segment for rendering decimated data
 *
 * Represents the min-max envelope for a pixel column.
 */
struct VerticalLine {
  float x;      // X position (center of pixel column)
  float y_min;  // Minimum Y value in this column
  float y_max;  // Maximum Y value in this column
};

/**
 * @brief M4 line segment for error-free decimated rendering
 *
 * M4 algorithm stores 4 values per pixel column (first, min, max, last)
 * instead of 2 (min, max), eliminating false pixel artifacts.
 *
 * Research basis: Jugel et al., 2014 VLDB - M4 produces 0 false pixels
 * vs ~30 for min-max only.
 */
struct M4Line {
  float x_first;  // X coordinate of first point in pixel column
  float x_last;   // X coordinate of last point in pixel column
  float first;    // First Y value entering this column
  float min;      // Minimum Y value in this column
  float max;      // Maximum Y value in this column
  float last;     // Last Y value exiting this column
};

/**
 * @brief Time series data with optional Min-Max decimation
 *
 * Stores (x, y) pairs. By default, only raw data is stored (8N bytes).
 * Call setDecimationEnabled(true) to build the Min-Max tree for O(log n)
 * range queries (adds 16N bytes).
 *
 * Usage:
 *   DecimatedSeries series;
 *   series.setData(xValues, yValues, count);
 *   series.setDecimationEnabled(true);  // Optional: build tree for fast queries
 *   auto lines = series.getVerticalLines(pixelCount, xMin, xMax);
 */
class DecimatedSeries {
public:
  /**
   * @brief Construct empty series
   * @param initial_capacity Optional initial capacity hint
   */
  explicit DecimatedSeries(size_t initial_capacity = 256);

  /**
   * @brief Set data from arrays (replaces existing data)
   * @param x Array of X values (must be monotonically increasing)
   * @param y Array of Y values
   * @param count Number of points
   */
  void setData(const float* x, const float* y, size_t count);

  /**
   * @brief Append a single point (for streaming data)
   * @param x X value (must be >= last X value)
   * @param y Y value
   */
  void append(float x, float y);

  /**
   * @brief Append multiple points efficiently
   * @param x Array of X values
   * @param y Array of Y values
   * @param count Number of points
   */
  void appendBatch(const float* x, const float* y, size_t count);

  /**
   * @brief Clear all data
   */
  void clear();

  /**
   * @brief Get number of data points
   */
  [[nodiscard]] size_t size() const;

  /**
   * @brief Get capacity
   */
  [[nodiscard]] size_t capacity() const;

  /**
   * @brief Get minimum X value
   */
  [[nodiscard]] float xMin() const;

  /**
   * @brief Get maximum X value
   */
  [[nodiscard]] float xMax() const;

  /**
   * @brief Get minimum Y value over entire series
   */
  [[nodiscard]] float yMin() const;

  /**
   * @brief Get maximum Y value over entire series
   */
  [[nodiscard]] float yMax() const;

  /**
   * @brief Get vertical lines for rendering (main decimation method)
   *
   * @param pixel_count Number of pixels (vertical lines) to generate
   * @param x_min Left edge of visible range
   * @param x_max Right edge of visible range
   * @return Vector of vertical line segments
   */
  [[nodiscard]] std::vector<VerticalLine> getVerticalLines(size_t pixel_count, float x_min,
                                                           float x_max) const;

  /**
   * @brief Get M4 lines for error-free rendering
   *
   * M4 stores 4 values per pixel column (first, min, max, last) instead of 2,
   * eliminating false pixel artifacts. Requires M4 mode to be enabled.
   *
   * @param pixel_count Number of pixels (M4 lines) to generate
   * @param x_min Left edge of visible range
   * @param x_max Right edge of visible range
   * @return Vector of M4 line segments
   */
  [[nodiscard]] std::vector<M4Line> getM4Lines(size_t pixel_count, float x_min,
                                                float x_max) const;

  /**
   * @brief Find the index of the first point with x >= target_x
   * @param target_x X value to search for
   * @return Index, or size() if all points have x < target_x
   */
  [[nodiscard]] size_t findIndexForX(float target_x) const;

  // =========================================================================
  // Decimation Control
  // =========================================================================

  /**
   * @brief Enable or disable decimation (Min-Max tree)
   *
   * When enabled, builds the Min-Max tree for O(log n) queries.
   * When disabled, destroys the tree to save memory.
   *
   * @param enabled true to build tree, false to destroy it
   */
  void setDecimationEnabled(bool enabled);

  /**
   * @brief Check if decimation is currently enabled
   */
  [[nodiscard]] bool isDecimationEnabled() const;

  /**
   * @brief Enable or disable M4 mode (4 values per pixel: first, min, max, last)
   *
   * M4 provides error-free visualization but uses 2x memory of min-max.
   * When enabled, builds the M4 tree alongside or instead of min-max tree.
   *
   * @param enabled true to build M4 tree, false to destroy it
   */
  void setM4Enabled(bool enabled);

  /**
   * @brief Check if M4 mode is currently enabled
   */
  [[nodiscard]] bool isM4Enabled() const;

  // =========================================================================
  // Raw Data Access
  // =========================================================================

  /**
   * @brief Get X value at index
   * @param index Data point index (0 to size-1)
   */
  [[nodiscard]] float getX(size_t index) const;

  /**
   * @brief Get Y value at index
   * @param index Data point index (0 to size-1)
   */
  [[nodiscard]] float getY(size_t index) const;

private:
  std::vector<float> xValues_;         // X values (always stored)
  std::vector<float> yValues_;         // Y values (always stored)
  std::unique_ptr<MinMaxTree> yTree_;  // Min-max tree (optional, built on demand)
  std::unique_ptr<M4Tree> m4Tree_;     // M4 tree (optional, built on demand)
  bool decimationEnabled_ = false;
  bool m4Enabled_ = false;

  /**
   * @brief Binary search for index of first x >= target
   */
  [[nodiscard]] size_t lowerBoundIndex(float target) const;

  /**
   * @brief Binary search for index of first x > target
   */
  [[nodiscard]] size_t upperBoundIndex(float target) const;
};

}  // namespace splot

#endif  // SPLOT_DECIMATED_SERIES_H
