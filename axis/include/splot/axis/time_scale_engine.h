// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "splot/axis/linear_scale_engine.h"
#include "splot/axis/tick_label.h"

namespace splot {

/// Places ticks on clock and calendar boundaries. Values are Unix epoch seconds; autoScale() is the
/// linear one. The positions are those of PlotJuggler's PlotTimeScaleEngine over Qwt 6.3.
///
/// Calendar arithmetic runs in UTC. LOCAL_CLOCK shifts the whole interval by the zone offset at its
/// middle, so across a DST change the ticks of one side are off the local boundaries. An interval
/// that reads as a duration (see readsAsDuration()) is not shifted. Weeks start on the first day of
/// the week of the default QLocale.
class TimeScaleEngine : public LinearScaleEngine {
public:
  explicit TimeScaleEngine(TimeLabelFormat format);

  /// The bounds of the result are always x1 and x2, also when there are no ticks: an empty or
  /// non-finite interval, or one inside a single millisecond.
  [[nodiscard]] ScaleDiv divideScale(double x1, double x2, int max_major_steps, int max_minor_steps,
                                     double step_size = 0.0) const override;

private:
  bool local_;
};

}  // namespace splot
