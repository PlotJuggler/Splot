// SPDX-License-Identifier: Apache-2.0
#include "splot/interaction/canvas_tool.h"

#include <QEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QWidget>

namespace splot {

CanvasTool::CanvasTool(PlotView* view) : QObject(view->canvas()), view_(view) {
  setEnabled(true);
}

void CanvasTool::setEnabled(bool on) {
  if (on == enabled_) {
    return;
  }
  enabled_ = on;
  if (on) {
    watched_ = canvas();
    watched_->installEventFilter(this);
  } else if (watched_ != nullptr) {
    watched_->removeEventFilter(this);
  }
  enabledChanged();
}

void CanvasTool::setRanges(double x1, double x2, double y1, double y2) {
  const bool auto_replot = view_->autoReplot();
  view_->setAutoReplot(false);
  view_->setRange(PlotView::X_AXIS, x1, x2);
  view_->setRange(PlotView::Y_AXIS, y1, y2);
  view_->setAutoReplot(auto_replot);
  view_->replot();
}

void CanvasTool::acceptFocus() {
  if (canvas()->focusPolicy() == Qt::NoFocus) {
    canvas()->setFocusPolicy(Qt::WheelFocus);
  }
}

bool CanvasTool::eventFilter(QObject* object, QEvent* event) {
  if (object != watched_) {
    return false;
  }
  switch (event->type()) {
    case QEvent::MouseButtonPress:
      widgetMousePressEvent(static_cast<QMouseEvent*>(event));
      break;
    case QEvent::MouseMove:
      widgetMouseMoveEvent(static_cast<QMouseEvent*>(event));
      break;
    case QEvent::MouseButtonRelease:
      widgetMouseReleaseEvent(static_cast<QMouseEvent*>(event));
      break;
    case QEvent::Wheel:
      widgetWheelEvent(static_cast<QWheelEvent*>(event));
      break;
    case QEvent::KeyPress:
      widgetKeyPressEvent(static_cast<QKeyEvent*>(event));
      break;
    default:
      break;
  }
  return false;
}

}  // namespace splot
