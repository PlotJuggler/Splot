// SPDX-License-Identifier: Apache-2.0
#pragma once

namespace splot::detail {

/// Tolerance of all interval comparisons, relative to the interval or step at hand.
inline constexpr double RELATIVE_EPS = 1.0e-6;

/// Smallest 1, 2 or 5 times a power of ten that splits `width` (> 0) into at most `max_steps`
/// steps. 0 when there is no such step.
[[nodiscard]] double niceStep(double width, int max_steps);

}  // namespace splot::detail
