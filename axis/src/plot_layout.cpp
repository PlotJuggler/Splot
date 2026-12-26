// SPDX-License-Identifier: Apache-2.0
#include "splot/axis/plot_layout.h"

#include <QRectF>

#include <algorithm>
#include <cmath>
#include <utility>

namespace splot {

namespace {

// How far an unaligned canvas extends beyond the ends of the scales.
constexpr int UNALIGNED_CANVAS_MARGIN = 4;
constexpr double MIN_SCALE_LENGTH = 10.0;
// The layout settles in a few passes; the limit is for the rare settings where states alternate
// without end.
constexpr int MAX_PASSES = 50;

bool sameMetrics(const AxisMetrics& a, const AxisMetrics& b) {
  return a.side == b.side && a.div == b.div && a.label_sizes == b.label_sizes &&
         a.thickness == b.thickness;
}

/// 0 for NaN and below; the limit is far beyond any screen.
int roundUp(double value) {
  constexpr double LIMIT = 1.0e6;
  return value > 0.0 ? static_cast<int>(std::ceil(std::min(value, LIMIT))) : 0;
}

/// The canvas between the axes, before any alignment. Empty in the middle of a rectangle too small.
QRectF innerRect(const QRectF& rect, int left, int bottom) {
  QRectF inner(rect.x() + left, rect.y(), rect.width() - left, rect.height() - bottom);
  if (inner.width() < 0.0) {
    inner.setX(rect.center().x());
    inner.setWidth(0.0);
  }
  if (inner.height() < 0.0) {
    inner.setY(rect.center().y());
    inner.setHeight(0.0);
  }
  return inner;
}

}  // namespace

PlotLayout::PlotLayout() {
  y_.metrics.side = AxisSide::LEFT;
}

void PlotLayout::setOptions(const LayoutOptions& options) {
  if (!(options == options_)) {
    options_ = options;
    dirty_ = true;
    settled_ = false;
  }
}

void PlotLayout::setRect(const QRect& rect) {
  if (rect != rect_) {
    rect_ = rect;
    dirty_ = true;
    settled_ = false;
  }
}

void PlotLayout::setAxes(const AxisMetrics& x, const AxisMetrics& y) {
  const bool y_changed = setMetrics(y_, y);
  const bool x_changed = setMetrics(x_, x);
  if (!settled_ || y_changed || x_changed) {
    settled_ = false;
    refreshBorder(y_);
    refreshBorder(x_);
  }
}

void PlotLayout::setAxisVisible(AxisSide side, bool visible) {
  Axis& axis = side == AxisSide::LEFT ? y_ : x_;
  if (axis.visible != visible) {
    axis.visible = visible;
    dirty_ = true;
    settled_ = false;
  }
}

int PlotLayout::thickness(const Axis& axis) {
  return axis.visible ? axis.metrics.thickness : 0;
}

PlotGeometry PlotLayout::geometry() const {
  PlotGeometry result;
  result.canvas = canvas_;
  result.x_axis = x_.rect;
  result.y_axis = y_.rect;
  const double left = x_.rect.x() + x_.border.start - canvas_.x();
  const double width = x_.rect.width() - x_.border.start - x_.border.end;
  result.x_map.setScaleInterval(x_.metrics.div.lower, x_.metrics.div.upper);
  result.x_map.setPaintInterval(left, left + width);
  const double top = y_.rect.y() + y_.border.start - canvas_.y();
  const double height = y_.rect.height() - y_.border.start - y_.border.end;
  result.y_map.setScaleInterval(y_.metrics.div.lower, y_.metrics.div.upper);
  result.y_map.setPaintInterval(top + height, top);
  // The working map can be one pass behind the border; the ticks belong on the grid lines.
  result.x_axis_map = x_.map;
  if (std::abs(width) >= MIN_SCALE_LENGTH) {
    result.x_axis_map.setPaintInterval(x_.border.start, x_.border.start + width);
  }
  result.y_axis_map = y_.map;
  if (std::abs(height) >= MIN_SCALE_LENGTH) {
    result.y_axis_map.setPaintInterval(y_.border.start + height, y_.border.start);
  }
  // Without an axis to follow, the scale ends on the outermost pixels inside the frame.
  const int inset =
      options_.canvas_frame + (options_.align_canvas_to_scales ? 0 : UNALIGNED_CANVAS_MARGIN);
  if (!x_.visible) {
    result.x_map.setPaintInterval(inset, canvas_.width() - 1 - inset);
  }
  if (!y_.visible) {
    result.y_map.setPaintInterval(canvas_.height() - 1 - inset, inset);
  }
  return result;
}

/// Room the outermost labels need beyond the ends of the scale, where the scale is now.
PlotLayout::BorderDist PlotLayout::borderHint(const Axis& axis) {
  const std::vector<double>& ticks = axis.metrics.div.major;
  BorderDist hint{ 0, 1 };
  if (!ticks.empty()) {
    std::size_t first = 0;
    std::size_t last = 0;
    for (std::size_t i = 1; i < ticks.size(); ++i) {
      const double position = axis.map.transform(ticks[i]);
      if (position < axis.map.transform(ticks[first])) {
        first = i;
      }
      if (position > axis.map.transform(ticks[last])) {
        last = i;
      }
    }
    const AxisSide side = axis.metrics.side;
    const double first_position = axis.map.transform(ticks[first]);
    const double last_position = axis.map.transform(ticks[last]);
    const QRectF first_label = labelRect(side, first_position, axis.metrics.label_sizes[first]);
    const QRectF last_label = labelRect(side, last_position, axis.metrics.label_sizes[last]);
    double start = 0.0;
    double end = 0.0;
    if (side == AxisSide::LEFT) {  // p2 is the top
      start = -first_label.top() - std::abs(first_position - qRound(axis.map.p2()));
      end = last_label.bottom() - std::abs(last_position - axis.map.p1());
    } else {
      start = -first_label.left() - std::abs(first_position - axis.map.p1());
      end = last_label.right() - std::abs(last_position - axis.map.p2());
    }
    hint = { roundUp(start), roundUp(end) };
  }
  return { std::max(hint.start, axis.min_border.start), std::max(hint.end, axis.min_border.end) };
}

void PlotLayout::updateMap(Axis& axis) {
  const BorderDist hint = borderHint(axis);
  const int start = std::max(hint.start, axis.border.start);
  const int end = std::max(hint.end, axis.border.end);
  const bool vertical = axis.metrics.side == AxisSide::LEFT;
  double length = (vertical ? axis.rect.height() : axis.rect.width()) - (start + end);
  if (std::abs(length) < MIN_SCALE_LENGTH) {
    length = length < 0.0 ? -MIN_SCALE_LENGTH : MIN_SCALE_LENGTH;
  }
  if (vertical) {
    axis.map.setPaintInterval(start + length, start);
  } else {
    axis.map.setPaintInterval(start, start + length);
  }
}

void PlotLayout::refreshBorder(Axis& axis) {
  const BorderDist hint = borderHint(axis);
  if (hint.start != axis.border.start || hint.end != axis.border.end) {
    axis.border = hint;
    updateMap(axis);
    dirty_ = true;
  }
}

bool PlotLayout::setMetrics(Axis& axis, AxisMetrics metrics) {
  metrics.side = axis.metrics.side;
  metrics.label_sizes.resize(metrics.div.major.size(), QSizeF(0.0, 0.0));
  if (sameMetrics(axis.metrics, metrics)) {
    return false;
  }
  axis.metrics = std::move(metrics);
  axis.map.setScaleInterval(axis.metrics.div.lower, axis.metrics.div.upper);
  updateMap(axis);
  dirty_ = true;
  return true;
}

void PlotLayout::setAxisRect(Axis& axis, const QRect& rect) {
  if (rect == axis.rect) {
    return;
  }
  const bool resized = rect.size() != axis.rect.size();
  axis.rect = rect;
  if (resized) {
    updateMap(axis);
  }
  refreshBorder(axis);
}

void PlotLayout::reserveLabelOverhang() {
  double start = 0.0;
  double end = 0.0;
  if (options_.reserve_x_label_overhang) {
    for (std::size_t i = 0; i < x_.metrics.div.major.size(); ++i) {
      const QRectF label = labelRect(AxisSide::BOTTOM, x_.map.transform(x_.metrics.div.major[i]),
                                     x_.metrics.label_sizes[i]);
      start = std::max(start, -label.left());
      end = std::max(end, label.right());
    }
  }
  x_.min_border = { roundUp(start), roundUp(end) };
}

bool PlotLayout::update() {
  if (!dirty_) {
    return false;
  }
  dirty_ = false;
  reserveLabelOverhang();

  const int bottom_size = thickness(x_);
  const int left_size = thickness(y_);
  QRectF canvas = innerRect(QRectF(rect_), left_size, bottom_size);
  QRectF x_rect(canvas.left(), canvas.bottom(), canvas.width(), bottom_size);
  QRectF y_rect(canvas.left() - left_size, canvas.top(), left_size, canvas.height());

  // The end labels of an axis may hang over into the corner beside the other axis. Where the corner
  // is too small, or there is none (top and right), an aligned canvas gives up the missing room.
  // QRectF::isValid() is false for an axis without length, which happens in a tiny plot.
  const bool align = options_.align_canvas_to_scales;
  const int offset = options_.canvas_frame + (align ? 0 : UNALIGNED_CANVAS_MARGIN);
  if (y_rect.isValid()) {
    const int bottom = offset - y_.border.end + 1;
    const double corner = x_rect.isValid() ? x_rect.height() : 0.0;
    if (align && bottom + corner < 0.0) {
      canvas.setBottom(std::min(canvas.bottom(), y_rect.bottom() + bottom + corner));
    } else if (x_rect.isValid()) {
      // Not below the ticks of the X axis: the labels of both would meet.
      y_rect.setBottom(
          std::min(y_rect.bottom() - bottom, x_rect.top() + AXIS_MARGIN + MAJOR_TICK_LENGTH));
    } else if (bottom > 0) {
      y_rect.setBottom(y_rect.bottom() - bottom);
    }
    const int top = offset - y_.border.start;
    if (align && top < 0) {
      canvas.setTop(std::max(canvas.top(), y_rect.top() - top));
    } else if (top > 0) {
      y_rect.setTop(y_rect.top() + top);
    }
  }
  if (x_rect.isValid()) {
    const int left = offset - x_.border.start;
    const double corner = y_rect.isValid() ? y_rect.width() : 0.0;
    if (align && left + corner < 0.0) {
      canvas.setLeft(std::max(canvas.left(), x_rect.left() - left - corner));
    } else if (y_rect.isValid()) {
      x_rect.setLeft(std::max(x_rect.left() + left, y_rect.left()));
    } else if (left > 0) {
      x_rect.setLeft(x_rect.left() + left);
    }
    const int right = offset - x_.border.end + 1;
    if (align && right < 0) {
      canvas.setRight(std::min(canvas.right(), x_rect.right() + right));
    } else if (right > 0) {
      x_rect.setRight(x_rect.right() - right);
    }
  }

  // The canvas is final: move the axes to it.
  if (align && y_rect.isValid()) {
    y_rect.setTop(canvas.top() - y_.border.start + options_.canvas_frame);
    y_rect.setBottom(canvas.bottom() - 1.0 + y_.border.end - options_.canvas_frame);
    y_rect.setRight(canvas.left());
  }
  if (align && x_rect.isValid()) {
    x_rect.setLeft(canvas.left() - x_.border.start + options_.canvas_frame);
    x_rect.setRight(canvas.right() - 1.0 + x_.border.end - options_.canvas_frame);
    x_rect.setTop(canvas.bottom());
  }

  if (y_.visible) {
    setAxisRect(y_, y_rect.toRect());
  }
  if (x_.visible) {
    setAxisRect(x_, x_rect.toRect());
  }
  canvas_ = canvas.toRect();
  // Two wide borders can take more than there is. A QwtPlot shows an empty canvas then, and its
  // axes keep their negative length: QWidget bounds the size of the canvas, not of a plain child.
  canvas_.setSize(canvas_.size().expandedTo(QSize(0, 0)));
  return dirty_;
}

void PlotLayout::settle(int axis_updates) {
  const auto finishPasses = [this] {
    for (int pass = 0; pass < MAX_PASSES && update(); ++pass) {
    }
  };
  finishPasses();
  // The passes can leave a border behind that no longer fits the labels, on an axis that kept its
  // place while its reserved room or its labels changed.
  for (int round = 0; round < MAX_PASSES && !settled_; ++round) {
    for (int i = 0; i < std::max(axis_updates, 1); ++i) {
      refreshBorder(y_);
      refreshBorder(x_);
    }
    settled_ = !dirty_;
    finishPasses();
  }
  dirty_ = false;
  settled_ = true;
}

}  // namespace splot
