// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <Qt>

#include "splot/interaction/canvas_tool.h"

namespace splot {

/// Zooms with the wheel (without modifiers) and with two keys.
class Magnifier : public CanvasTool {
  Q_OBJECT

public:
  explicit Magnifier(PlotView* view);

  /// Default: plus and minus, without modifiers.
  void setZoomInKey(int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier);
  void setZoomOutKey(int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier);

  /// Multiplies both ranges by |factor| about their centre; 0 and 1 do nothing. A wheel notch away
  /// from the user gives 1 / 0.9, one towards the user 0.9, the zoom-in key 0.9, the zoom-out key
  /// 1 / 0.9: the wheel and the keys have opposite senses, as in Qwt.
  virtual void rescale(double factor);

protected:
  void widgetWheelEvent(QWheelEvent* event) override;
  void widgetKeyPressEvent(QKeyEvent* event) override;

private:
  int zoom_in_key_ = Qt::Key_Plus;
  int zoom_out_key_ = Qt::Key_Minus;
  Qt::KeyboardModifiers zoom_in_modifiers_;
  Qt::KeyboardModifiers zoom_out_modifiers_;
};

}  // namespace splot
