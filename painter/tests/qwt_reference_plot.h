// SPDX-License-Identifier: Apache-2.0
// A QwtPlot that shows a splot::Scene the way PlotJuggler 4 sets Qwt up. TEST ONLY.
#pragma once

#include <qwt_painter.h>
#include <qwt_plot.h>
#include <qwt_plot_canvas.h>
#include <qwt_plot_curve.h>
#include <qwt_plot_grid.h>
#include <qwt_plot_item.h>
#include <qwt_plot_layout.h>
#include <qwt_plot_marker.h>
#include <qwt_point_mapper.h>
#include <qwt_scale_div.h>
#include <qwt_scale_map.h>
#include <qwt_symbol.h>

#include <QImage>
#include <QList>
#include <QPainter>
#include <QPixmap>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <utility>
#include <variant>
#include <vector>

#include "splot/scene/scene.h"

namespace splot {

/// The painting of PlotJuggler's PlotCurve, which is what PlotJuggler shows today: Qwt's, one
/// finite run at a time, without int rounding for far samples, and square dots over the line. On
/// purpose not shared with the library under test.
class JugglerCurve : public QwtPlotCurve {
public:
  double dot_width = 0.0;
  bool always_rounded = false;  ///< Not PlotJuggler: rounds as if every sample were near.

protected:
  void drawCurve(QPainter* painter, int style, const QwtScaleMap& x_map, const QwtScaleMap& y_map,
                 const QRectF& canvas, int from, int to) const override {
    int begin = -1;
    for (int i = from; i <= to + 1; ++i) {
      const QPointF point = i <= to ? sample(i) : QPointF(qQNaN(), qQNaN());
      const bool finite = std::isfinite(point.x()) && std::isfinite(point.y());
      if (finite && begin < 0) {
        begin = i;
      } else if (!finite && begin >= 0) {
        drawRun(painter, style, x_map, y_map, canvas, begin, i - 1);
        begin = -1;
      }
    }
  }

private:
  bool isIntSafe(int style, const QwtScaleMap& x_map, const QwtScaleMap& y_map, int from,
                 int to) const {
    constexpr double LIMIT = std::numeric_limits<int>::max() / 2.0;
    const auto safe = [&](double x, double y) {
      return std::abs(x_map.transform(x)) < LIMIT && std::abs(y_map.transform(y)) < LIMIT;
    };
    if (style == Sticks && !safe(baseline(), baseline())) {
      return false;
    }
    for (int i = from; i <= to; ++i) {
      const QPointF point = sample(i);
      if (!safe(point.x(), point.y())) {
        return false;
      }
    }
    return true;
  }

