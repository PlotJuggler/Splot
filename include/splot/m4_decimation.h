/**
 * @file m4_decimation.h
 * @brief On-the-fly M4 decimation for time series rendering
 *
 * M4 decimation computes 4 values per pixel column (first, min, max, last)
 * via a single linear sweep. Zero extra memory, O(visible_points) per query.
 *
 * Research basis: Jugel et al., 2014 VLDB - M4 produces 0 false pixels.
 */

#pragma once

#include <splot/range.h>
#include <cstddef>
#include <vector>

namespace splot {

/**
 * @brief M4 line segment for error-free decimated rendering
 *
 * Stores 4 Y values per pixel column (first, min, max, last) plus
 * the X coordinates of the first and last data points in that column.
 */
struct M4Line {
  float x_first;  // X coordinate of first point in pixel column
  float x_last;   // X coordinate of last point in pixel column
  float x_min;    // X coordinate where minimum Y occurred
  float x_max;    // X coordinate where maximum Y occurred
  float first;    // First Y value entering this column
  float min;      // Minimum Y value in this column
  float max;      // Maximum Y value in this column
  float last;     // Last Y value exiting this column
};

/**
 * @brief Compute M4 decimation on-the-fly from sorted float arrays
 *
 * Performs a single linear sweep over the visible portion of the data,
 * computing first/min/max/last for each pixel column. Returns empty if
 * visible points do not exceed pixel count (no decimation benefit).
 *
 * @param x Sorted X values (monotonically increasing)
 * @param y Corresponding Y values
 * @param count Number of data points
 * @param pixel_count Number of pixel columns to generate
 * @param x_range Visible X range
 * @return Vector of M4 line segments (empty if no decimation benefit)
 */
[[nodiscard]] std::vector<M4Line> computeM4Lines(const float* x, const float* y, size_t count,
                                                 size_t pixel_count, RangeF x_range);

}  // namespace splot
