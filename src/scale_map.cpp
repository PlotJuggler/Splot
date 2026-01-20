/**
 * @file scale_map.cpp
 * @brief Implementation of ScaleMap coordinate transformation
 */

#include <splot/scale_map.h>

namespace splot {

ScaleMap::ScaleMap() = default;

void ScaleMap::setDataRange(double min, double max) {
  data_min_ = min;
  data_max_ = max;
}

void ScaleMap::setPixelRange(double min, double max) {
  pixel_min_ = min;
  pixel_max_ = max;
}

void ScaleMap::setRanges(double data_min, double data_max, double pixel_min, double pixel_max) {
  data_min_ = data_min;
  data_max_ = data_max;
  pixel_min_ = pixel_min;
  pixel_max_ = pixel_max;
}

void ScaleMap::setInverted(bool inverted) {
  inverted_ = inverted;
}

double ScaleMap::transform(double data) const {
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
