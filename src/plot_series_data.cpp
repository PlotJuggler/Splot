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

VectorSeriesData::VectorSeriesData(const std::vector<double>& x, const std::vector<double>& y)
  : x_(x.begin(), x.end()), y_(y.begin(), y.end()) {
  assert(x.size() == y.size() && "X and Y vectors must have the same size");
  bounds_dirty_ = true;
  ++version_;
  recomputeMonotonicity();
}

void VectorSeriesData::setData(const std::vector<double>& x, const std::vector<double>& y) {
  assert(x.size() == y.size() && "X and Y vectors must have the same size");
  x_.assign(x.begin(), x.end());
  y_.assign(y.begin(), y.end());
  bounds_dirty_ = true;
  ++version_;
  recomputeMonotonicity();
}

void VectorSeriesData::setData(std::deque<double>&& x, std::deque<double>&& y) {
  assert(x.size() == y.size() && "X and Y vectors must have the same size");
  x_ = std::move(x);
  y_ = std::move(y);
  bounds_dirty_ = true;
  ++version_;
  recomputeMonotonicity();
}

void VectorSeriesData::pushBack(double x, double y) {
  // Update monotonicity before pushing
  if (!x_.empty() && x < x_.back()) {
    ++monotonic_violations_;
  }

  x_.push_back(x);
  y_.push_back(y);
  ++version_;

  // Incremental bounds update: new points can only extend the bounds
  if (!bounds_dirty_) {
    double cur_xmin = cached_bounds_.xMin();
    double cur_xmax = cached_bounds_.xMax();
    double cur_ymin = cached_bounds_.yMin();
    double cur_ymax = cached_bounds_.yMax();

    bool extended = false;
    if (x < cur_xmin) {
      cur_xmin = x;
      extended = true;
    }
    if (x > cur_xmax) {
      cur_xmax = x;
      extended = true;
    }
    if (y < cur_ymin) {
      cur_ymin = y;
      extended = true;
    }
    if (y > cur_ymax) {
      cur_ymax = y;
      extended = true;
    }
    if (extended) {
      cached_bounds_ = RectF::fromCoords(cur_xmin, cur_ymin, cur_xmax, cur_ymax);
    }
  }
}

void VectorSeriesData::pushBatch(const std::vector<Point2D>& points) {
  if (points.empty()) {
    return;
  }

  // Track bounds incrementally across the batch
  double batch_xmin = points[0].x;
  double batch_xmax = points[0].x;
  double batch_ymin = points[0].y;
  double batch_ymax = points[0].y;

  // Check monotonicity for first point against current back
  if (!x_.empty() && points[0].x < x_.back()) {
    ++monotonic_violations_;
  }

  for (size_t i = 1; i < points.size(); ++i) {
    if (points[i].x < points[i - 1].x) {
      ++monotonic_violations_;
    }
    if (points[i].x < batch_xmin) {
      batch_xmin = points[i].x;
    }
    if (points[i].x > batch_xmax) {
      batch_xmax = points[i].x;
    }
    if (points[i].y < batch_ymin) {
      batch_ymin = points[i].y;
    }
    if (points[i].y > batch_ymax) {
      batch_ymax = points[i].y;
    }
  }

  // Push all points
  for (const auto& pt : points) {
    x_.push_back(pt.x);
    y_.push_back(pt.y);
  }
  ++version_;

  // Update bounds incrementally
  if (!bounds_dirty_) {
    double cur_xmin = std::min(cached_bounds_.xMin(), batch_xmin);
    double cur_xmax = std::max(cached_bounds_.xMax(), batch_xmax);
    double cur_ymin = std::min(cached_bounds_.yMin(), batch_ymin);
    double cur_ymax = std::max(cached_bounds_.yMax(), batch_ymax);
    cached_bounds_ = RectF::fromCoords(cur_xmin, cur_ymin, cur_xmax, cur_ymax);
  } else {
    // If already dirty, still avoid a full recompute later by computing from batch
    // But we'd need the full data, so just leave dirty
  }
}

void VectorSeriesData::popFront(size_t count) {
  assert(count <= x_.size() && "Cannot pop more elements than available");
  ++version_;

  for (size_t i = 0; i < count; ++i) {
    if (x_.size() >= 2 && x_[0] > x_[1]) {
      --monotonic_violations_;
    }

    if (!bounds_dirty_) {
      double px = x_.front();
      double py = y_.front();
      if (px <= cached_bounds_.xMin() || px >= cached_bounds_.xMax() ||
          py <= cached_bounds_.yMin() || py >= cached_bounds_.yMax()) {
        bounds_dirty_ = true;
      }
    }

    x_.pop_front();
    y_.pop_front();
  }
}

void VectorSeriesData::clear() {
  x_.clear();
  y_.clear();
  bounds_dirty_ = true;
  monotonic_violations_ = 0;
  ++version_;
}

bool VectorSeriesData::isXMonotonic() const {
  return monotonic_violations_ == 0;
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

void VectorSeriesData::recomputeMonotonicity() {
  monotonic_violations_ = 0;
  for (size_t i = 1; i < x_.size(); ++i) {
    if (x_[i] < x_[i - 1]) {
      ++monotonic_violations_;
    }
  }
}

}  // namespace splot
