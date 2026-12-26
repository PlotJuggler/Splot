// SPDX-License-Identifier: Apache-2.0
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>

#include "splot/axis/linear_scale_engine.h"
#include "splot/axis/time_scale_engine.h"

namespace splot {
namespace {

using Ticks = std::vector<double>;

constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();
constexpr double INF = std::numeric_limits<double>::infinity();
constexpr double EPOCH = 1794066683.25;  // 2026-11-07 15:51:23.25 UTC

std::size_t tickCount(const ScaleDiv& div) {
  return div.minor.size() + div.medium.size() + div.major.size();
}

TEST(LinearScaleEngine, DividesARoundInterval) {
  const ScaleDiv div = LinearScaleEngine().divideScale(0.0, 10.0, 5, 2);
  EXPECT_EQ(div.lower, 0.0);
  EXPECT_EQ(div.upper, 10.0);
  EXPECT_EQ(div.major, (Ticks{ 0, 2, 4, 6, 8, 10 }));
  EXPECT_EQ(div.medium, (Ticks{ 1, 3, 5, 7, 9 }));
  EXPECT_TRUE(div.minor.empty());
}

TEST(LinearScaleEngine, InvertedIntervalReversesTheTicks) {
  const ScaleDiv div = LinearScaleEngine().divideScale(1.0, -1.0, 2, 0);
  EXPECT_EQ(div.lower, 1.0);
  EXPECT_EQ(div.upper, -1.0);
  EXPECT_EQ(div.major, (Ticks{ 1, 0, -1 }));
}

TEST(LinearScaleEngine, EmptyOrInvalidIntervalHasNoTicks) {
  const LinearScaleEngine engine;
  EXPECT_EQ(tickCount(engine.divideScale(3.0, 3.0, 8, 5)), 0U);
  EXPECT_EQ(tickCount(engine.divideScale(NOT_A_NUMBER, 1.0, 8, 5)), 0U);
  EXPECT_EQ(tickCount(engine.divideScale(0.0, INF, 8, 5)), 0U);
  EXPECT_EQ(tickCount(engine.divideScale(-1.7e308, 1.7e308, 8, 5)), 0U);
  EXPECT_EQ(tickCount(engine.divideScale(0.0, 1.0, 8, 5, NOT_A_NUMBER)), 0U);
}

TEST(LinearScaleEngine, StepBelowOneUlpTerminates) {
  // One ULP at 1.6e9 is 240 ns.
  const ScaleDiv div = LinearScaleEngine().divideScale(1.6e9, 1.6e9 + 1e-3, 8, 5, 40e-9);
  EXPECT_FALSE(div.major.empty());
  EXPECT_LE(div.major.size(), static_cast<std::size_t>(MAX_MAJOR_TICKS));
}

TEST(LinearScaleEngine, TickCountIsCapped) {
  const ScaleDiv div = LinearScaleEngine().divideScale(0.0, 1.0, 8, 0, 1e-300);
  EXPECT_LE(div.major.size(), static_cast<std::size_t>(MAX_MAJOR_TICKS));
}

TEST(LinearScaleEngine, MinorTickCountIsCapped) {
  const LinearScaleEngine engine;
  const std::size_t limit = std::size_t{ MAX_MAJOR_TICKS } * 100;
  ASSERT_LE(tickCount(engine.divideScale(0.0, 1000.0, 1000, 10000, 1.0)), limit);
  EXPECT_LE(tickCount(engine.divideScale(0.0, 10000.0, 10000, 1000000, 1.0)), limit);
  constexpr int MAX_INT = std::numeric_limits<int>::max();
  EXPECT_LE(tickCount(engine.divideScale(0.0, 2147483648.0, 1, MAX_INT, 2147483648.0)), limit);
}

TEST(LinearScaleEngine, WidthBeyondADoubleHasNoTicks) {
  // The interval is finite, but not once it is widened to multiples of the step.
  const LinearScaleEngine engine;
  EXPECT_EQ(tickCount(engine.divideScale(-9e307, 8e307, 8, 5)), 0U);
  double x1 = 0.0;
  double x2 = 1.79e308;
  double step = 0.0;
  engine.autoScale(1, x1, x2, step);
  EXPECT_TRUE(std::isfinite(step));
}

TEST(LinearScaleEngine, AutoScaleWidensUnlessFloating) {
  LinearScaleEngine engine;
  double x1 = 0.3;
  double x2 = 9.7;
  double step = 0.0;
  engine.autoScale(5, x1, x2, step);
  EXPECT_EQ(x1, 0.0);
  EXPECT_EQ(x2, 10.0);
  EXPECT_EQ(step, 2.0);

  engine.setFloating(true);
  x1 = 0.3;
  x2 = 9.7;
  engine.autoScale(5, x1, x2, step);
  EXPECT_EQ(x1, 0.3);
  EXPECT_EQ(x2, 9.7);
  EXPECT_EQ(step, 2.0);
}

TEST(LinearScaleEngine, AutoScaleEdgeCases) {
  const LinearScaleEngine engine;
  double x1 = 0.0;
  double x2 = 0.0;
  double step = 0.0;
  engine.autoScale(8, x1, x2, step);
  EXPECT_LT(x1, 0.0);
  EXPECT_GT(x2, 0.0);
  EXPECT_GT(step, 0.0);

  x1 = NOT_A_NUMBER;
  x2 = 1.0;
  engine.autoScale(8, x1, x2, step);
  EXPECT_TRUE(std::isnan(x1));
  EXPECT_EQ(x2, 1.0);
  EXPECT_EQ(step, 0.0);
}

TEST(TimeScaleEngine, TicksOnClockBoundariesAndExactBounds) {
  const ScaleDiv div =
      TimeScaleEngine(TimeLabelFormat::UTC_CLOCK).divideScale(EPOCH, EPOCH + 3600.0, 8, 5);
  EXPECT_EQ(div.lower, EPOCH);
  EXPECT_EQ(div.upper, EPOCH + 3600.0);
  ASSERT_GE(div.major.size(), 3U);
  for (const double tick : div.major) {
    EXPECT_EQ(std::fmod(tick, 600.0), 0.0);
  }
}

TEST(TimeScaleEngine, EmptyOrInvalidIntervalKeepsItsBounds) {
  const TimeScaleEngine engine(TimeLabelFormat::LOCAL_CLOCK);
  const ScaleDiv empty = engine.divideScale(EPOCH, EPOCH, 8, 5);
  EXPECT_EQ(empty.lower, EPOCH);
  EXPECT_EQ(empty.upper, EPOCH);
  EXPECT_EQ(tickCount(empty), 0U);
  EXPECT_EQ(tickCount(engine.divideScale(NOT_A_NUMBER, EPOCH, 8, 5)), 0U);
  EXPECT_EQ(tickCount(engine.divideScale(EPOCH, INF, 8, 5)), 0U);
  EXPECT_EQ(tickCount(engine.divideScale(1.0e18, 1.1e18, 8, 5)), 0U);
  EXPECT_EQ(tickCount(engine.divideScale(EPOCH, EPOCH + 1.0, 8, 5, NOT_A_NUMBER)), 0U);
}

TEST(TimeScaleEngine, TinyStepTerminates) {
  const TimeScaleEngine engine(TimeLabelFormat::UTC_CLOCK);
  const ScaleDiv div = engine.divideScale(1.6e9, 1.6e9 + 1e6, 8, 5, 40e-9);
  EXPECT_LE(div.major.size(), static_cast<std::size_t>(MAX_MAJOR_TICKS));
  EXPECT_GT(tickCount(engine.divideScale(1.6e9, 1.6e9 + 2e-3, 8, 5)), 0U);
}

void expectTicksInside(const ScaleDiv& div, bool distinct) {
  const double low = std::min(div.lower, div.upper);
  const double high = std::max(div.lower, div.upper);
  const double slack = 1e-6 * (high - low);
  for (const Ticks* ticks : { &div.major, &div.medium, &div.minor }) {
    EXPECT_LE(ticks->size(), std::size_t{ MAX_MAJOR_TICKS } * 100);
    for (const double tick : *ticks) {
      ASSERT_TRUE(tick >= low - slack && tick <= high + slack) << tick;
    }
  }
  for (std::size_t i = 1; distinct && i < div.major.size(); ++i) {
    ASSERT_NE(div.major[i], div.major[i - 1]);
  }
}

TEST(TimeScaleEngine, BeyondTheCalendarThereAreNoTicks) {
  const TimeScaleEngine engine(TimeLabelFormat::UTC_CLOCK);
  EXPECT_EQ(tickCount(engine.divideScale(-8.9e15, 8.9e15, 8, 5)), 0U);
  EXPECT_EQ(tickCount(engine.divideScale(0.0, 8.9e15, 8, 5)), 0U);
  EXPECT_EQ(tickCount(engine.divideScale(-5e15, 5e15, 8, 5, 1.0)), 0U);
  EXPECT_EQ(tickCount(engine.divideScale(0.0, 1e11, 8, 5, 1e307)), 0U);
}

TEST(TimeScaleEngine, FiniteInputNeverPutsTicksOutside) {
  constexpr int MAX_INT = std::numeric_limits<int>::max();
  constexpr double MAX_DOUBLE = std::numeric_limits<double>::max();
  const double bounds[] = { 0.0, 1e-3, EPOCH, 1e11, 1.99e14, 2.1e14, MAX_DOUBLE };
  for (const TimeLabelFormat format :
       { TimeLabelFormat::UTC_CLOCK, TimeLabelFormat::LOCAL_CLOCK }) {
    const TimeScaleEngine engine(format);
    for (const double a : bounds) {
      for (const double b : bounds) {
        for (const double low : { a, -a }) {
          for (const int major : { 0, 8, MAX_INT }) {
            for (const int minor : { 5, MAX_INT }) {
              for (const double step : { 0.0, 1e-300, 1.0, 1e300 }) {
                SCOPED_TRACE(testing::Message()
                             << low << " " << b << " " << major << " " << minor << " " << step);
                expectTicksInside(engine.divideScale(low, b, major, minor, step),
                                  // A step below one ULP does repeat ticks.
                                  step == 0.0 && major <= 8 && std::abs(b - low) > 1.0);
                if (HasFatalFailure()) {
                  return;
                }
              }
            }
          }
        }
      }
    }
  }
}

// PlotJuggler shows seconds with the linear engine.
TEST(TimeScaleEngine, SecondsAreLinear) {
  const TimeScaleEngine engine(TimeLabelFormat::SECONDS);
  for (const double start : { 0.0, EPOCH }) {
    const ScaleDiv div = engine.divideScale(start, start + 1000.0, 8, 5);
    const ScaleDiv linear = LinearScaleEngine().divideScale(start, start + 1000.0, 8, 5);
    EXPECT_EQ(div.lower, linear.lower);
    EXPECT_EQ(div.upper, linear.upper);
    EXPECT_EQ(div.major, linear.major);
    EXPECT_EQ(div.medium, linear.medium);
    EXPECT_EQ(div.minor, linear.minor);
  }
}

}  // namespace
}  // namespace splot
