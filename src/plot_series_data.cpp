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

double VectorSeriesData::xAt(size_t index) const {
  assert(index < x_.size() && "Index out of bounds");
  return x_[index];
}

double VectorSeriesData::yAt(size_t index) const {
  assert(index < y_.size() && "Index out of bounds");
  return y_[index];
}

void VectorSeriesData::bounds(double& x_min, double& x_max, double& y_min, double& y_max) const {
  if (bounds_dirty_) {
    updateBounds();
  }
  x_min = x_min_;
  x_max = x_max_;
  y_min = y_min_;
  y_max = y_max_;
}

void VectorSeriesData::updateBounds() const {
  if (x_.empty()) {
    x_min_ = 0.0;
    x_max_ = 1.0;
    y_min_ = 0.0;
    y_max_ = 1.0;
    bounds_dirty_ = false;
    return;
  }

  // Find min/max for X
  auto [x_min_it, x_max_it] = std::minmax_element(x_.begin(), x_.end());
  x_min_ = *x_min_it;
  x_max_ = *x_max_it;

  // Find min/max for Y
  auto [y_min_it, y_max_it] = std::minmax_element(y_.begin(), y_.end());
  y_min_ = *y_min_it;
  y_max_ = *y_max_it;

  // Handle degenerate cases (single point or constant values)
  if (x_min_ == x_max_) {
    const double x_margin = std::abs(x_min_) * 0.1;
    x_min_ -= (x_margin > 0.0 ? x_margin : 0.5);
    x_max_ += (x_margin > 0.0 ? x_margin : 0.5);
  }

  if (y_min_ == y_max_) {
    const double y_margin = std::abs(y_min_) * 0.1;
    y_min_ -= (y_margin > 0.0 ? y_margin : 0.5);
    y_max_ += (y_margin > 0.0 ? y_margin : 0.5);
  }

  bounds_dirty_ = false;
}

}  // namespace splot
