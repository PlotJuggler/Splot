// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "splot/axis/scale_map.h"

class QWidget;

namespace splot {

/// What Zoomer, Panner and Magnifier need from a plot with a bottom X and a left Y axis.
class PlotView {
public:
  enum Axis { X_AXIS, Y_AXIS };

  virtual ~PlotView() = default;

  /// The widget that receives the events. Pixels of scaleMap() are its coordinates.
  [[nodiscard]] virtual QWidget* canvas() const = 0;

  /// The scale interval [s1, s2] is the current range of the axis; s1 > s2 on an inverted axis.
  [[nodiscard]] virtual ScaleMap scaleMap(Axis axis) const = 0;

  /// May take effect in the next replot(); with auto-replot on, it replots at once.
  virtual void setRange(Axis axis, double v1, double v2) = 0;

  [[nodiscard]] virtual bool autoReplot() const = 0;
  virtual void setAutoReplot(bool on) = 0;

  /// After it, scaleMap() has the ranges set before.
  virtual void replot() = 0;
};

}  // namespace splot