  void drawRun(QPainter* painter, int style, const QwtScaleMap& x_map, const QwtScaleMap& y_map,
               const QRectF& canvas, int from, int to) const {
    const bool int_safe = always_rounded || isIntSafe(style, x_map, y_map, from, to);
    if (int_safe) {
      QwtPlotCurve::drawCurve(painter, style, x_map, y_map, canvas, from, to);
    } else if (style == Lines) {
      auto* self = const_cast<JugglerCurve*>(this);
      self->setPaintAttribute(FilterPointsAggressive, false);
      QwtPlotCurve::drawCurve(painter, style, x_map, y_map, canvas, from, to);
      self->setPaintAttribute(FilterPointsAggressive, true);
    } else {
      QwtPainter::setRoundingAlignment(false);
      QwtPlotCurve::drawCurve(painter, style, x_map, y_map, canvas, from, to);
      QwtPainter::setRoundingAlignment(true);
    }
    if (style != Lines || dot_width <= 0.0) {
      return;
    }
    const QPen line_pen = painter->pen();
    QPen dot_pen = line_pen;
    dot_pen.setWidthF(dot_width);
    dot_pen.setCapStyle(Qt::SquareCap);
    painter->setPen(dot_pen);
    QwtPointMapper mapper;
    mapper.setBoundingRect(canvas);
    mapper.setFlag(QwtPointMapper::RoundPoints, true);
    mapper.setFlag(QwtPointMapper::WeedOutPoints, int_safe);
    QwtPainter::drawPoints(painter, mapper.toPointsF(x_map, y_map, data(), from, to));
    painter->setPen(line_pen);
  }
};

/// An item that paints itself, as PlotJuggler's legend and marker bands.
class JugglerItem : public QwtPlotItem {
public:
  explicit JugglerItem(std::function<void(QPainter*)> draw_function)
    : draw_(std::move(draw_function)) {
  }
  void draw(QPainter* painter, const QwtScaleMap& /*x_map*/, const QwtScaleMap& /*y_map*/,
            const QRectF& /*canvas*/) const override {
    draw_(painter);
  }

private:
  std::function<void(QPainter*)> draw_;
};

class SeriesView : public QwtSeriesData<QPointF> {
public:
  explicit SeriesView(std::shared_ptr<const SeriesData> series) : series_(std::move(series)) {
  }
  size_t size() const override {
    return series_->size();
  }
  QPointF sample(size_t index) const override {
    return series_->sample(index);
  }
  QRectF boundingRect() const override {
    return { 0, 0, 1, 1 };  // the scales of the test are fixed
  }

private:
  std::shared_ptr<const SeriesData> series_;
};

inline QwtSymbol* referenceSymbol(const SceneSymbol& symbol, bool cached) {
  using Style = SceneSymbol::Style;
  const auto style = [&] {
    switch (symbol.style) {
      case Style::Ellipse:
        return QwtSymbol::Ellipse;
      case Style::Rect:
        return QwtSymbol::Rect;
      case Style::Diamond:
        return QwtSymbol::Diamond;
      case Style::UpTriangle:
        return QwtSymbol::UTriangle;
      case Style::DownTriangle:
        return QwtSymbol::DTriangle;
      case Style::LeftTriangle:
        return QwtSymbol::LTriangle;
      case Style::RightTriangle:
        return QwtSymbol::RTriangle;
      case Style::Hexagon:
        return QwtSymbol::Hexagon;
      case Style::Cross:
        return QwtSymbol::Cross;
      case Style::XCross:
        return QwtSymbol::XCross;
      case Style::HLine:
        return QwtSymbol::HLine;
      case Style::VLine:
        return QwtSymbol::VLine;
      case Style::Star:
        return QwtSymbol::Star1;
      case Style::None:
      case Style::Unsupported:
        break;
    }
    return QwtSymbol::NoSymbol;
  }();
  auto* result = new QwtSymbol(style, symbol.brush, symbol.pen, symbol.size);
  result->setCachePolicy(cached ? QwtSymbol::AutoCache : QwtSymbol::NoCache);
  return result;
}

struct ReferenceOptions {
  bool cached_symbols = true;   ///< As Qwt does; the pixmap can cut off the tips of a symbol.
  bool always_rounded = false;  ///< See JugglerCurve.
};

class ReferencePlot {
public:
  /// Reads the items and the scale intervals of `scene` and fills in the rest: contents, paint
  /// intervals and ticks.
  explicit ReferencePlot(Scene& scene, const QSize& size, const ReferenceOptions& options = {})
    : options_(options) {
    plot_.setAutoReplot(false);
    auto* canvas = new QwtPlotCanvas();
    canvas->setFrameStyle(QFrame::Box | QFrame::Plain);
    canvas->setLineWidth(1);
    canvas->setPaintAttribute(QwtPlotCanvas::BackingStore, true);
    plot_.setCanvas(canvas);
    plot_.setCanvasBackground(scene.background);
    plot_.setAxisScale(QwtPlot::xBottom, scene.x_map.s1(), scene.x_map.s2());
    plot_.setAxisScale(QwtPlot::yLeft, scene.y_map.s1(), scene.y_map.s2());
    // Without axes nothing but size() decides where the canvas is.
    plot_.setAxisVisible(QwtPlot::xBottom, false);
    plot_.setAxisVisible(QwtPlot::yLeft, false);
    double z = 0.0;
    for (const SceneItem& scene_item : scene.items) {
      QwtPlotItem* item =
          std::visit([this](const auto& description) { return makeItem(description); }, scene_item);
      item->setRenderHint(
          QwtPlotItem::RenderAntialiased,
          std::visit([](const auto& description) { return description.antialiased; }, scene_item));
      item->setZ(z++);
      item->attach(&plot_);
    }
    plot_.resize(size);
    plot_.replot();
    plot_.updateLayout();
    fillScene(scene);
  }

  QSize canvasSize() const {
    return plot_.canvas()->size();
  }

  /// What PlotJuggler shows: a new painting of the canvas, not its backing store.
  QImage render() {
    qobject_cast<QwtPlotCanvas*>(plot_.canvas())->invalidateBackingStore();
    return plot_.canvas()->grab().toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
  }

