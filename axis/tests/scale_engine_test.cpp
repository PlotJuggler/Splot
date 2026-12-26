// SPDX-License-Identifier: Apache-2.0
#include <gtest/gtest.h>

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

}  // namespace
}  // namespace splot
