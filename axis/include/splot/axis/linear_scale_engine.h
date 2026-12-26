// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "splot/axis/scale_div.h"

namespace splot {

/// Upper limit for the number of major ticks of one ScaleDiv.
inline constexpr int MAX_MAJOR_TICKS = 10000;

/// Upper limit for the minor steps of one major step, that of QwtPlot::setAxisMaxMinor(). Higher
/// arguments count as this one.
inline constexpr int MAX_MINOR_STEPS = 100;

/// Places ticks at multiples of 1, 2 or 5 times a power of ten, at the positions Qwt 6.3 uses.
class LinearScaleEngine {
public:
  virtual ~LinearScaleEngine() = default;

  /// A floating engine keeps the interval passed to autoScale(); otherwise autoScale() widens it to
  /// multiples of the step. divideScale() never changes the bounds.
  void setFloating(bool floating);
  [[nodiscard]] bool isFloating() const;

  /// Normalize [x1, x2] and choose a step giving at most about `max_steps` steps. An empty interval
  /// is widened around its value. A non-finite interval is left as it is, with step_size = 0.
  void autoScale(int max_steps, double& x1, double& x2, double& step_size) const;

  /// Ticks of [x1, x2]; x1 > x2 gives an inverted division. `step_size` = 0 lets the engine choose.
  /// A default-constructed ScaleDiv when the interval is empty or not finite, or stops being finite
  /// when it is widened to multiples of the step.
  [[nodiscard]] virtual ScaleDiv divideScale(double x1, double x2, int max_major_steps,
                                             int max_minor_steps, double step_size = 0.0) const;

private:
  bool floating_ = false;
};

}  // namespace splot
