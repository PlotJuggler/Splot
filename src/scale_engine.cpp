/**
 * @file scale_engine.cpp
 * @brief ScaleEngine implementation - "nice numbers" tick calculation
 */

#include "splot/scale_engine.h"
#include <algorithm>
#include <cmath>

namespace splot {

double ScaleEngine::niceNumber(double value, bool ceiling) const {
  if (value <= 0.0) {
    return 0.0;
  }

  double exponent = std::floor(std::log10(value));
  double fraction = value / std::pow(10.0, exponent);
  double nice_fraction = 1.0;

  if (ceiling) {
    if (fraction <= 1.0) {
      nice_fraction = 1.0;
    } else if (fraction <= 2.0) {
      nice_fraction = 2.0;
    } else if (fraction <= 5.0) {
      nice_fraction = 5.0;
    } else {
      nice_fraction = 10.0;
    }
  } else {
    if (fraction < 1.5) {
      nice_fraction = 1.0;
    } else if (fraction < 3.0) {
      nice_fraction = 2.0;
    } else if (fraction < 7.5) {
      nice_fraction = 5.0;
    } else {
      nice_fraction = 10.0;
    }
  }

  return nice_fraction * std::pow(10.0, exponent);
}

TickResult ScaleEngine::calculate(double data_min, double data_max, int target_major_ticks) const {
  TickResult result;

  // Handle inverted range
  if (data_min > data_max) {
    std::swap(data_min, data_max);
  }

  // Handle zero or tiny range
  double range = data_max - data_min;
  if (range < 1e-15) {
    // Expand range around the value
    double center = (data_min + data_max) / 2.0;
    if (std::abs(center) < 1e-15) {
      data_min = -1.0;
      data_max = 1.0;
    } else {
      double expand = std::abs(center) * 0.1;
      data_min = center - expand;
      data_max = center + expand;
    }
    range = data_max - data_min;
  }

  // Calculate nice interval
  double rough_interval = range / static_cast<double>(std::max(1, target_major_ticks - 1));
  result.major_interval = niceNumber(rough_interval, false);

  // Calculate nice bounds
  double nice_min = std::floor(data_min / result.major_interval) * result.major_interval;
  double nice_max = std::ceil(data_max / result.major_interval) * result.major_interval;

  // Generate major ticks - include all ticks from nice_min to nice_max
  // This ensures ticks span beyond the data range for proper coverage
  for (double tick = nice_min; tick <= nice_max + result.major_interval * 0.001;
       tick += result.major_interval) {
    result.major_ticks.push_back(tick);
  }

  // Calculate minor interval (4 or 5 subdivisions based on major interval digit)
  double digit =
      result.major_interval / std::pow(10.0, std::floor(std::log10(result.major_interval)));
  int subdivisions = (digit < 2.5) ? 5 : 4;  // 5 for 1, 2; 4 for 5
  result.minor_interval = result.major_interval / static_cast<double>(subdivisions);

  // Generate minor ticks
  for (double tick = nice_min; tick <= nice_max; tick += result.minor_interval) {
    // Skip if this is a major tick position
    double remainder =
        std::fmod(tick - nice_min + result.major_interval * 0.0001, result.major_interval);
    bool is_major =
        remainder < result.major_interval * 0.001 || remainder > result.major_interval * 0.999;

    if (!is_major && tick >= data_min && tick <= data_max) {
      result.minor_ticks.push_back(tick);
    }
  }

  return result;
}

}  // namespace splot
