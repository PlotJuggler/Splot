// SPDX-License-Identifier: Apache-2.0
// From samples to the few points a painter needs. Header only, so that the per-sample steps are
// inlined into each other. A path runs through a chain of stages, each with add(point) for the next
// point and finish() at the end of a run; no stage keeps more than a few points.
#pragma once

#include <QPointF>
#include <QRect>
#include <QRectF>
#include <Qt>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include "splot/axis/scale_map.h"
#include "splot/scene/series_data.h"

namespace splot {

inline bool isFinite(const QPointF& point) {
  return std::isfinite(point.x()) && std::isfinite(point.y());
}

/// The nearest whole pixel, as a double: a sample can be further away than any integer type holds.
/// Bounded, so that differences of two results are finite. NaN stays NaN.
inline double roundToPixel(double pixel) {
  if (std::abs(pixel) < 1e15) {
    return static_cast<double>(static_cast<std::int64_t>(pixel + (pixel < 0.0 ? -0.5 : 0.5)));
  }
  return std::clamp(pixel, -1e300, 1e300);
}

inline QPointF roundToPixel(const QPointF& point) {
  return { roundToPixel(point.x()), roundToPixel(point.y()) };
}

/// Reduces consecutive points on one pixel column (or row) to the first, the two extremes and the
/// last. The extremes come in the direction of the run, so that a rising run is not drawn
/// backwards.
template <Qt::Orientation LINE, class Next>
class RunMerger {
public:
  explicit RunMerger(Next& next) : next_(next) {
  }

  void add(const QPointF& point) {
    const auto [line, along] = split(point);
    if (active_ && line == line_) {
      low_ = std::min(low_, along);
      high_ = std::max(high_, along);
      last_ = along;
      return;
    }
    flush();
    active_ = true;
    line_ = line;
    first_ = low_ = high_ = last_ = along;
  }

  void finish() {
    flush();
    active_ = false;
    next_.finish();
  }

private:
  static std::pair<double, double> split(const QPointF& point) {
    return LINE == Qt::Vertical ? std::pair(point.x(), point.y()) : std::pair(point.y(), point.x());
  }

  void flush() {
    if (!active_) {
      return;
    }
    double previous = first_;
    emitPoint(first_);
    const bool rising = last_ > first_;
    for (const double along : { rising ? low_ : high_, rising ? high_ : low_, last_ }) {
      if (along != previous) {
        emitPoint(along);
        previous = along;
      }
    }
  }

  void emitPoint(double along) {
    next_.add(LINE == Qt::Vertical ? QPointF(line_, along) : QPointF(along, line_));
  }

  Next& next_;
  bool active_ = false;
  double line_ = 0.0;
  double first_ = 0.0;
  double low_ = 0.0;
  double high_ = 0.0;
  double last_ = 0.0;
};

/// Where the segment between two points crosses a vertical line. Measured from the inner point: the
/// outer one can be so far that its coordinates are not precise to a pixel.
inline QPointF cutAtX(double x, const QPointF& inner, const QPointF& outer) {
  const QPointF delta = outer - inner;
  return { x, inner.y() + (x - inner.x()) / delta.x() * delta.y() };
}

/// The same for a horizontal line.
inline QPointF cutAtY(double y, const QPointF& inner, const QPointF& outer) {
  const QPointF delta = outer - inner;
  return { inner.x() + (y - inner.y()) / delta.y() * delta.x(), y };
}

/// Cuts a path at one edge of a rectangle. Where the path leaves and comes back, the two cuts are
/// joined along the edge: the rectangle must be larger than what is visible by the pen width.
template <Qt::Edge EDGE, class Next>
class EdgeClipper {
public:
  EdgeClipper(const QRectF& rect, Next& next) : next_(next) {
    limit_ = EDGE == Qt::LeftEdge  ? rect.left() :
             EDGE == Qt::RightEdge ? rect.right() :
             EDGE == Qt::TopEdge   ? rect.top() :
                                     rect.bottom();
  }

  void add(const QPointF& point) {
    const bool inside = isInside(point);
    if (active_ && inside != previous_inside_) {
      next_.add(inside ? cut(point, previous_) : cut(previous_, point));
    }
    if (inside) {
      next_.add(point);
    }
    active_ = true;
    previous_ = point;
    previous_inside_ = inside;
  }

  void finish() {
    active_ = false;
    next_.finish();
  }

private:
  static constexpr bool ON_X = EDGE == Qt::LeftEdge || EDGE == Qt::RightEdge;

