// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QObject>
#include <QPointer>

#include "splot/interaction/plot_view.h"

class QKeyEvent;
class QMouseEvent;
class QWheelEvent;
class QWidget;

namespace splot {

/// Base of the interaction classes: an event filter on the canvas of a view. It never consumes an
/// input event. Filters run in reverse order of installation: a tool created, or enabled, later
/// sees an event first.
class CanvasTool : public QObject {
  Q_OBJECT

public:
  /// Enabling installs the filter on the canvas the view has now. To replace the canvas: disable,
  /// setParent() to the new one (a tool is deleted with its parent), replace it, enable.
  void setEnabled(bool on);
  [[nodiscard]] bool isEnabled() const {
    return enabled_;
  }

  [[nodiscard]] QWidget* canvas() const {
    return view_->canvas();
  }

protected:
  /// `view` must outlive the tool. The tool is a child of the canvas, and enabled.
  explicit CanvasTool(PlotView* view);

  [[nodiscard]] PlotView* view() const {
    return view_;
  }

  /// Sets both ranges in one replot.
  void setRanges(double x1, double x2, double y1, double y2);

  /// Gives the canvas the keyboard focus on a click or wheel, if it takes none.
  void acceptFocus();

  bool eventFilter(QObject* object, QEvent* event) override;

  virtual void enabledChanged() {
  }
  virtual void widgetMousePressEvent(QMouseEvent* /*event*/) {
  }
  virtual void widgetMouseMoveEvent(QMouseEvent* /*event*/) {
  }
  virtual void widgetMouseReleaseEvent(QMouseEvent* /*event*/) {
  }
  virtual void widgetWheelEvent(QWheelEvent* /*event*/) {
  }
  virtual void widgetKeyPressEvent(QKeyEvent* /*event*/) {
  }

private:
  PlotView* view_;
  QPointer<QWidget> watched_;
  bool enabled_ = false;
};

}  // namespace splot
