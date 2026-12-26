// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QString>

#include <cstdint>

#include "splot/axis/scale_div.h"

namespace splot {

/// How a time axis (values in seconds) is labeled.
enum class TimeLabelFormat : std::uint8_t {
  SECONDS,      ///< Plain decimal seconds.
  LOCAL_CLOCK,  ///< Time of day in the system time zone; the value is Unix epoch seconds.
  UTC_CLOCK,    ///< Time of day in UTC; the value is Unix epoch seconds.
};

/// The clock formats print a value closer to zero than one year as an elapsed duration: data that
/// starts at 0 or counts from boot lands there, real instants do not.
[[nodiscard]] bool readsAsDuration(double seconds);

/// Label of a plain numeric axis: up to 6 decimals in the default QLocale, no trailing zeros.
[[nodiscard]] QString valueLabel(double value);

/// Label of a time axis, with the decimals needed to tell the major ticks of `div` apart. The
/// valueLabel() for SECONDS.
[[nodiscard]] QString timeTickLabel(double seconds, const ScaleDiv& div, TimeLabelFormat format);

/// `HH:mm:ss` (an instant) or `H:mm:ss` (a duration) with `decimals` digits, clamped to 0..6.
/// Values too large to round exactly, or non-finite, are printed as plain seconds.
[[nodiscard]] QString formatTimeLabel(double seconds, TimeLabelFormat format, int decimals);

/// Decimals needed to tell apart labels `step_seconds` apart, 0..6; 3 for an invalid step.
[[nodiscard]] int clockDecimalsForStep(double step_seconds);

}  // namespace splot
