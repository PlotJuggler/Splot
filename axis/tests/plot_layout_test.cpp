// SPDX-License-Identifier: Apache-2.0
#include <gtest/gtest.h>

#include <cmath>
#include <limits>

#include "splot/axis/linear_scale_engine.h"
#include "splot/axis/plot_layout.h"

namespace splot {
namespace {

constexpr double NOT_A_NUMBER = std::numeric_limits<double>::quiet_NaN();
constexpr double EPOCH = 1.7e9;

/// Labels of a fixed size, so that no font is needed.
AxisMetrics axis(AxisSide side, double low, double high, double label_width) {
  AxisMetrics metrics;
  metrics.side = side;
  metrics.div = LinearScaleEngine().divideScale(low, high, 8, 5);
  metrics.label_sizes.assign(metrics.div.major.size(), QSizeF(label_width, 11.0));
  metrics.thickness = side == AxisSide::LEFT ? 16 + static_cast<int>(label_width) : 27;
  return metrics;
}

AxisMetrics yAxis() {
  return axis(AxisSide::LEFT, -1.0, 1.0, 25.0);
}

void expectSame(const PlotGeometry& a, const PlotGeometry& b) {
  EXPECT_EQ(a.canvas, b.canvas);
  EXPECT_EQ(a.x_axis, b.x_axis);
  EXPECT_EQ(a.y_axis, b.y_axis);
  EXPECT_EQ(a.x_map.p1(), b.x_map.p1());
  EXPECT_EQ(a.x_map.p2(), b.x_map.p2());
  EXPECT_EQ(a.y_map.p1(), b.y_map.p1());
  EXPECT_EQ(a.y_map.p2(), b.y_map.p2());
}

TEST(PlotLayout, AnOptionChangeTakesEffect) {
  const AxisMetrics x = axis(AxisSide::BOTTOM, 0.0, 10.0, 60.0);
  for (const bool reserve : { true, false }) {
    LayoutOptions options;
    options.reserve_x_label_overhang = reserve;
    PlotLayout expected;
    expected.setOptions(options);
    expected.setRect({ 0, 0, 640, 300 });
    expected.setAxes(x, yAxis());
    expected.settle();

    PlotLayout layout;
    options.reserve_x_label_overhang = !reserve;
    layout.setOptions(options);
    layout.setRect({ 0, 0, 640, 300 });
    // Ticks away from the ends, so that only the reservation makes room there.
    layout.setAxes(axis(AxisSide::BOTTOM, 0.9, 10.9, 60.0), yAxis());
    layout.settle();
    const int without_change = layout.geometry().canvas.width();
    options.reserve_x_label_overhang = reserve;
    layout.setOptions(options);
    layout.settle();
    if (reserve) {
      EXPECT_LT(layout.geometry().canvas.width(), without_change);
    } else {
      EXPECT_GT(layout.geometry().canvas.width(), without_change);
    }
    layout.setAxes(x, yAxis());
    layout.settle();
    expectSame(layout.geometry(), expected.geometry());
  }
}

TEST(PlotLayout, SettledMeansTheSameAxesChangeNothing) {
  PlotLayout layout;
  layout.setRect({ 0, 0, 900, 400 });
  layout.setAxes(axis(AxisSide::BOTTOM, EPOCH, EPOCH + 60.0, 80.0), yAxis());
  layout.settle();
  const AxisMetrics x = axis(AxisSide::BOTTOM, 0.0, 60.0, 14.0);
  layout.setAxes(x, yAxis());
  layout.settle();
  const PlotGeometry settled = layout.geometry();
  layout.setAxes(x, yAxis());
  layout.settle();
  expectSame(layout.geometry(), settled);

  PlotLayout fresh;
  fresh.setRect({ 0, 0, 900, 400 });
  fresh.setAxes(x, yAxis());
  fresh.settle();
  expectSame(settled, fresh.geometry());
}

TEST(PlotLayout, MissingLabelSizesAreEmptyLabels) {
  AxisMetrics bare;
  bare.div = LinearScaleEngine().divideScale(0.0, 10.0, 8, 5);
  AxisMetrics empty = bare;
  empty.label_sizes.assign(bare.div.major.size(), QSizeF(0.0, 0.0));
  AxisMetrics partial = axis(AxisSide::BOTTOM, 0.0, 10.0, 60.0);
  AxisMetrics padded = partial;
  partial.label_sizes.resize(1);
  padded.label_sizes.assign(padded.div.major.size(), QSizeF(0.0, 0.0));
  padded.label_sizes.front() = QSizeF(60.0, 11.0);

  const auto layOut = [](const AxisMetrics& metrics) {
    PlotLayout layout;
    layout.setRect({ 0, 0, 640, 300 });
    layout.setAxes(metrics, metrics);
    layout.settle();
    return layout.geometry();
  };
  expectSame(layOut(bare), layOut(empty));
  expectSame(layOut(partial), layOut(padded));
}

TEST(PlotLayout, TheArgumentPositionDecidesTheSide) {
  const AxisMetrics x = axis(AxisSide::BOTTOM, 0.0, 10.0, 60.0);
  AxisMetrics swapped_x = x;
  swapped_x.side = AxisSide::LEFT;
  AxisMetrics swapped_y = yAxis();
  swapped_y.side = AxisSide::BOTTOM;
  PlotLayout expected;
  PlotLayout layout;
  for (PlotLayout* each : { &expected, &layout }) {
    each->setRect({ 0, 0, 640, 300 });
  }
  expected.setAxes(x, yAxis());
  expected.settle();
  layout.setAxes(swapped_x, swapped_y);
  layout.settle();
  expectSame(layout.geometry(), expected.geometry());
}

TEST(PlotLayout, NonFiniteInputLeavesNoBorder) {
  AxisMetrics bad_size = axis(AxisSide::BOTTOM, 0.0, 10.0, 60.0);
  AxisMetrics no_size = bad_size;
  bad_size.label_sizes.assign(bad_size.div.major.size(), QSizeF(NOT_A_NUMBER, NOT_A_NUMBER));
  no_size.label_sizes.clear();
  AxisMetrics bad_bound = axis(AxisSide::BOTTOM, 0.0, 10.0, 60.0);
  bad_bound.div.upper = NOT_A_NUMBER;

  const auto layOut = [](const AxisMetrics& x) {
    LayoutOptions options;
    options.reserve_x_label_overhang = false;
    PlotLayout layout;
    layout.setOptions(options);
    layout.setRect({ 0, 0, 640, 300 });
    layout.setAxes(x, yAxis());
    layout.settle();
    return layout.geometry();
  };
  const PlotGeometry expected = layOut(no_size);
  expectSame(layOut(bad_size), expected);
  expectSame(layOut(bad_bound), expected);
}

TEST(PlotLayout, TicksAreOnTheGridLines) {
  PlotLayout layout;
  for (int width = 150; width < 900; width += 7) {
    layout.setRect({ 0, 0, width, 300 });
    layout.setAxes(axis(AxisSide::BOTTOM, 0.0, width, 60.0), yAxis());
    layout.settle();
    const PlotGeometry g = layout.geometry();
    ASSERT_GE(g.canvas.width(), 12);
    EXPECT_EQ(g.x_axis_map.p1() + g.x_axis.x(), g.x_map.p1() + g.canvas.x()) << width;
    EXPECT_EQ(g.x_axis_map.p2() + g.x_axis.x(), g.x_map.p2() + g.canvas.x()) << width;
    EXPECT_EQ(g.y_axis_map.p1() + g.y_axis.y(), g.y_map.p1() + g.canvas.y()) << width;
    EXPECT_EQ(g.y_axis_map.p2() + g.y_axis.y(), g.y_map.p2() + g.canvas.y()) << width;
  }
}

TEST(PlotLayout, AHiddenAxisTakesNoRoom) {
  PlotLayout layout;
  layout.setRect({ 0, 0, 640, 300 });
  layout.setAxes(axis(AxisSide::BOTTOM, 0.0, 10.0, 60.0), yAxis());
  layout.settle();
  const PlotGeometry shown = layout.geometry();
  layout.setAxisVisible(AxisSide::BOTTOM, false);
  layout.settle();
  const PlotGeometry hidden = layout.geometry();
  EXPECT_GT(hidden.canvas.height(), shown.canvas.height());
  EXPECT_EQ(hidden.x_axis, shown.x_axis);
  EXPECT_EQ(hidden.x_map.p1(), 1.0);  // inside the frame
  EXPECT_EQ(hidden.x_map.p2(), hidden.canvas.width() - 2.0);
  layout.setAxisVisible(AxisSide::BOTTOM, true);
  layout.settle();
  expectSame(layout.geometry(), shown);
}

}  // namespace
}  // namespace splot
