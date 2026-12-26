// SPDX-License-Identifier: Apache-2.0
#include "splot/plot/plot.h"

#include <QCoreApplication>
#include <QEvent>
#include <QMetaObject>

#include <utility>

#include "splot/plot/raster_canvas.h"

namespace splot {

namespace {

// About how many major ticks an axis gets, and into how many steps the minor ones divide them.
constexpr int MAX_MAJOR_STEPS = 8;
constexpr int MAX_MINOR_STEPS_PER_MAJOR = 5;

bool samePixels(const ScaleMap& a, const ScaleMap& b) {
  return a.p1() == b.p1() && a.p2() == b.p2();
}

}  // namespace

Plot::Plot(QWidget* parent) : QWidget(parent) {
  setAttribute(Qt::WA_StyledBackground);
  axes_[X_AXIS].widget = new AxisWidget(AxisSide::BOTTOM, this);
  axes_[Y_AXIS].widget = new AxisWidget(AxisSide::LEFT, this);
  canvas_ = new RasterCanvas(this);
}

Plot::~Plot() {
  delete canvas_;
}

void Plot::setRange(Axis axis, double v1, double v2) {
  setRange(axis, v1, v2, 0.0);
}

void Plot::setRange(Axis axis, double v1, double v2, double step) {
  AxisState& state = axes_[axis];
  state.v1 = v1;
  state.v2 = v2;
  state.step = step;
  state.pending = true;
  if (auto_replot_) {
    replot();
  }
}

void Plot::setTimeFormat(Axis axis, TimeLabelFormat format) {
  AxisState& state = axes_[axis];
  state.engine = TimeScaleEngine(format);
  state.pending = true;
  state.widget->setLabels([format](double value, const ScaleDiv& division) {
    return timeTickLabel(value, division, format);
  });
  if (auto_replot_) {
    replot();
  }
}

const ScaleDiv& Plot::division(Axis axis) const {
  return axes_[axis].widget->division();
}

ScaleMap Plot::scaleMap(Axis axis) const {
  ScaleMap map = axis == X_AXIS ? geometry_.x_map : geometry_.y_map;
  map.setScaleInterval(division(axis).lower, division(axis).upper);
  return map;
}

AxisWidget* Plot::axisWidget(Axis axis) const {
  return axes_[axis].widget;
}

void Plot::setAxisVisible(Axis axis, bool visible) {
  axes_[axis].widget->setVisible(visible);
  layout_.setAxisVisible(axis == X_AXIS ? AxisSide::BOTTOM : AxisSide::LEFT, visible);
  updateLayout();
}

void Plot::setLayoutOptions(const LayoutOptions& options) {
  options_ = options;
  updateLayout();
}

QWidget* Plot::canvas() const {
  return canvas_;
}

void Plot::setCanvas(QWidget* canvas) {
  if (canvas == nullptr || canvas == canvas_) {
    return;
  }
  delete canvas_;
  canvas_ = canvas;
  canvas->setParent(this);
  canvas->show();
  updateLayout();
}

bool Plot::autoReplot() const {
  return auto_replot_;
}

void Plot::setAutoReplot(bool on) {
  auto_replot_ = on;
}

void Plot::updateAxes() {
  for (const Axis axis : { Y_AXIS, X_AXIS }) {
    AxisState& state = axes_[axis];
    if (std::exchange(state.pending, false)) {
      const ScaleDiv div = state.engine.divideScale(state.v1, state.v2, MAX_MAJOR_STEPS,
                                                    MAX_MINOR_STEPS_PER_MAJOR, state.step);
      if (!(div == state.widget->division())) {
        state.widget->setDivision(div);
        emit divisionChanged(axis);
      }
    }
  }
  layout_.setAxes(axes_[X_AXIS].widget->metrics(), axes_[Y_AXIS].widget->metrics());
}

void Plot::updateLayout() {
  prepareLayout();
  if (layout_.update()) {
    QCoreApplication::postEvent(this, new QEvent(QEvent::LayoutRequest));
  }
  if (applyLayout()) {
    repaintCanvas();
  }
}

void Plot::prepareLayout() {
  AxisWidget* x_axis = axes_[X_AXIS].widget;
  AxisWidget* y_axis = axes_[Y_AXIS].widget;
  LayoutOptions options = options_;
  options.canvas_frame = canvas_->contentsMargins().left();
  layout_.setOptions(options);
  layout_.setRect(contentsRect());
  if (!x_axis->isMeasured() || !y_axis->isMeasured()) {
    layout_.setAxes(x_axis->metrics(), y_axis->metrics());
  }
}

bool Plot::applyLayout() {
  AxisWidget* x_axis = axes_[X_AXIS].widget;
  AxisWidget* y_axis = axes_[Y_AXIS].widget;
  const PlotGeometry old = std::exchange(geometry_, layout_.geometry());
  y_axis->setGeometry(geometry_.y_axis);
  y_axis->setScaleMap(geometry_.y_axis_map);
  x_axis->setGeometry(geometry_.x_axis);
  x_axis->setScaleMap(geometry_.x_axis_map);
  canvas_->setGeometry(geometry_.canvas);
  return !samePixels(old.x_map, geometry_.x_map) || !samePixels(old.y_map, geometry_.y_map);
}

void Plot::repaintCanvas() {
  if (canvas_->metaObject()->indexOfMethod("replot()") >= 0) {
    QMetaObject::invokeMethod(canvas_, "replot", Qt::DirectConnection);
  } else {
    canvas_->update();
  }
}

void Plot::replot() {
  const bool auto_replot = std::exchange(auto_replot_, false);
  updateAxes();
  prepareLayout();
  layout_.settle();
  applyLayout();
  beforeCanvasPaint();
  repaintCanvas();
  auto_replot_ = auto_replot;
}

bool Plot::event(QEvent* event) {
  const bool handled = QWidget::event(event);
  if (event->type() == QEvent::LayoutRequest) {
    prepareLayout();
    layout_.settle();
    if (applyLayout()) {
      repaintCanvas();
    }
  } else if (event->type() == QEvent::ContentsRectChange) {
    updateLayout();
  } else if (event->type() == QEvent::PolishRequest) {
    replot();  // so that a plot is complete when it is first shown, whatever its owner called
  }
  return handled;
}

void Plot::resizeEvent(QResizeEvent* event) {
  QWidget::resizeEvent(event);
  updateLayout();
}

}  // namespace splot
