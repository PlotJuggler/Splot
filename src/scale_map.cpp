/**
 * @file scale_map.cpp
 * @brief Implementation of ScaleMap coordinate transformation
 */

#include <splot/scale_map.h>

#include <cmath>
#include <limits>

namespace splot {

ScaleMap::ScaleMap() = default;

void ScaleMap::setDataRange(RangeD range) {
  data_min_ = range.min;
  data_max_ = range.max;
}

void ScaleMap::setPixelRange(RangeD range) {
  pixel_min_ = range.min;
  pixel_max_ = range.max;
}

void ScaleMap::setRanges(RangeD data_range, RangeD pixel_range) {
  data_min_ = data_range.min;
  data_max_ = data_range.max;
  pixel_min_ = pixel_range.min;
  pixel_max_ = pixel_range.max;
}

void ScaleMap::setInverted(bool inverted) {
  inverted_ = inverted;
}

double ScaleMap::transform(double data) const {
  // Guard against NaN and Infinity
  if (std::isnan(data)) {
    return (pixel_min_ + pixel_max_) / 2.0;
  }
  if (std::isinf(data)) {
    if (inverted_) {
      return data > 0.0 ? pixel_min_ : pixel_max_;
    }
    return data > 0.0 ? pixel_max_ : pixel_min_;
  }

  // Handle zero data range
  double data_range = data_max_ - data_min_;
  if (data_range == 0.0) {
    // Return midpoint of pixel range
    return (pixel_min_ + pixel_max_) / 2.0;
  }

  // Linear interpolation: pixel = pixel_min + (data - data_min) * scale
  double pixel_range = pixel_max_ - pixel_min_;
  double normalized = (data - data_min_) / data_range;

  if (inverted_) {
    // Inverted: higher data value -> lower pixel value
    return pixel_max_ - normalized * pixel_range;
  }
  return pixel_min_ + normalized * pixel_range;
}

double ScaleMap::invTransform(double pixel) const {
  // Guard against NaN and Infinity
  if (std::isnan(pixel)) {
    return (data_min_ + data_max_) / 2.0;
  }
  if (std::isinf(pixel)) {
    if (inverted_) {
      return pixel > 0.0 ? data_min_ : data_max_;
    }
    return pixel > 0.0 ? data_max_ : data_min_;
  }

  // Handle zero pixel range
  double pixel_range = pixel_max_ - pixel_min_;
  if (pixel_range == 0.0) {
    return (data_min_ + data_max_) / 2.0;
  }

  double data_range = data_max_ - data_min_;
  double normalized = (pixel - pixel_min_) / pixel_range;

  if (inverted_) {
    // Inverted: lower pixel value -> higher data value
    return data_max_ - normalized * data_range;
  }
  return data_min_ + normalized * data_range;
}

double ScaleMap::scale() const {
  double data_range = data_max_ - data_min_;
  if (data_range == 0.0) {
    return 0.0;
  }
  return (pixel_max_ - pixel_min_) / data_range;
}

}  // namespace splot
