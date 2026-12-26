// SPDX-License-Identifier: Apache-2.0
#include "splot/painter/scene_painter.h"

#include <QLoggingCategory>
#include <QPaintDevice>
#include <QPainter>

#include <array>
#include <numeric>
#include <set>
#include <string_view>

#include "pixel_path.h"
#include "symbol_stamp.h"

namespace splot {
namespace {

Q_LOGGING_CATEGORY(lcPainter, "splot.painter")

void warnOnce(const char* what) {
  thread_local std::set<std::string_view> reported;
  if (reported.insert(what).second) {
    qCWarning(lcPainter) << "not drawn as asked:" << what;
  }
}

double effectiveWidth(const QPen& pen) {
  return std::max(1.0, pen.widthF());
}

/// The length of a dash pattern, in its own unit.
double dashPeriod(const QPen& pen) {
  const QList<qreal> pattern = pen.dashPattern();
  return std::accumulate(pattern.begin(), pattern.end(), 0.0);
}

/// A pen with a custom pattern without length has no dashes to draw: it becomes a solid one.
QPen drawable(QPen pen) {
  if (pen.style() == Qt::CustomDashLine && !(dashPeriod(pen) > 0.0)) {
    pen.setStyle(Qt::SolidLine);
  }
  return pen;
}

bool isDashed(const QPen& pen) {
  return pen.style() != Qt::SolidLine && pen.style() != Qt::NoPen;
}

/// `symbol` has something to draw.
bool isDrawn(const SceneSymbol& symbol) {
  return symbol.style != SceneSymbol::Style::None && !symbol.size.isEmpty();
}

/// `rect` and what a line of `pen` just outside of it can reach.
QRectF strokeBounds(const QRectF& rect, const QPen& pen) {
  const double width = effectiveWidth(pen);
  return rect.adjusted(-width, -width, width, width);
}

/// How a dash pattern advances along a path, for a painter that is not scaled.
class DashMeter {
public:
  DashMeter(const QPainter& painter, const QPen& pen) : pen_(pen) {
    const double ratio = painter.device()->devicePixelRatio();
    const double device_width = pen.widthF() * (pen.isCosmetic() ? 1.0 : ratio);
    thin_ = device_width <= 1.0;
    unit_ = std::max(1.0, device_width) / ratio;
    period_ = dashPeriod(pen);
  }

  /// In logical pixels. Qt counts the dashes of a line up to one device pixel wide in pixels drawn,
  /// not by length. For an aliased one this is a few pixels off after many corners.
  double length(const QPointF& from, const QPointF& to) const {
    const QPointF delta = to - from;
    return thin_ ? std::max(std::abs(delta.x()), std::abs(delta.y())) :
                   std::hypot(delta.x(), delta.y());
  }

  /// Sets the painter's pen so that its dashes start `length` into the pattern.
  void setPhase(QPainter& painter, double length) const {
    QPen shifted = pen_;
    shifted.setDashOffset(pen_.dashOffset() + std::fmod(length / unit_, period_));
    painter.setPen(shifted);
  }

private:
  const QPen pen_;
  bool thin_ = false;
  double unit_ = 1.0;  ///< Of the pattern, in logical pixels.
  double period_ = 0.0;
};

/// Draws a solid path in short pieces: Qt's raster engine strokes a long antialiased polyline much
/// slower. The length is Qwt's, because neighbour pieces blend twice where they meet.
class SolidStroke {
public:
  explicit SolidStroke(QPainter& painter) : painter_(painter) {
  }

  void add(const QPointF& point) {
    points_[count_++] = point;
    if (count_ == points_.size()) {
      painter_.drawPolyline(points_.data(), static_cast<int>(count_));
      points_[0] = point;
      count_ = 1;
    }
  }

  void finish() {
    if (count_ > 1U) {
      painter_.drawPolyline(points_.data(), static_cast<int>(count_));
    }
    count_ = 0;
  }

private:
  QPainter& painter_;
  std::array<QPointF, 7> points_;
  std::size_t count_ = 0;
};

/// SolidStroke behind the four edges of a rectangle.
class ClippedStroke {
public:
  ClippedStroke(QPainter& painter, const QRectF& bounds)
    : stroke_(painter)
    , bottom_(bounds, stroke_)
    , top_(bounds, bottom_)
    , right_(bounds, top_)
    , left_(bounds, right_) {
  }

