// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QPixmap>
#include <QPoint>
#include <QPointer>
#include <QRect>

#include "splot/interaction/canvas_tool.h"

namespace splot {

class PannerOverlay;

/// Pans with a mouse drag. During the drag a picture of the canvas moves; the ranges change on
/// release. Escape abandons the drag.
class Panner : public CanvasTool {
  Q_OBJECT

public:
  explicit Panner(PlotView* view);
  ~Panner() override;

  /// The modifiers must match exactly. Default: the left button without modifiers.
  void setMouseButton(Qt::MouseButton button, Qt::KeyboardModifiers modifiers = Qt::NoModifier);
  void getMouseButton(Qt::MouseButton& button, Qt::KeyboardModifiers& modifiers) const;

  /// Moves the content by (dx, dy) pixels. Called on release, not for a drag that ends where it
  /// began.
  virtual void moveCanvas(int dx, int dy);

protected:
  /// The picture that moves: the canvas without its child widgets. Override it for a canvas that
  /// QWidget::render() cannot read.
  [[nodiscard]] virtual QPixmap grab() const;

  bool eventFilter(QObject* object, QEvent* event) override;
  void enabledChanged() override;
  void widgetMousePressEvent(QMouseEvent* event) override;
  void widgetMouseMoveEvent(QMouseEvent* event) override;
  void widgetMouseReleaseEvent(QMouseEvent* event) override;
  void widgetKeyPressEvent(QKeyEvent* event) override;

private:
  Qt::MouseButton button_ = Qt::LeftButton;
  Qt::KeyboardModifiers modifiers_;
  QPoint start_;
  QRect bounds_;  ///< The canvas when the drag began; moves outside it are ignored.
  QPointer<PannerOverlay> overlay_;  ///< Exists during a drag.
};

}  // namespace splot
