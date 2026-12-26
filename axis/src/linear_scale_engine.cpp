// SPDX-License-Identifier: Apache-2.0
#include "splot/axis/linear_scale_engine.h"

#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "step_math.h"

namespace splot {

namespace detail {

double niceStep(double width, int max_steps) {
  if (max_steps <= 0 || !(width > 0.0)) {
    return 0.0;
  }
  // Slightly less than the exact share, so that a width of 10 in 10 steps gives 1 and not 2.
  const double share = (width - RELATIVE_EPS * width) / max_steps;
  const double decade = std::pow(10.0, std::floor(std::log10(share)));
  const double mantissa = share / decade;
  for (const double nice : { 1.0, 2.0, 5.0 }) {
    if (mantissa <= nice) {
      return nice * decade;
    }
  }
  return 10.0 * decade;
}

}  // namespace detail

namespace {

using detail::RELATIVE_EPS;

constexpr double MAX_DOUBLE = std::numeric_limits<double>::max();

struct Interval {
  double min;
  double max;

  [[nodiscard]] double width() const {
    return max - min;
  }
};

// Widen to multiples of the step. A bound within a relative 1e-12 of its multiple is left alone, so
// at 1.6e9 any step below 1.6 ms counts from the bound itself instead of from a round value.
Interval alignToStep(const Interval& interval, double step) {
  const auto keeps = [](double bound, double multiple) {
    return std::abs(multiple) > 1e-12 && qFuzzyCompare(bound, multiple);
  };
  Interval aligned = interval;
  if (interval.min >= step - MAX_DOUBLE) {
    const double multiple = std::floor((interval.min + RELATIVE_EPS * step) / step) * step;
    if (!keeps(interval.min, multiple)) {
      aligned.min = multiple;
    }
  }
  if (interval.max <= MAX_DOUBLE - step) {
    const double multiple = std::ceil((interval.max - RELATIVE_EPS * step) / step) * step;
    if (!keeps(interval.max, multiple)) {
      aligned.max = multiple;
    }
  }
  return aligned;
}

std::vector<double> majorTicks(const Interval& aligned, double step) {
  // Clamp before the conversion: the quotient can exceed any integer type.
  const double max_steps = MAX_MAJOR_TICKS - 1;
  const int steps = static_cast<int>(std::lround(std::min(aligned.width() / step, max_steps)));
  std::vector<double> ticks{ aligned.min };
  ticks.reserve(static_cast<std::size_t>(steps) + 2);
  for (int i = 1; i < steps; ++i) {
    ticks.push_back(aligned.min + i * step);
  }
  ticks.push_back(aligned.max);
  return ticks;
}

void addMinorTicks(ScaleDiv& div, double step, int max_minor_steps) {
  double minor_step = detail::niceStep(step, std::min(max_minor_steps, MAX_MINOR_STEPS));
  if (!(minor_step > 0.0)) {
    return;
  }
  const auto stepCount = [step](double size) { return static_cast<int>(std::ceil(step / size)); };
  if (stepCount(minor_step) * minor_step - step > RELATIVE_EPS * step) {
    minor_step = 0.5 * step;  // the minor steps do not add up to a major one
  }
  const int count = stepCount(minor_step);
  for (const double major : div.major) {
    double tick = major;
    for (int k = 1; k < count; ++k) {
      tick += minor_step;  // not major + k * minor_step: the rounding is that of Qwt
      (2 * k == count ? div.medium : div.minor).push_back(tick);
    }
  }
}

// Drop the ticks outside the interval, and set those that are zero but for rounding to 0.
void trimTicks(std::vector<double>& ticks, const Interval& interval, double step) {
  const double eps = RELATIVE_EPS * interval.width();
  const auto outside = [&](double tick) {
    return interval.min - tick > eps || tick - interval.max > eps;
  };
  ticks.erase(std::remove_if(ticks.begin(), ticks.end(), outside), ticks.end());
  for (double& tick : ticks) {
    if (std::abs(tick) <= RELATIVE_EPS * step) {
      tick = 0.0;
    }
  }
}

Interval intervalAround(double value) {
  const double delta = value == 0.0 ? 0.5 : std::abs(0.5 * value);
  if (value > MAX_DOUBLE - delta) {
    return { MAX_DOUBLE - delta, MAX_DOUBLE };
  }
  if (value < delta - MAX_DOUBLE) {
    return { -MAX_DOUBLE, delta - MAX_DOUBLE };
  }
  return { value - delta, value + delta };
}

}  // namespace

void LinearScaleEngine::setFloating(bool floating) {
  floating_ = floating;
}

bool LinearScaleEngine::isFloating() const {
  return floating_;
}

void LinearScaleEngine::autoScale(int max_steps, double& x1, double& x2, double& step_size) const {
  step_size = 0.0;
  if (!std::isfinite(x2 - x1)) {
    return;
  }
  Interval interval{ std::min(x1, x2), std::max(x1, x2) };
  if (interval.width() == 0.0) {
    interval = intervalAround(interval.min);
  }
  step_size = detail::niceStep(interval.width(), std::max(max_steps, 1));
  if (!std::isfinite(step_size)) {
    step_size = 0.0;
  }
  if (!floating_ && step_size > 0.0) {
    interval = alignToStep(interval, step_size);
  }
  x1 = interval.min;
  x2 = interval.max;
}

ScaleDiv LinearScaleEngine::divideScale(double x1, double x2, int max_major_steps,
                                        int max_minor_steps, double step_size) const {
  const Interval interval{ std::min(x1, x2), std::max(x1, x2) };
  if (!std::isfinite(x2 - x1) || interval.width() == 0.0) {
    return {};
  }
  double step = std::abs(step_size);
  if (step == 0.0) {
    step = detail::niceStep(interval.width(), std::max(max_major_steps, 1));
  }
  if (!(step > 0.0) || !std::isfinite(step)) {
    return {};
  }

  const Interval aligned = alignToStep(interval, step);
  if (!std::isfinite(aligned.width())) {
    return {};
  }

  ScaleDiv div;
  div.lower = interval.min;
  div.upper = interval.max;
  div.major = majorTicks(aligned, step);
  addMinorTicks(div, step, max_minor_steps);
  for (std::vector<double>* ticks : { &div.minor, &div.medium, &div.major }) {
    trimTicks(*ticks, interval, step);
  }
  if (x1 > x2) {
    div.invert();
  }
  return div;
}

}  // namespace splot
