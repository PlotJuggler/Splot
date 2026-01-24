/**
 * @file m4_decimation.cpp
 * @brief On-the-fly M4 decimation implementation
 */

#include <splot/m4_decimation.h>
#include <algorithm>
#include <cmath>

namespace splot {

std::vector<M4Line> computeM4Lines(const float* x, const float* y, size_t count, size_t pixel_count,
                                   RangeF x_range) {
  std::vector<M4Line> result;

  if (pixel_count == 0 || count == 0 || !x_range.isValid()) {
    return result;
  }

  float span = x_range.span();
  if (span <= 0.0F) {
    return result;
  }

  // Quick monotonicity check: x[0] must be <= x[count-1] for binary search
  if (count > 1 && x[0] > x[count - 1]) {
    return result;
  }

  // Find visible range via binary search
  size_t start_idx = static_cast<size_t>(std::lower_bound(x, x + count, x_range.min) - x);
  size_t end_idx = static_cast<size_t>(std::upper_bound(x, x + count, x_range.max) - x);

  if (start_idx >= end_idx) {
    return result;
  }

  // Verify monotonicity in the visible range (required for correct grouping)
  for (size_t i = start_idx + 1; i < end_idx; ++i) {
    if (x[i] < x[i - 1]) {
      return result;
    }
  }

  // No benefit from decimation if fewer visible points than pixels
  size_t visible_points = end_idx - start_idx;
  if (visible_points <= pixel_count) {
    return result;
  }

  // Qwt-style grouping: consecutive points mapping to the same integer pixel x
  // form a group. Each group emits one M4Line with first/min/max/last.
  // Use double precision and rounding (matching Qwt's qRound behavior).
  double scale_d = static_cast<double>(pixel_count) / static_cast<double>(span);
  double x_min_d = static_cast<double>(x_range.min);
  int max_pixel = static_cast<int>(pixel_count) - 1;

  result.reserve(std::min(pixel_count, visible_points));

  auto toPixel = [&](float data_x) -> int {
    int px = static_cast<int>(std::lround((static_cast<double>(data_x) - x_min_d) * scale_d));
    return std::clamp(px, 0, max_pixel);
  };

  size_t i = start_idx;
  while (i < end_idx) {
    int current_pixel = toPixel(x[i]);

    float first_y = y[i];
    float min_y = y[i];
    float max_y = y[i];
    float last_y = y[i];
    float x_first = x[i];
    float x_last = x[i];
    float x_min = x[i];
    float x_max = x[i];

    ++i;

    // Accumulate consecutive points mapping to the same pixel x
    while (i < end_idx && toPixel(x[i]) == current_pixel) {
      if (y[i] < min_y) {
        min_y = y[i];
        x_min = x[i];
      }
      if (y[i] > max_y) {
        max_y = y[i];
        x_max = x[i];
      }
      last_y = y[i];
      x_last = x[i];
      ++i;
    }

    M4Line line{};
    line.x_first = x_first;
    line.x_last = x_last;
    line.x_min = x_min;
    line.x_max = x_max;
    line.first = first_y;
    line.min = min_y;
    line.max = max_y;
    line.last = last_y;
    result.push_back(line);
  }

  return result;
}

}  // namespace splot
