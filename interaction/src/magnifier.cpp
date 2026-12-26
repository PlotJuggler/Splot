// SPDX-License-Identifier: Apache-2.0
#include "splot/interaction/magnifier.h"

#include <QKeyEvent>
#include <QWheelEvent>

#include <cmath>
#include <utility>

namespace splot {
namespace {

constexpr double STEP_FACTOR = 0.9;
constexpr double DELTA_PER_NOTCH = 120.0;

}  // namespace

Magnifier::Magnifier(PlotView* view) : CanvasTool(view) {
  acceptFocus();
}

void Magnifier::setZoomInKey(int key, Qt::KeyboardModifiers modifiers) {
  zoom_in_key_ = key;
  zoom_in_modifiers_ = modifiers;
}

void Magnifier::setZoomOutKey(int key, Qt::KeyboardModifiers modifiers) {
  zoom_out_key_ = key;
  zoom_out_modifiers_ = modifiers;
}

void Magnifier::rescale(double factor) {
  const double scale = std::abs(factor);
  if (scale == 1.0 || scale == 0.0) {
    return;
  }
  const auto scaled = [scale](const ScaleMap& map) {
    const double center = 0.5 * (map.s1() + map.s2());
    const double half = 0.5 * (map.s2() - map.s1()) * scale;
    return std::pair(center - half, center + half);
  };
  const auto [x1, x2] = scaled(view()->scaleMap(PlotView::X_AXIS));
  const auto [y1, y2] = scaled(view()->scaleMap(PlotView::Y_AXIS));
  setRanges(x1, x2, y1, y2);
}

void Magnifier::widgetWheelEvent(QWheelEvent* event) {
  if (event->modifiers() != Qt::NoModifier) {
    return;
  }
  // Alt or a tilting wheel scrolls along X.
  const QPoint delta = event->angleDelta();
  const int dominant = std::abs(delta.x()) > std::abs(delta.y()) ? delta.x() : delta.y();
  const double factor = std::pow(STEP_FACTOR, std::abs(dominant / DELTA_PER_NOTCH));
  rescale(dominant > 0 ? 1.0 / factor : factor);
}

void Magnifier::widgetKeyPressEvent(QKeyEvent* event) {
  if (event->key() == zoom_in_key_ && event->modifiers() == zoom_in_modifiers_) {
    rescale(STEP_FACTOR);
  } else if (event->key() == zoom_out_key_ && event->modifiers() == zoom_out_modifiers_) {
    rescale(1.0 / STEP_FACTOR);
  }
}

}  // namespace splot