  void add(const QPointF& point) {
    left_.add(point);
  }

  void finish() {
    left_.finish();
  }

private:
  using Bottom = EdgeClipper<Qt::BottomEdge, SolidStroke>;
  using Top = EdgeClipper<Qt::TopEdge, Bottom>;
  using Right = EdgeClipper<Qt::RightEdge, Top>;
  using Left = EdgeClipper<Qt::LeftEdge, Right>;

  SolidStroke stroke_;
  Bottom bottom_;
  Top top_;
  Right right_;
  Left left_;
};

/// Draws the visible parts of a dashed path. Its pattern starts at the first point that is drawn,
/// so the dashes move along the curve when the view moves. The pieces after it continue the
/// pattern, also behind a part that is not visible.
class DashedStroke {
public:
  DashedStroke(QPainter& painter, const QPen& pen, const QRectF& bounds)
    : painter_(painter), dashes_(painter, pen), bounds_(bounds) {
  }

  void add(const QPointF& point) {
    if (active_) {
      addSegment(previous_, point);
    }
    active_ = true;
    previous_ = point;
  }

  void finish() {
    flush();
    active_ = started_ = false;
    length_ = 0.0;
  }

private:
  void addSegment(const QPointF& from, const QPointF& to) {
    const auto visible = clipSegment(bounds_, { from, to });
    if (!visible && !started_) {
      return;
    }
    const QPointF begin = started_ ? from : visible->from;
    started_ = true;
    if (visible) {
      if (count_ == 0U || visible->from != from) {
        flush();
        start_ = length_ + dashes_.length(begin, visible->from);
        points_[count_++] = visible->from;
      }
      points_[count_++] = visible->to;
    }
    length_ += dashes_.length(begin, to);
    if (!visible || visible->to != to) {
      flush();
    } else if (count_ == points_.size()) {
      flush();
      start_ = length_;
      points_[count_++] = to;
    }
  }

  void flush() {
    if (count_ > 1U) {
      dashes_.setPhase(painter_, start_);
      painter_.drawPolyline(points_.data(), static_cast<int>(count_));
    }
    count_ = 0;
  }

  QPainter& painter_;
  const DashMeter dashes_;
  const QRectF bounds_;
  bool active_ = false;
  bool started_ = false;  ///< A part of the path was visible.
  QPointF previous_;
  double length_ = 0.0;  ///< Of the path from its first visible point to previous_.
  double start_ = 0.0;   ///< The same to points_[0].
  std::array<QPointF, 64> points_;
  std::size_t count_ = 0;
};

/// Draws points in batches.
class DotBatch {
public:
  explicit DotBatch(QPainter& painter) : painter_(painter) {
  }

  void add(const QPointF& point) {
    points_[count_++] = point;
    if (count_ == points_.size()) {
      flush();
    }
  }

  void flush() {
    painter_.drawPoints(points_.data(), static_cast<int>(count_));
    count_ = 0;
  }

private:
  QPainter& painter_;
  std::array<QPointF, 1024> points_;
  std::size_t count_ = 0;
};

bool isSorted(const SeriesData& series) {
  if (const std::optional<bool> known = series.sortedInX()) {
    return *known;
  }
  const std::optional<std::uint64_t> revision = series.contentRevision();
  if (!revision) {
    return isSortedInX(series);
  }
  struct Entry {
    std::optional<std::uint64_t> revision;
    bool sorted = false;
  };
  thread_local std::array<Entry, 256> cache;
  Entry& entry = cache[*revision % cache.size()];
  if (entry.revision != revision) {
    entry = { revision, isSortedInX(series) };
  }
  return entry.sorted;
}

class CurvePainter {
public:
  CurvePainter(QPainter& painter, const Scene& scene, const SceneCurve& curve)
    : painter_(painter)
    , curve_(curve)
    , pen_(drawable(curve.pen))
    , series_(*curve.series)
    , contents_(scene.contents)
    , bounds_(strokeBounds(scene.contents, curve.pen))
    , x_map_(scene.x_map)
    , y_map_(scene.y_map)
    , all_{ 0, series_.size() }
    , sorted_(isSorted(series_))
    // One pixel more: a sample beside the bounds can be rounded into them.
    , visible_(sorted_ ?
                   visibleRange(series_, x_map_, bounds_.left() - 1.0, bounds_.right() + 1.0) :
                   all_) {
  }

