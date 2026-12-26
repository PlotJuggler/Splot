// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <vector>

namespace splot {

/// Bounds and tick positions of an axis. An inverted axis has lower > upper, and its ticks then run
/// from the largest to the smallest value.
struct ScaleDiv {
  double lower = 0.0;
  double upper = 0.0;
  std::vector<double> minor;
  std::vector<double> medium;  ///< The tick halfway between two major ticks, when there is one.
  std::vector<double> major;

  /// Swap the bounds and reverse the ticks.
  void invert();

  [[nodiscard]] bool operator==(const ScaleDiv& other) const {
    return lower == other.lower && upper == other.upper && minor == other.minor &&
           medium == other.medium && major == other.major;
  }
};

}  // namespace splot
