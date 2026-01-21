/**
 * @file scale_engine.h
 * @brief ScaleEngine for calculating "nice" tick positions
 *
 * Implements Paul Heckbert's "nice numbers" algorithm to find human-friendly
 * tick intervals (1, 2, 5 × 10^n) for axis scales.
 */

#pragma once

#include <vector>

namespace splot {

/**
 * @brief Result of tick calculation
 */
struct TickResult {
  double major_interval = 0.0;
  double minor_interval = 0.0;
  std::vector<double> major_ticks;
  std::vector<double> minor_ticks;
};

/**
 * @brief Calculates "nice" tick positions for axis scales
 *
 * Uses Paul Heckbert's "nice numbers" algorithm to find human-friendly
 * tick intervals (1, 2, 5 × 10^n).
 */
class ScaleEngine {
public:
  /**
   * @brief Calculate tick positions for a data range
   *
   * @param dataMin Minimum data value
   * @param dataMax Maximum data value
   * @param targetMajorTicks Desired number of major ticks (approximate)
   * @return TickResult with major and minor tick positions
   */
  [[nodiscard]] TickResult calculate(double data_min, double data_max,
                                     int target_major_ticks = 5) const;

  /**
   * @brief Round a number to a "nice" value (1, 2, 5 × 10^n)
   *
   * @param value The value to round
   * @param ceiling If true, round up; if false, round to nearest
   * @return The nice number
   */
  [[nodiscard]] double niceNumber(double value, bool ceiling) const;
};

}  // namespace splot