  bool isInside(const QPointF& point) const {
    const double value = ON_X ? point.x() : point.y();
    return EDGE == Qt::LeftEdge || EDGE == Qt::TopEdge ? value >= limit_ : value <= limit_;
  }

  QPointF cut(const QPointF& inner, const QPointF& outer) const {
    return ON_X ? cutAtX(limit_, inner, outer) : cutAtY(limit_, inner, outer);
  }

  Next& next_;
  double limit_ = 0.0;
  bool active_ = false;
  bool previous_inside_ = false;
  QPointF previous_;
};

struct Segment {
  QPointF from;
  QPointF to;
};

/// The part of a segment inside `rect`; nullopt when it stays outside.
inline std::optional<Segment> clipSegment(const QRectF& rect, Segment segment) {
  // Cuts at one edge; `depth` is how far a point is inside of it.
  const auto cut = [&segment](const auto& depth, const auto& cut_line) {
    const bool from_inside = depth(segment.from) >= 0.0;
    const bool to_inside = depth(segment.to) >= 0.0;
    if (!from_inside && to_inside) {
      segment.from = cut_line(segment.to, segment.from);
    } else if (from_inside && !to_inside) {
      segment.to = cut_line(segment.from, segment.to);
    }
    return from_inside || to_inside;
  };
  const auto cut_x = [&](double limit, double inwards) {
    return cut([=](const QPointF& point) { return (point.x() - limit) * inwards; },
               [=](const QPointF& in, const QPointF& out) { return cutAtX(limit, in, out); });
  };
  const auto cut_y = [&](double limit, double inwards) {
    return cut([=](const QPointF& point) { return (point.y() - limit) * inwards; },
               [=](const QPointF& in, const QPointF& out) { return cutAtY(limit, in, out); });
  };
  if (cut_x(rect.left(), 1.0) && cut_x(rect.right(), -1.0) && cut_y(rect.top(), 1.0) &&
      cut_y(rect.bottom(), -1.0)) {
    return segment;
  }
  return std::nullopt;
}

/// The pixels already drawn on.
class PixelSet {
public:
  explicit PixelSet(const QRect& rect)
    : rect_(rect)
    , bits_(static_cast<std::size_t>(std::max(0, rect.width())) *
                static_cast<std::size_t>(std::max(0, rect.height())) / 64U +
            1U) {
  }

  /// False when the whole pixel is already in the set or outside the rectangle.
  bool insert(const QPointF& pixel) {
    const double column = pixel.x() - rect_.left();
    const double row = pixel.y() - rect_.top();
    if (!(column >= 0.0 && column < rect_.width() && row >= 0.0 && row < rect_.height())) {
      return false;
    }
    const std::size_t index =
        static_cast<std::size_t>(row) * static_cast<std::size_t>(rect_.width()) +
        static_cast<std::size_t>(column);
    const std::uint64_t bit = std::uint64_t{ 1 } << (index % 64U);
    std::uint64_t& word = bits_[index / 64U];
    const bool added = (word & bit) == 0U;
    word |= bit;
    return added;
  }

private:
  QRect rect_;
  std::vector<std::uint64_t> bits_;
};

struct IndexRange {
  std::size_t begin = 0;
  std::size_t end = 0;
};

/// X never decreases and is never NaN.
inline bool isSortedInX(const SeriesData& series) {
  const std::size_t count = series.size();
  double previous = -std::numeric_limits<double>::infinity();
  for (std::size_t i = 0; i < count; ++i) {
    const double x = series.sample(i).x();
    if (!(x >= previous)) {
      return false;
    }
    previous = x;
  }
  return true;
}

/// The samples of a series sorted in X that map into [left, right], and one more on each side for
/// the segments that cross the border.
inline IndexRange visibleRange(const SeriesData& series, const ScaleMap& map, double left,
                               double right) {
  const std::size_t count = series.size();
  if (count == 0U) {
    return {};
  }
  const bool mirrored =
      map.transform(series.sample(count - 1U).x()) < map.transform(series.sample(0).x());
  const auto first_where = [&](std::size_t low, const auto& predicate) {
    std::size_t high = count;
    while (low < high) {
      const std::size_t middle = low + (high - low) / 2U;
      if (predicate(map.transform(series.sample(middle).x()))) {
        high = middle;
      } else {
        low = middle + 1U;
      }
    }
    return low;
  };
  const std::size_t begin =
      first_where(0, [&](double x) { return mirrored ? x <= right : x >= left; });
  const std::size_t end =
      first_where(begin, [&](double x) { return mirrored ? x < left : x > right; });
  return { begin > 0U ? begin - 1U : 0U, std::min(end + 1U, count) };
}

}  // namespace splot