  void paint() {
    if (pen_.style() != Qt::NoPen) {
      painter_.setPen(pen_);
      switch (curve_.style) {
        case SceneCurve::Style::Lines:
          drawPath(false);
          if (curve_.dot_width > 0.0) {
            QPen square = pen_;
            square.setWidthF(curve_.dot_width);
            square.setCapStyle(Qt::SquareCap);
            drawDots(square, false);
          }
          break;
        case SceneCurve::Style::Steps:
          drawPath(true);
          break;
        case SceneCurve::Style::Sticks:
          drawSticks();
          break;
        case SceneCurve::Style::Dots:
          // Aliased dots of an opaque colour are rounded first: Qwt filters them as symbols.
          drawDots(pen_, curve_.antialiased || pen_.color().alpha() != 255);
          break;
        case SceneCurve::Style::None:
        case SceneCurve::Style::Unsupported:
          break;
      }
    }
    if (isDrawn(curve_.symbol)) {
      painter_.setRenderHint(QPainter::Antialiasing, curve_.antialiased);  // sticks turn it off
      const SymbolStamp stamp(curve_.symbol, pen_.color(), painter_);
      forEachPixel(false, [&](const QPointF& pixel) { stamp.draw(painter_, pixel); });
    }
  }

private:
  /// Calls on_point with the canvas position of each sample, on_gap for one that has none.
  template <class OnPoint, class OnGap>
  void forEachSample(IndexRange range, const OnPoint& on_point, const OnGap& on_gap) const {
    const ScaleMap x_map = x_map_;
    const ScaleMap y_map = y_map_;
    for (std::size_t i = range.begin; i < range.end; ++i) {
      const QPointF sample = series_.sample(i);
      const QPointF position(x_map.transform(sample.x()), y_map.transform(sample.y()));
      if (isFinite(sample) && !std::isnan(position.x()) && !std::isnan(position.y())) {
        on_point(position);
      } else {
        on_gap();
      }
    }
  }

  /// Calls on_pixel for each pixel of the canvas with samples, once. Qwt decides what is on the
  /// canvas before rounding for antialiased or translucent Dots, after it for the others.
  template <class OnPixel>
  void forEachPixel(bool test_before_rounding, const OnPixel& on_pixel) const {
    PixelSet drawn(contents_.toAlignedRect().adjusted(0, 0, test_before_rounding ? 1 : 0,
                                                      test_before_rounding ? 1 : 0));
    forEachSample(
        visible_,
        [&](const QPointF& position) {
          if (test_before_rounding && !contents_.contains(position)) {
            return;
          }
          const QPointF pixel = roundToPixel(position);
          if (drawn.insert(pixel)) {
            on_pixel(pixel);
          }
        },
        [] {});
  }

  void drawDots(const QPen& pen, bool test_before_rounding) {
    painter_.setPen(pen);
    DotBatch dots(painter_);
    forEachPixel(test_before_rounding, [&](const QPointF& pixel) { dots.add(pixel); });
    dots.flush();
  }

  void drawPath(bool steps) {
    if (isDashed(pen_)) {
      DashedStroke stroke(painter_, pen_, bounds_);
      reducePath(steps, stroke);
    } else {
      ClippedStroke stroke(painter_, bounds_);
      reducePath(steps, stroke);
    }
  }

  template <class Stroke>
  void reducePath(bool steps, Stroke& stroke) {
    // Rows first where the curve runs along X: a flat stretch becomes one segment.
    if (sorted_) {
      RunMerger<Qt::Vertical, Stroke> columns(stroke);
      RunMerger<Qt::Horizontal, decltype(columns)> rows(columns);
      feedPath(steps, rows);
    } else {
      RunMerger<Qt::Horizontal, Stroke> rows(stroke);
      RunMerger<Qt::Vertical, decltype(rows)> columns(rows);
      feedPath(steps, columns);
    }
  }

