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

DecimatedSeries::DecimatedSeries(size_t initial_capacity) : decimationEnabled_(false) {
  xValues_.reserve(initial_capacity);
  yValues_.reserve(initial_capacity);
}

void DecimatedSeries::setData(const float* x, const float* y, size_t count) {
  clear();

  if (count == 0) {
    return;
  }

  // Reserve space
  xValues_.reserve(count);
  yValues_.reserve(count);

  // Copy raw data
  xValues_.assign(x, x + count);
  yValues_.assign(y, y + count);

  // Build tree if decimation is enabled
  if (decimationEnabled_) {
    yTree_ = std::make_unique<MinMaxTree>(count);
    yTree_->appendBatch(y, count);
  }
}

void DecimatedSeries::append(float x, float y) {
  xValues_.push_back(x);
  yValues_.push_back(y);

  if (decimationEnabled_ && yTree_) {
    yTree_->append(y);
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
}

void DecimatedSeries::clear() {
  xValues_.clear();
  yValues_.clear();
  if (yTree_) {
    yTree_->clear();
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

  result.reserve(pixel_count);

  // Generate one vertical line per pixel
  for (size_t pixel = 0; pixel < pixel_count; ++pixel) {
    float pixel_x_min = x_min_range + static_cast<float>(pixel) * pixel_width;
    float pixel_x_max = pixel_x_min + pixel_width;

    // Skip pixels outside actual data range
    // Use < for the right boundary to include exact matches
    if (pixel_x_max <= actual_x_min || pixel_x_min > actual_x_max) {
      continue;
    }

    // Find data indices for this pixel
    size_t pixel_start_idx = lowerBoundIndex(pixel_x_min);
    size_t pixel_end_idx = upperBoundIndex(pixel_x_max);

    // Clamp to valid range
    if (pixel_start_idx < start_idx) {
      pixel_start_idx = start_idx;
    }
    if (pixel_end_idx > end_idx) {
      pixel_end_idx = end_idx;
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

    // Create vertical line at pixel center
    VerticalLine line{};
    line.x = pixel_x_min + pixel_width * 0.5F;
    line.y_min = min_y;
    line.y_max = max_y;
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
