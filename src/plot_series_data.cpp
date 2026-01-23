/**
 * @file plot_series_data.cpp
 * @brief Implementation of VectorSeriesData
 */

#include "splot/plot_series_data.h"

#include <algorithm>
#include <cassert>
#include <limits>

namespace splot {

VectorSeriesData::VectorSeriesData() = default;

VectorSeriesData::VectorSeriesData(std::vector<double> x, std::vector<double> y)
  : x_(std::move(x)), y_(std::move(y)) {
  assert(x_.size() == y_.size() && "X and Y vectors must have the same size");
  bounds_dirty_ = true;
}

void VectorSeriesData::setData(std::vector<double> x, std::vector<double> y) {
  assert(x.size() == y.size() && "X and Y vectors must have the same size");
  x_ = std::move(x);
  y_ = std::move(y);
  bounds_dirty_ = true;
}

void VectorSeriesData::append(double x, double y) {
  x_.push_back(x);
  y_.push_back(y);
  bounds_dirty_ = true;
}

void VectorSeriesData::clear() {
  x_.clear();
  y_.clear();
  bounds_dirty_ = true;
}

size_t VectorSeriesData::size() const {
  return x_.size();
}

Point2D VectorSeriesData::sample(size_t index) const {
  assert(index < x_.size() && "Index out of bounds");
  return Point2D(x_[index], y_[index]);
}

RectF VectorSeriesData::bounds() const {
  if (bounds_dirty_) {
    updateBounds();
  }
  return cached_bounds_;
}

void VectorSeriesData::updateBounds() const {
  if (x_.empty()) {
    cached_bounds_ = RectF::fromCoords(0.0, 0.0, 1.0, 1.0);
    bounds_dirty_ = false;
    return;
  }

  // Find min/max for X
  auto [x_min_it, x_max_it] = std::minmax_element(x_.begin(), x_.end());
  double x_min = *x_min_it;
  double x_max = *x_max_it;

  // Find min/max for Y
  auto [y_min_it, y_max_it] = std::minmax_element(y_.begin(), y_.end());
  double y_min = *y_min_it;
  double y_max = *y_max_it;

  // Handle degenerate cases (single point or constant values)
  if (x_min == x_max) {
    const double x_margin = std::abs(x_min) * 0.1;
    x_min -= (x_margin > 0.0 ? x_margin : 0.5);
    x_max += (x_margin > 0.0 ? x_margin : 0.5);
  }

  if (y_min == y_max) {
    const double y_margin = std::abs(y_min) * 0.1;
    y_min -= (y_margin > 0.0 ? y_margin : 0.5);
    y_max += (y_margin > 0.0 ? y_margin : 0.5);
  }

  cached_bounds_ = RectF::fromCoords(x_min, y_min, x_max, y_max);
  bounds_dirty_ = false;
}

}  // namespace splot