  template <class First>
  void feedPath(bool steps, First& first) {
    if (!steps) {
      forEachSample(
          visible_, [&](const QPointF& position) { first.add(roundToPixel(position)); },
          [&] { first.finish(); });
    } else {
      const bool rise_first = (curve_.orientation == Qt::Vertical) != curve_.steps_inverted;
      std::optional<QPointF> previous;
      forEachSample(
          visible_,
          [&](const QPointF& position) {
            const QPointF pixel = roundToPixel(position);
            if (previous) {
              first.add(rise_first ? QPointF(previous->x(), pixel.y()) :
                                     QPointF(pixel.x(), previous->y()));
            }
            first.add(pixel);
            previous = pixel;
          },
          [&] {
            first.finish();
            previous.reset();
          });
    }
    first.finish();
  }

  /// Sticks on one pixel line all start at the baseline: the longest one to each side covers them.
  void drawSticks() {
    painter_.setRenderHint(QPainter::Antialiasing, false);
    const bool vertical = curve_.orientation == Qt::Vertical;
    const double base = roundToPixel((vertical ? y_map_ : x_map_).transform(curve_.baseline));
    if (std::isnan(base)) {
      return;
    }
    std::optional<double> line;
    double low = base;
    double high = base;
    const auto flush = [&] {
      if (line) {
        if (low < base || high == base) {
          drawStick(vertical, *line, base, low);
        }
        if (high > base) {
          drawStick(vertical, *line, base, high);
        }
      }
    };
    // All samples for horizontal sticks: the stick of a sample beside the canvas can cross it.
    forEachSample(
        vertical ? visible_ : all_,
        [&](const QPointF& position) {
          const QPointF pixel = roundToPixel(position);
          const double across = vertical ? pixel.x() : pixel.y();
          const double end = vertical ? pixel.y() : pixel.x();
          if (line != across) {
            flush();
            line = across;
            low = high = base;
          }
          low = std::min(low, end);
          high = std::max(high, end);
        },
        [] {});
    flush();
  }

  void drawStick(bool vertical, double line, double base, double end) {
    const QPointF from = vertical ? QPointF(line, base) : QPointF(base, line);
    const QPointF to = vertical ? QPointF(line, end) : QPointF(end, line);
    const auto visible = clipSegment(bounds_, { from, to });
    if (!visible) {
      return;
    }
    if (isDashed(pen_)) {
      const DashMeter dashes(painter_, pen_);
      dashes.setPhase(painter_, dashes.length(from, visible->from));
    }
    painter_.drawLine(visible->from, visible->to);
  }

