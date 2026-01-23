/**
 * @file m4_decimation.cpp
 * @brief On-the-fly M4 decimation implementation
 */

#include <splot/m4_decimation.h>
#include <algorithm>
#include <limits>

namespace splot {

std::vector<M4Line> computeM4Lines(const float* x, const float* y, size_t count, size_t pixel_count,
                                   RangeF x_range) {
  std::vector<M4Line> result;

  if (pixel_count == 0 || count == 0 || !x_range.isValid()) {
    return result;
  }

  // Check if range is completely outside data
  RangeF data_range(x[0], x[count - 1]);
  if (!x_range.overlaps(data_range)) {
    return result;
  }

  // Clamp range to actual data
  RangeF actual_range = x_range.intersection(data_range);
  float actual_x_min = actual_range.min;
  float actual_x_max = actual_range.max;

  if (actual_x_min > actual_x_max) {
    return result;
  }

  // Find index range via binary search
  size_t start_idx = static_cast<size_t>(std::lower_bound(x, x + count, actual_x_min) - x);
  size_t end_idx = static_cast<size_t>(std::upper_bound(x, x + count, actual_x_max) - x);

  if (start_idx >= end_idx) {
    return result;
  }

  // M4 requires at least 2 points per pixel to avoid empty buckets
  size_t visible_points = end_idx - start_idx;
  if (visible_points < pixel_count * 2) {
    return result;
  }

  float pixel_width = x_range.span() / static_cast<float>(pixel_count);

  result.reserve(pixel_count);

  // Linear sweep — O(visible_points) total
  size_t sweep_idx = start_idx;

  for (size_t pixel = 0; pixel < pixel_count; ++pixel) {
    float pixel_x_min = x_range.min + static_cast<float>(pixel) * pixel_width;
    float pixel_x_max = pixel_x_min + pixel_width;

    if (pixel_x_max <= actual_x_min || pixel_x_min > actual_x_max) {
      continue;
    }

    // Advance sweep to first point >= pixel_x_min
    while (sweep_idx < end_idx && x[sweep_idx] < pixel_x_min) {
      ++sweep_idx;
    }
    size_t pixel_start = sweep_idx;

    // Find end of this pixel's range
    size_t pixel_end = pixel_start;
    while (pixel_end < end_idx && x[pixel_end] <= pixel_x_max) {
      ++pixel_end;
    }

    if (pixel_start >= pixel_end) {
      continue;
    }

    // Compute first, min, max, last
    float first_y = y[pixel_start];
    float last_y = y[pixel_end - 1];
    float min_y = std::numeric_limits<float>::infinity();
    float max_y = -std::numeric_limits<float>::infinity();
    for (size_t i = pixel_start; i < pixel_end; ++i) {
      if (y[i] < min_y) {
        min_y = y[i];
      }
      if (y[i] > max_y) {
        max_y = y[i];
      }
    }

    if (min_y > max_y) {
      continue;
    }

    M4Line line{};
    line.x_first = x[pixel_start];
    line.x_last = x[pixel_end - 1];
    line.first = first_y;
    line.min = min_y;
    line.max = max_y;
    line.last = last_y;
    result.push_back(line);
  }

  return result;
}

}  // namespace splot
