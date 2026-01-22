/**
 * @file decimated_series.cpp
 * @brief Implementation of DecimatedSeries
 *
 * Provides efficient time series storage with optional Min-Max decimation.
 * By default, only raw data is stored (8N bytes). Call setDecimationEnabled(true)
 * to build the Min-Max tree for O(log n) range queries (adds 16N bytes).
 */

#include <splot/decimated_series.h>
#include <algorithm>
#include <cmath>

namespace splot {

// Memory management constants for shrink strategy
constexpr size_t SHRINK_MIN_POINTS = 100000;      // Only shrink for datasets larger than this
constexpr size_t SHRINK_RATIO_NUM = 5;            // Shrink ratio numerator (5/2 = 2.5)
constexpr size_t SHRINK_RATIO_DEN = 2;            // Shrink ratio denominator

DecimatedSeries::DecimatedSeries(size_t initial_capacity) : decimationEnabled_(false) {
  xValues_.reserve(initial_capacity);
  yValues_.reserve(initial_capacity);
}

void DecimatedSeries::setData(const float* x, const float* y, size_t count) {
  clear();

  if (count == 0) {
    return;
  }

  // Shrink if capacity is more than 2.5x required size to avoid memory bloat
  // Only apply for large datasets to avoid thrashing on small data
  if (count >= SHRINK_MIN_POINTS &&
      xValues_.capacity() > (count * SHRINK_RATIO_NUM) / SHRINK_RATIO_DEN) {
    xValues_.shrink_to_fit();
    yValues_.shrink_to_fit();
  }

  // Reserve space and copy raw data
  xValues_.reserve(count);
  yValues_.reserve(count);
  xValues_.assign(x, x + count);
  yValues_.assign(y, y + count);

  // Build tree if decimation is enabled
  if (decimationEnabled_) {
    if (!yTree_) {
      yTree_ = std::make_unique<MinMaxTree>(count);
    } else if (count >= SHRINK_MIN_POINTS &&
               yTree_->capacity() > (count * SHRINK_RATIO_NUM) / SHRINK_RATIO_DEN) {
      // Shrink if capacity is more than 2.5x required size to avoid memory bloat
      yTree_ = std::make_unique<MinMaxTree>(count);
    }
    // Tree was already cleared by clear() above, just ensure capacity and rebuild
    yTree_->reserve(count);
    yTree_->appendBatch(y, count);
  }

  // Build M4 tree if M4 mode is enabled
  if (m4Enabled_) {
    if (!m4Tree_) {
      m4Tree_ = std::make_unique<M4Tree>(count);
    } else if (count >= SHRINK_MIN_POINTS &&
               m4Tree_->capacity() > (count * SHRINK_RATIO_NUM) / SHRINK_RATIO_DEN) {
      // Shrink if capacity is more than 2.5x required size to avoid memory bloat
      m4Tree_ = std::make_unique<M4Tree>(count);
    }
    // Tree was already cleared by clear() above, just ensure capacity and rebuild
    m4Tree_->reserve(count);
    m4Tree_->appendBatch(y, count);
  }
}

void DecimatedSeries::append(float x, float y) {
  xValues_.push_back(x);
  yValues_.push_back(y);

  if (decimationEnabled_ && yTree_) {
    yTree_->append(y);
  }

  if (m4Enabled_ && m4Tree_) {
    m4Tree_->append(y);
  }
}

void DecimatedSeries::appendBatch(const float* x, const float* y, size_t count) {
  if (count == 0) {
    return;
  }

  // Reserve space if needed
  xValues_.reserve(xValues_.size() + count);
  yValues_.reserve(yValues_.size() + count);

  // Append raw data
  xValues_.insert(xValues_.end(), x, x + count);
  yValues_.insert(yValues_.end(), y, y + count);

  // Append to tree if decimation is enabled
  if (decimationEnabled_ && yTree_) {
    yTree_->appendBatch(y, count);
  }

  // Append to M4 tree if M4 mode is enabled
  if (m4Enabled_ && m4Tree_) {
    m4Tree_->appendBatch(y, count);
  }
}

void DecimatedSeries::clear() {
  xValues_.clear();
  yValues_.clear();
  if (yTree_) {
    yTree_->clear();
  }
  if (m4Tree_) {
    m4Tree_->clear();
  }
}

size_t DecimatedSeries::size() const {
  return xValues_.size();
}

size_t DecimatedSeries::capacity() const {
  return xValues_.capacity();
}

float DecimatedSeries::xMin() const {
  if (xValues_.empty()) {
    return std::numeric_limits<float>::infinity();
  }
  return xValues_.front();
}

float DecimatedSeries::xMax() const {
  if (xValues_.empty()) {
    return -std::numeric_limits<float>::infinity();
  }
  return xValues_.back();
}

float DecimatedSeries::yMin() const {
  if (yValues_.empty()) {
    return std::numeric_limits<float>::infinity();
  }

  // Use tree if decimation is enabled
  if (decimationEnabled_ && yTree_) {
    MinMaxNode result = yTree_->query(0, yValues_.size());
    return result.min;
  }

  // Linear scan for raw data
  return *std::min_element(yValues_.begin(), yValues_.end());
}

float DecimatedSeries::yMax() const {
  if (yValues_.empty()) {
    return -std::numeric_limits<float>::infinity();
  }

  // Use tree if decimation is enabled
  if (decimationEnabled_ && yTree_) {
    MinMaxNode result = yTree_->query(0, yValues_.size());
    return result.max;
  }

  // Linear scan for raw data
  return *std::max_element(yValues_.begin(), yValues_.end());
}

std::vector<VerticalLine> DecimatedSeries::getVerticalLines(size_t pixel_count, float x_min_range,
                                                            float x_max_range) const {
  std::vector<VerticalLine> result;

  // Handle edge cases
  if (pixel_count == 0 || xValues_.empty() || x_min_range >= x_max_range) {
    return result;
  }

  // Check if range is completely outside data
  if (x_max_range <= xValues_.front() || x_min_range >= xValues_.back()) {
    return result;
  }

  // Clamp range to actual data
  float actual_x_min = std::max(x_min_range, xValues_.front());
  float actual_x_max = std::min(x_max_range, xValues_.back());

  // Handle single point case: actual_x_min == actual_x_max is valid
  if (actual_x_min > actual_x_max) {
    return result;
  }

  // Find index range that overlaps with the query range
  size_t start_idx = lowerBoundIndex(actual_x_min);
  size_t end_idx = upperBoundIndex(actual_x_max);

  if (start_idx >= end_idx) {
    return result;
  }

  // Calculate pixel width in X units
  float pixel_width = (x_max_range - x_min_range) / static_cast<float>(pixel_count);

  // MinMax doesn't need a threshold - it works at any point density
  // (Unlike M4, it doesn't have complex connection logic between buckets)

  result.reserve(pixel_count);

  // Use raw pointer for cache-friendly access
  const float* x_data = xValues_.data();

  // Linear sweep index - only advances forward since pixels are consecutive
  // and X data is sorted. This is O(n) total instead of O(pixel_count × log n).
  size_t sweep_idx = start_idx;

  // Generate one vertical line per pixel
  for (size_t pixel = 0; pixel < pixel_count; ++pixel) {
    float pixel_x_min = x_min_range + static_cast<float>(pixel) * pixel_width;
    float pixel_x_max = pixel_x_min + pixel_width;

    // Skip pixels outside actual data range
    // Use < for the right boundary to include exact matches
    if (pixel_x_max <= actual_x_min || pixel_x_min > actual_x_max) {
      continue;
    }

    // Advance sweep_idx to first point >= pixel_x_min (linear scan forward)
    while (sweep_idx < end_idx && x_data[sweep_idx] < pixel_x_min) {
      ++sweep_idx;
    }
    size_t pixel_start_idx = sweep_idx;

    // Find pixel_end_idx by scanning forward from pixel_start_idx
    size_t pixel_end_idx = pixel_start_idx;
    while (pixel_end_idx < end_idx && x_data[pixel_end_idx] <= pixel_x_max) {
      ++pixel_end_idx;
    }

    if (pixel_start_idx >= pixel_end_idx) {
      continue;
    }

    float min_y = 0.0F;
    float max_y = 0.0F;

    // Use tree if decimation is enabled, otherwise linear scan
    if (decimationEnabled_ && yTree_) {
      MinMaxNode minmax = yTree_->query(pixel_start_idx, pixel_end_idx);

      // Skip if no valid data (identity node)
      if (minmax.min > minmax.max) {
        continue;
      }
      min_y = minmax.min;
      max_y = minmax.max;
    } else {
      // Linear scan over the pixel's data range
      min_y = std::numeric_limits<float>::infinity();
      max_y = -std::numeric_limits<float>::infinity();
      for (size_t i = pixel_start_idx; i < pixel_end_idx; ++i) {
        if (yValues_[i] < min_y) {
          min_y = yValues_[i];
        }
        if (yValues_[i] > max_y) {
          max_y = yValues_[i];
        }
      }

      // Skip if no valid data
      if (min_y > max_y) {
        continue;
      }
    }

    // Create vertical line at the X coordinate of the first data point in this pixel
    // This ensures decimated rendering matches raw rendering pixel-perfectly
    VerticalLine line{};
    line.x = xValues_[pixel_start_idx];  // Use actual X value, not pixel center
    line.y_min = min_y;
    line.y_max = max_y;
    result.push_back(line);
  }

  return result;
}

std::vector<M4Line> DecimatedSeries::getM4Lines(size_t pixel_count, float x_min_range,
                                                 float x_max_range) const {
  std::vector<M4Line> result;

  // Handle edge cases
  if (pixel_count == 0 || xValues_.empty() || x_min_range >= x_max_range) {
    return result;
  }

  // Check if range is completely outside data
  if (x_max_range <= xValues_.front() || x_min_range >= xValues_.back()) {
    return result;
  }

  // Clamp range to actual data
  float actual_x_min = std::max(x_min_range, xValues_.front());
  float actual_x_max = std::min(x_max_range, xValues_.back());

  // Handle single point case: actual_x_min == actual_x_max is valid
  if (actual_x_min > actual_x_max) {
    return result;
  }

  // Find index range that overlaps with the query range
  size_t start_idx = lowerBoundIndex(actual_x_min);
  size_t end_idx = upperBoundIndex(actual_x_max);

  if (start_idx >= end_idx) {
    return result;
  }

  // Calculate pixel width in X units
  float pixel_width = (x_max_range - x_min_range) / static_cast<float>(pixel_count);

  // M4 requires at least 2 points per pixel to avoid empty buckets
  // which would create visual artifacts in the connecting segments
  size_t visible_points = end_idx - start_idx;
  if (visible_points < pixel_count * 2) {
    return result;  // Too few points - use raw rendering to avoid artifacts
  }

  result.reserve(pixel_count);

  // Use raw pointer for cache-friendly access
  const float* x_data = xValues_.data();

  // Linear sweep index - only advances forward since pixels are consecutive
  // and X data is sorted. This is O(n) total instead of O(pixel_count × log n).
  size_t sweep_idx = start_idx;

  // Generate one M4 line per pixel
  for (size_t pixel = 0; pixel < pixel_count; ++pixel) {
    float pixel_x_min = x_min_range + static_cast<float>(pixel) * pixel_width;
    float pixel_x_max = pixel_x_min + pixel_width;

    // Skip pixels outside actual data range
    if (pixel_x_max <= actual_x_min || pixel_x_min > actual_x_max) {
      continue;
    }

    // Advance sweep_idx to first point >= pixel_x_min (linear scan forward)
    while (sweep_idx < end_idx && x_data[sweep_idx] < pixel_x_min) {
      ++sweep_idx;
    }
    size_t pixel_start_idx = sweep_idx;

    // Find pixel_end_idx by scanning forward from pixel_start_idx
    size_t pixel_end_idx = pixel_start_idx;
    while (pixel_end_idx < end_idx && x_data[pixel_end_idx] <= pixel_x_max) {
      ++pixel_end_idx;
    }

    if (pixel_start_idx >= pixel_end_idx) {
      continue;
    }

    float first_y = 0.0F;
    float min_y = 0.0F;
    float max_y = 0.0F;
    float last_y = 0.0F;

    // Use M4 tree if enabled, otherwise linear scan
    if (m4Enabled_ && m4Tree_) {
      M4Node m4 = m4Tree_->query(pixel_start_idx, pixel_end_idx);

      // Skip if no valid data (identity node)
      if (m4.isIdentity()) {
        continue;
      }
      first_y = m4.first;
      min_y = m4.min;
      max_y = m4.max;
      last_y = m4.last;
    } else {
      // Linear scan over the pixel's data range
      first_y = yValues_[pixel_start_idx];
      last_y = yValues_[pixel_end_idx - 1];
      min_y = std::numeric_limits<float>::infinity();
      max_y = -std::numeric_limits<float>::infinity();
      for (size_t i = pixel_start_idx; i < pixel_end_idx; ++i) {
        if (yValues_[i] < min_y) {
          min_y = yValues_[i];
        }
        if (yValues_[i] > max_y) {
          max_y = yValues_[i];
        }
      }

      // Skip if no valid data
      if (min_y > max_y) {
        continue;
      }
    }

    // Create M4 line with X coordinates of first and last points in the pixel
    // This ensures connecting segments match raw rendering pixel-perfectly
    M4Line line{};
    line.x_first = xValues_[pixel_start_idx];     // First point's X
    line.x_last = xValues_[pixel_end_idx - 1];    // Last point's X
    line.first = first_y;
    line.min = min_y;
    line.max = max_y;
    line.last = last_y;
    result.push_back(line);
  }

  return result;
}

size_t DecimatedSeries::findIndexForX(float target_x) const {
  // Return index of largest element <= target_x
  // This is upper_bound - 1, but clamped to valid range
  size_t idx = upperBoundIndex(target_x);
  if (idx > 0) {
    return idx - 1;
  }
  return 0;  // All elements > target, return first
}

// =========================================================================
// Decimation Control
// =========================================================================

void DecimatedSeries::setDecimationEnabled(bool enabled) {
  if (enabled == decimationEnabled_) {
    return;  // No change needed
  }

  decimationEnabled_ = enabled;

  if (enabled) {
    // Build the tree from existing Y data
    yTree_ = std::make_unique<MinMaxTree>(yValues_.size());
    if (!yValues_.empty()) {
      yTree_->appendBatch(yValues_.data(), yValues_.size());
    }
  } else {
    // Destroy the tree to save memory
    yTree_.reset();
  }
}

bool DecimatedSeries::isDecimationEnabled() const {
  return decimationEnabled_;
}

void DecimatedSeries::setM4Enabled(bool enabled) {
  if (enabled == m4Enabled_) {
    return;  // No change needed
  }

  m4Enabled_ = enabled;

  if (enabled) {
    // Build the M4 tree from existing Y data
    m4Tree_ = std::make_unique<M4Tree>(yValues_.size());
    if (!yValues_.empty()) {
      m4Tree_->appendBatch(yValues_.data(), yValues_.size());
    }
  } else {
    // Destroy the tree to save memory
    m4Tree_.reset();
  }
}

bool DecimatedSeries::isM4Enabled() const {
  return m4Enabled_;
}

// =========================================================================
// Raw Data Access
// =========================================================================

float DecimatedSeries::getX(size_t index) const {
  return xValues_[index];
}

float DecimatedSeries::getY(size_t index) const {
  return yValues_[index];
}

// =========================================================================
// Private Methods
// =========================================================================

size_t DecimatedSeries::lowerBoundIndex(float target) const {
  // Binary search for first index where x >= target
  auto it = std::lower_bound(xValues_.begin(), xValues_.end(), target);
  return static_cast<size_t>(it - xValues_.begin());
}

size_t DecimatedSeries::upperBoundIndex(float target) const {
  // Binary search for first index where x > target
  auto it = std::upper_bound(xValues_.begin(), xValues_.end(), target);
  return static_cast<size_t>(it - xValues_.begin());
}

}  // namespace splot