  /// The same items without what happens to them at the border of the canvas: painted on an image
  /// that reaches one canvas further on each side, dashed curves in one piece and not clipped.
  QImage renderWide() const {
    const QSize size = canvasSize();
    QImage image(3 * size, QImage::Format_ARGB32_Premultiplied);
    image.fill(plot_.canvasBackground().color());
    QPainter painter(&image);
    painter.translate(size.width(), size.height());
    for (QwtPlotItem* item : plot_.itemList()) {
      auto* curve = dynamic_cast<QwtPlotCurve*>(item);
      const bool dashed = curve != nullptr && curve->pen().style() != Qt::SolidLine;
      if (dashed) {
        curve->setPaintAttribute(QwtPlotCurve::ClipPolygons, false);
        QwtPainter::setPolylineSplitting(false);
      }
      painter.save();
      painter.setRenderHint(QPainter::Antialiasing,
                            item->testRenderHint(QwtPlotItem::RenderAntialiased));
      item->draw(&painter, plot_.canvasMap(QwtPlot::xBottom), plot_.canvasMap(QwtPlot::yLeft),
                 plot_.canvas()->contentsRect());
      painter.restore();
      QwtPainter::setPolylineSplitting(true);
    }
    painter.end();
    return image.copy(QRect(QPoint(size.width(), size.height()), size));
  }

private:
  QwtPlotItem* makeItem(const SceneCurve& curve) {
    auto* item = new JugglerCurve();
    item->setPaintAttribute(QwtPlotCurve::ClipPolygons, true);
    item->setPaintAttribute(QwtPlotCurve::FilterPointsAggressive, true);
    item->setData(new SeriesView(curve.series));
    item->setPen(curve.pen);
    item->setStyle(curve.style == SceneCurve::Style::Lines  ? QwtPlotCurve::Lines :
                   curve.style == SceneCurve::Style::Sticks ? QwtPlotCurve::Sticks :
                   curve.style == SceneCurve::Style::Steps  ? QwtPlotCurve::Steps :
                   curve.style == SceneCurve::Style::Dots   ? QwtPlotCurve::Dots :
                                                              QwtPlotCurve::NoCurve);
    item->setCurveAttribute(QwtPlotCurve::Inverted, curve.steps_inverted);
    item->setOrientation(curve.orientation);
    item->setBaseline(curve.baseline);
    item->dot_width = curve.dot_width;
    item->always_rounded = options_.always_rounded;
    if (curve.symbol.style != SceneSymbol::Style::None) {
      item->setSymbol(referenceSymbol(curve.symbol, options_.cached_symbols));
    }
    return item;
  }

  QwtPlotItem* makeItem(const SceneGrid& grid) {
    auto* item = new QwtPlotGrid();
    item->enableX(grid.x_major);
    item->enableXMin(grid.x_minor);
    item->enableY(grid.y_major);
    item->enableYMin(grid.y_minor);
    item->setMajorPen(grid.major_pen);
    item->setMinorPen(grid.minor_pen);
    return item;
  }

  QwtPlotItem* makeItem(const SceneMarker& marker) {
    using LineStyle = SceneMarker::LineStyle;
    auto* item = new QwtPlotMarker();
    item->setLineStyle(marker.line_style == LineStyle::HLine ? QwtPlotMarker::HLine :
                       marker.line_style == LineStyle::VLine ? QwtPlotMarker::VLine :
                       marker.line_style == LineStyle::Cross ? QwtPlotMarker::Cross :
                                                               QwtPlotMarker::NoLine);
    item->setLinePen(marker.line_pen);
    item->setValue(marker.position);
    if (marker.symbol.style != SceneSymbol::Style::None) {
      item->setSymbol(referenceSymbol(marker.symbol, options_.cached_symbols));
    }
    return item;
  }

  QwtPlotItem* makeItem(const ScenePaintedItem& painted) {
    return new JugglerItem(painted.draw);
  }

  void fillScene(Scene& scene) const {
    scene.contents = plot_.canvas()->contentsRect();
    scene.font = plot_.canvas()->font();
    const auto fill = [this](QwtAxisId axis, ScaleMap& map, ScaleDiv& div) {
      const QwtScaleMap source = plot_.canvasMap(axis);
      map.setScaleInterval(source.s1(), source.s2());
      map.setPaintInterval(source.p1(), source.p2());
      const QwtScaleDiv& ticks = plot_.axisScaleDiv(axis);
      const auto copy = [&ticks](int type) {
        const QList<double> values = ticks.ticks(type);
        return std::vector<double>(values.begin(), values.end());
      };
      div.lower = ticks.lowerBound();
      div.upper = ticks.upperBound();
      div.minor = copy(QwtScaleDiv::MinorTick);
      div.medium = copy(QwtScaleDiv::MediumTick);
      div.major = copy(QwtScaleDiv::MajorTick);
    };
    fill(QwtPlot::xBottom, scene.x_map, scene.x_div);
    fill(QwtPlot::yLeft, scene.y_map, scene.y_div);
  }

  QwtPlot plot_;
  const ReferenceOptions options_;
};

}  // namespace splot