  QPainter& painter_;
  const SceneCurve& curve_;
  const QPen pen_;
  const SeriesData& series_;
  const QRectF contents_;
  const QRectF bounds_;  ///< The contents and the reach of the pen.
  const ScaleMap x_map_;
  const ScaleMap y_map_;
  const IndexRange all_;
  const bool sorted_;         ///< In X.
  const IndexRange visible_;  ///< The samples that can touch the canvas.
};

void paintItem(QPainter& painter, const Scene& scene, const SceneCurve& curve) {
  if (curve.series == nullptr || curve.series->size() == 0U) {
    return;
  }
  if (curve.style == SceneCurve::Style::Unsupported) {
    warnOnce("curve style (only its symbols are drawn)");
  }
  if (curve.area_brush.style() != Qt::NoBrush) {
    warnOnce("curve area brush (the area is not filled)");
  }
  if (curve.fitted) {
    warnOnce("fitted curve (drawn through straight lines)");
  }
  if (curve.symbol.style == SceneSymbol::Style::Unsupported) {
    warnOnce("symbol style (drawn as a square)");
  }
  CurvePainter(painter, scene, curve).paint();
}

/// A line across the canvas at one pixel; nothing when it is not on the canvas.
void drawAcross(QPainter& painter, const QRectF& contents, Qt::Orientation line, double position,
                double reach) {
  const double pixel = roundToPixel(position);
  const double right = contents.right() - 1.0;
  const double bottom = contents.bottom() - 1.0;
  if (line == Qt::Vertical) {
    if (pixel >= contents.left() - reach && pixel <= right + reach) {
      painter.drawLine(QPointF(pixel, contents.top()), QPointF(pixel, bottom));
    }
  } else if (pixel >= contents.top() - reach && pixel <= bottom + reach) {
    painter.drawLine(QPointF(contents.left(), pixel), QPointF(right, pixel));
  }
}

void paintItem(QPainter& painter, const Scene& scene, const SceneGrid& grid) {
  const auto draw_ticks = [&](Qt::Orientation line, const std::vector<double>& ticks) {
    const ScaleMap& map = line == Qt::Vertical ? scene.x_map : scene.y_map;
    for (const double tick : ticks) {
      drawAcross(painter, scene.contents, line, map.transform(tick), 0.0);
    }
  };
  const auto set_pen = [&painter](QPen pen) {
    pen.setCapStyle(Qt::FlatCap);
    painter.setPen(drawable(pen));
  };
  set_pen(grid.minor_pen);
  if (grid.x_major && grid.x_minor) {
    draw_ticks(Qt::Vertical, scene.x_div.minor);
    draw_ticks(Qt::Vertical, scene.x_div.medium);
  }
  if (grid.y_major && grid.y_minor) {
    draw_ticks(Qt::Horizontal, scene.y_div.minor);
    draw_ticks(Qt::Horizontal, scene.y_div.medium);
  }
  set_pen(grid.major_pen);
  if (grid.x_major) {
    draw_ticks(Qt::Vertical, scene.x_div.major);
  }
  if (grid.y_major) {
    draw_ticks(Qt::Horizontal, scene.y_div.major);
  }
}

void paintItem(QPainter& painter, const Scene& scene, const SceneMarker& marker) {
  using LineStyle = SceneMarker::LineStyle;
  const QPointF position(scene.x_map.transform(marker.position.x()),
                         scene.y_map.transform(marker.position.y()));
  const double reach = effectiveWidth(marker.line_pen);
  painter.setPen(drawable(marker.line_pen));
  if (marker.line_style == LineStyle::HLine || marker.line_style == LineStyle::Cross) {
    drawAcross(painter, scene.contents, Qt::Horizontal, position.y(), reach);
  }
  if (marker.line_style == LineStyle::VLine || marker.line_style == LineStyle::Cross) {
    drawAcross(painter, scene.contents, Qt::Vertical, position.x(), reach);
  }
  const SceneSymbol& symbol = marker.symbol;
  if (!isDrawn(symbol)) {
    return;
  }
  if (symbol.style == SceneSymbol::Style::Unsupported) {
    warnOnce("symbol style (drawn as a square)");
  }
  const QSizeF size = symbol.size;
  // QRectF::contains() is true for NaN.
  if (isFinite(position) &&
      scene.contents.adjusted(-size.width(), -size.height(), size.width(), size.height())
          .contains(position)) {
    SymbolStamp(symbol, marker.line_pen.color(), painter).draw(painter, roundToPixel(position));
  }
}

void paintItem(QPainter& painter, const Scene& scene, const ScenePaintedItem& item) {
  painter.setFont(scene.font);
  painter.setPen(QPen());
  painter.setBrush(Qt::NoBrush);
  item.draw(&painter);
}

}  // namespace

void paintScene(QPainter& painter, const Scene& scene) {
  if (!scene.contents.isValid()) {  // a canvas smaller than its frame
    return;
  }
  painter.save();
  painter.setClipRect(scene.contents, Qt::IntersectClip);
  painter.fillRect(scene.contents, scene.background);
  for (const SceneItem& scene_item : scene.items) {
    painter.save();
    std::visit(
        [&](const auto& item) {
          painter.setRenderHint(QPainter::Antialiasing, item.antialiased);
          paintItem(painter, scene, item);
        },
        scene_item);
    painter.restore();
  }
  painter.restore();
}

}  // namespace splot
