#include "splot/plot.h"
#include "splot/curve_tracker.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_axis.h"
#include "splot/plot_curve.h"
#include "splot/plot_grid.h"
#include "splot/plot_legend.h"
#include "splot/plot_magnifier.h"
#include "splot/plot_marker.h"
#include "splot/plot_panner.h"
#include "splot/plot_series_data.h"
#include "splot/plot_zoomer.h"
#include "splot/text_renderer.h"

#include <gtest/gtest.h>
#include <cmath>
#include <memory>

namespace {

// Helper: create a simple curve with known bounds
std::unique_ptr<splot::PlotCurve<>> makeCurve(double x_min, double x_max, double y_min,
                                              double y_max, size_t n = 100) {
  auto data = std::make_unique<splot::VectorSeriesData>();
  for (size_t i = 0; i < n; ++i) {
    double t = static_cast<double>(i) / static_cast<double>(n - 1);
    double x = x_min + t * (x_max - x_min);
    double y = y_min + t * (y_max - y_min);
    data->pushBack(x, y);
  }
  return std::make_unique<splot::PlotCurve<>>(std::move(data));
}

}  // namespace

// --- Construction & Defaults ---

TEST(PlotTest, DefaultConstruction) {
  splot::Plot plot;
  EXPECT_EQ(plot.curveCount(), 0u);
  EXPECT_TRUE(plot.isAutoScaleEnabled());
  EXPECT_TRUE(plot.isZoomEnabled());
  EXPECT_TRUE(plot.isPanEnabled());
  EXPECT_FALSE(plot.isRectZoomEnabled());
}

TEST(PlotTest, MoveConstruction) {
  splot::Plot plot1;
  auto curve = makeCurve(0, 10, -1, 1);
  plot1.attachCurve(curve.get());

  splot::Plot plot2(std::move(plot1));
  EXPECT_EQ(plot2.curveCount(), 1u);
}

// --- Curve Attach/Detach ---

TEST(PlotTest, AttachCurve) {
  splot::Plot plot;
  auto curve = makeCurve(0, 10, -1, 1);
  plot.attachCurve(curve.get());
  EXPECT_EQ(plot.curveCount(), 1u);
}

TEST(PlotTest, AttachMultipleCurves) {
  splot::Plot plot;
  auto c1 = makeCurve(0, 5, 0, 1);
  auto c2 = makeCurve(5, 10, -1, 0);
  plot.attachCurve(c1.get());
  plot.attachCurve(c2.get());
  EXPECT_EQ(plot.curveCount(), 2u);
}

TEST(PlotTest, DetachCurve) {
  splot::Plot plot;
  auto curve = makeCurve(0, 10, -1, 1);
  plot.attachCurve(curve.get());
  plot.detachCurve(curve.get());
  EXPECT_EQ(plot.curveCount(), 0u);
}

TEST(PlotTest, DetachNonAttachedCurveIsNoOp) {
  splot::Plot plot;
  auto c1 = makeCurve(0, 5, 0, 1);
  auto c2 = makeCurve(5, 10, -1, 0);
  plot.attachCurve(c1.get());
  plot.detachCurve(c2.get());  // c2 was never attached
  EXPECT_EQ(plot.curveCount(), 1u);
}

TEST(PlotTest, DetachAllCurves) {
  splot::Plot plot;
  auto c1 = makeCurve(0, 5, 0, 1);
  auto c2 = makeCurve(5, 10, -1, 0);
  plot.attachCurve(c1.get());
  plot.attachCurve(c2.get());
  plot.detachAllCurves();
  EXPECT_EQ(plot.curveCount(), 0u);
}

TEST(PlotTest, AttachNullIsNoOp) {
  splot::Plot plot;
  plot.attachCurve(nullptr);
  EXPECT_EQ(plot.curveCount(), 0u);
}

// --- Auto-Scale ---

TEST(PlotTest, AutoScaleEnabled) {
  splot::Plot plot;
  plot.init();

  auto curve = makeCurve(2.0, 8.0, -3.0, 5.0);
  plot.attachCurve(curve.get());
  plot.autoScale(0.0);  // No padding for exact bounds check

  auto& area = plot.plotArea();
  auto x_range = area.xScaleMap().dataRange();
  auto y_range = area.yScaleMap().dataRange();

  EXPECT_DOUBLE_EQ(x_range.min, 2.0);
  EXPECT_DOUBLE_EQ(x_range.max, 8.0);
  EXPECT_DOUBLE_EQ(y_range.min, -3.0);
  EXPECT_DOUBLE_EQ(y_range.max, 5.0);
}

TEST(PlotTest, AutoScaleWithPadding) {
  splot::Plot plot;
  plot.init();

  auto curve = makeCurve(0.0, 10.0, 0.0, 10.0);
  plot.attachCurve(curve.get());
  plot.autoScale(0.1);  // 10% padding

  auto& area = plot.plotArea();
  auto x_range = area.xScaleMap().dataRange();
  auto y_range = area.yScaleMap().dataRange();

  // 10% padding on range of 10 = 1.0 on each side
  EXPECT_NEAR(x_range.min, -1.0, 0.01);
  EXPECT_NEAR(x_range.max, 11.0, 0.01);
  EXPECT_NEAR(y_range.min, -1.0, 0.01);
  EXPECT_NEAR(y_range.max, 11.0, 0.01);
}

TEST(PlotTest, AutoScaleMultipleCurves) {
  splot::Plot plot;
  plot.init();

  auto c1 = makeCurve(0.0, 5.0, -1.0, 1.0);
  auto c2 = makeCurve(3.0, 10.0, -2.0, 3.0);
  plot.attachCurve(c1.get());
  plot.attachCurve(c2.get());
  plot.autoScale(0.0);

  auto& area = plot.plotArea();
  auto x_range = area.xScaleMap().dataRange();
  auto y_range = area.yScaleMap().dataRange();

  // Union of bounds: x=[0,10], y=[-2,3]
  EXPECT_DOUBLE_EQ(x_range.min, 0.0);
  EXPECT_DOUBLE_EQ(x_range.max, 10.0);
  EXPECT_DOUBLE_EQ(y_range.min, -2.0);
  EXPECT_DOUBLE_EQ(y_range.max, 3.0);
}

TEST(PlotTest, AutoScaleNoCurvesIsNoOp) {
  splot::Plot plot;
  plot.init();
  plot.setXRange(splot::RangeD(0.0, 100.0));
  plot.autoScale(0.0);

  // Range should not change when no curves attached
  auto x_range = plot.plotArea().xScaleMap().dataRange();
  EXPECT_DOUBLE_EQ(x_range.min, 0.0);
  EXPECT_DOUBLE_EQ(x_range.max, 100.0);
}

TEST(PlotTest, AutoScaleDisabled) {
  splot::Plot plot;
  plot.init();
  plot.setAutoScaleEnabled(false);
  plot.setXRange(splot::RangeD(0.0, 100.0));

  auto curve = makeCurve(2.0, 8.0, -3.0, 5.0);
  plot.attachCurve(curve.get());

  EXPECT_FALSE(plot.isAutoScaleEnabled());
  auto x_range = plot.plotArea().xScaleMap().dataRange();
  EXPECT_DOUBLE_EQ(x_range.min, 0.0);
  EXPECT_DOUBLE_EQ(x_range.max, 100.0);
}

// --- Configuration ---

TEST(PlotTest, SetMargins) {
  splot::Plot plot;
  plot.init();
  splot::Margins m{ 80, 30, 25, 50 };  // left, right, top, bottom
  plot.setMargins(m);

  plot.plotArea().setCanvasSize(800, 600);
  EXPECT_EQ(plot.plotArea().left(), 80);
  EXPECT_EQ(plot.plotArea().top(), 25);
}

TEST(PlotTest, SetRangesExplicitly) {
  splot::Plot plot;
  plot.init();
  plot.setXRange(splot::RangeD(-5.0, 15.0));
  plot.setYRange(splot::RangeD(-10.0, 10.0));

  auto x_range = plot.plotArea().xScaleMap().dataRange();
  auto y_range = plot.plotArea().yScaleMap().dataRange();
  EXPECT_DOUBLE_EQ(x_range.min, -5.0);
  EXPECT_DOUBLE_EQ(x_range.max, 15.0);
  EXPECT_DOUBLE_EQ(y_range.min, -10.0);
  EXPECT_DOUBLE_EQ(y_range.max, 10.0);
}

// --- Interaction Enable/Disable ---

TEST(PlotTest, ZoomToggle) {
  splot::Plot plot;
  EXPECT_TRUE(plot.isZoomEnabled());
  plot.setZoomEnabled(false);
  EXPECT_FALSE(plot.isZoomEnabled());
}

TEST(PlotTest, PanToggle) {
  splot::Plot plot;
  EXPECT_TRUE(plot.isPanEnabled());
  plot.setPanEnabled(false);
  EXPECT_FALSE(plot.isPanEnabled());
}

TEST(PlotTest, RectZoomToggle) {
  splot::Plot plot;
  EXPECT_FALSE(plot.isRectZoomEnabled());
  plot.setRectZoomEnabled(true);
  EXPECT_TRUE(plot.isRectZoomEnabled());
}

// --- Component Access ---

TEST(PlotTest, ComponentAccessAfterInit) {
  splot::Plot plot;
  plot.init();

  // These should not crash (components are created during init)
  auto& x = plot.xAxis();
  auto& y = plot.yAxis();
  auto& g = plot.grid();
  auto& m = plot.magnifier();
  auto& p = plot.panner();
  auto& z = plot.zoomer();
  (void)x;
  (void)y;
  (void)g;
  (void)m;
  (void)p;
  (void)z;
}

// --- Input Dispatch ---

TEST(PlotTest, ScrollEventDispatchesToMagnifier) {
  splot::Plot plot;
  plot.init();
  plot.setXRange(splot::RangeD(0.0, 10.0));
  plot.setYRange(splot::RangeD(-1.0, 1.0));
  plot.plotArea().setCanvasSize(800, 600);

  auto x_range_before = plot.plotArea().xScaleMap().dataRange();

  // Scroll up (zoom in) at center
  splot::ScrollEvent scroll{ 400.0, 300.0, 0.0, 1.0, 0 };
  plot.onScroll(scroll);

  auto x_range_after = plot.plotArea().xScaleMap().dataRange();
  // Range should shrink (zoomed in)
  EXPECT_LT(x_range_after.max - x_range_after.min, x_range_before.max - x_range_before.min);
}

TEST(PlotTest, ScrollEventBlockedWhenZoomDisabled) {
  splot::Plot plot;
  plot.init();
  plot.setXRange(splot::RangeD(0.0, 10.0));
  plot.setYRange(splot::RangeD(-1.0, 1.0));
  plot.plotArea().setCanvasSize(800, 600);
  plot.setZoomEnabled(false);

  auto x_range_before = plot.plotArea().xScaleMap().dataRange();

  splot::ScrollEvent scroll{ 400.0, 300.0, 0.0, 1.0, 0 };
  plot.onScroll(scroll);

  auto x_range_after = plot.plotArea().xScaleMap().dataRange();
  EXPECT_DOUBLE_EQ(x_range_after.min, x_range_before.min);
  EXPECT_DOUBLE_EQ(x_range_after.max, x_range_before.max);
}

// --- Renderer Access ---

TEST(PlotTest, RendererAccessAfterInit) {
  splot::Plot plot;
  plot.init();

  // Should not crash and return valid references
  auto& lr = plot.lineRenderer();
  auto& mr = plot.markerRenderer();
  auto& tr = plot.textRenderer();
  (void)lr;
  (void)mr;
  (void)tr;
}

// --- Legend Integration ---

TEST(PlotTest, LegendDefaultHidden) {
  splot::Plot plot;
  plot.init();
  EXPECT_FALSE(plot.isLegendVisible());
}

TEST(PlotTest, LegendVisibilityToggle) {
  splot::Plot plot;
  plot.init();
  plot.setLegendVisible(true);
  EXPECT_TRUE(plot.isLegendVisible());
  plot.setLegendVisible(false);
  EXPECT_FALSE(plot.isLegendVisible());
}

TEST(PlotTest, LegendPositionSet) {
  splot::Plot plot;
  plot.init();
  plot.setLegendPosition(splot::LegendPosition::TopLeft);
  EXPECT_EQ(plot.legend().position(), splot::LegendPosition::TopLeft);
  plot.setLegendPosition(splot::LegendPosition::BottomRight);
  EXPECT_EQ(plot.legend().position(), splot::LegendPosition::BottomRight);
}

TEST(PlotTest, LegendAddItem) {
  splot::Plot plot;
  plot.init();
  auto item = plot.legend().addItem("Test Curve", splot::Color::red());
  EXPECT_EQ(plot.legend().itemCount(), 1u);
  EXPECT_EQ(item->name(), "Test Curve");
}

// --- Marker Integration ---

TEST(PlotTest, MarkerAddAndAccess) {
  splot::Plot plot;
  plot.init();
  EXPECT_EQ(plot.markerCount(), 0u);

  auto& m = plot.addMarker(splot::MarkerType::POINT, splot::Point2D(5.0, 3.0));
  EXPECT_EQ(plot.markerCount(), 1u);
  EXPECT_EQ(m.type(), splot::MarkerType::POINT);
  EXPECT_DOUBLE_EQ(m.position().x, 5.0);
  EXPECT_DOUBLE_EQ(m.position().y, 3.0);
}

TEST(PlotTest, MarkerMultipleTypes) {
  splot::Plot plot;
  plot.init();

  plot.addMarker(splot::MarkerType::HLINE, splot::Point2D(0.0, 100.0));
  plot.addMarker(splot::MarkerType::VLINE, splot::Point2D(2.5, 0.0));
  plot.addMarker(splot::MarkerType::POINT, splot::Point2D(1.0, 1.0));
  EXPECT_EQ(plot.markerCount(), 3u);
  EXPECT_EQ(plot.marker(0).type(), splot::MarkerType::HLINE);
  EXPECT_EQ(plot.marker(1).type(), splot::MarkerType::VLINE);
  EXPECT_EQ(plot.marker(2).type(), splot::MarkerType::POINT);
}

TEST(PlotTest, MarkerRemove) {
  splot::Plot plot;
  plot.init();

  plot.addMarker(splot::MarkerType::HLINE, splot::Point2D(0.0, 1.0));
  plot.addMarker(splot::MarkerType::VLINE, splot::Point2D(2.0, 0.0));
  EXPECT_EQ(plot.markerCount(), 2u);

  plot.removeMarker(0);
  EXPECT_EQ(plot.markerCount(), 1u);
  EXPECT_EQ(plot.marker(0).type(), splot::MarkerType::VLINE);
}

TEST(PlotTest, MarkerClear) {
  splot::Plot plot;
  plot.init();

  plot.addMarker(splot::MarkerType::POINT, splot::Point2D(1.0, 1.0));
  plot.addMarker(splot::MarkerType::POINT, splot::Point2D(2.0, 2.0));
  EXPECT_EQ(plot.markerCount(), 2u);

  plot.clearMarkers();
  EXPECT_EQ(plot.markerCount(), 0u);
}

TEST(PlotTest, MarkerConfiguration) {
  splot::Plot plot;
  plot.init();

  auto& m = plot.addMarker(splot::MarkerType::POINT, splot::Point2D(1.0, 1.0));
  m.setColor(splot::Color::red());
  m.setSize(15.0F);
  m.setShape(splot::MarkerShape::Diamond);
  EXPECT_EQ(m.shape(), splot::MarkerShape::Diamond);
  EXPECT_FLOAT_EQ(m.size(), 15.0F);
}

// --- Tracker Integration ---

TEST(PlotTest, TrackerDefaultDisabled) {
  splot::Plot plot;
  plot.init();
  EXPECT_FALSE(plot.isTrackerEnabled());
}

TEST(PlotTest, TrackerEnableDisable) {
  splot::Plot plot;
  plot.init();
  plot.setTrackerEnabled(true);
  EXPECT_TRUE(plot.isTrackerEnabled());
  plot.setTrackerEnabled(false);
  EXPECT_FALSE(plot.isTrackerEnabled());
}

TEST(PlotTest, TrackerModeSet) {
  splot::Plot plot;
  plot.init();
  plot.setTrackerMode(splot::TrackerMode::VALUE_NAME);
  EXPECT_EQ(plot.tracker().mode(), splot::TrackerMode::VALUE_NAME);
}

TEST(PlotTest, TrackerAddCurve) {
  splot::Plot plot;
  plot.init();

  splot::TrackedCurve tc;
  tc.name = "Signal";
  tc.color = splot::Color::blue();
  tc.value_at = [](double x) { return std::sin(x); };
  plot.tracker().addCurve(tc);
  // No crash — addCurve accepted the configuration
}

TEST(PlotTest, TrackerMouseMoveUpdatesPosition) {
  splot::Plot plot;
  plot.init();
  plot.setXRange(splot::RangeD(0.0, 10.0));
  plot.setYRange(splot::RangeD(-1.0, 1.0));
  plot.plotArea().setCanvasSize(800, 600);
  plot.setTrackerEnabled(true);

  // Move cursor into plot area
  splot::MouseMoveEvent move{ 400.0, 300.0, 0 };
  plot.onMouseMove(move);

  // Tracker should now be active (cursor inside plot area)
  EXPECT_TRUE(plot.tracker().isActive());
}

// --- valueAt / nearestPoint ---

TEST(PlotCurveTest, ValueAtEmptyReturnsNullopt) {
  splot::PlotCurve<> curve;
  EXPECT_FALSE(curve.valueAt(1.0).has_value());
}

TEST(PlotCurveTest, ValueAtSinglePoint) {
  splot::PlotCurve<> curve;
  curve.data().pushBack(5.0, 42.0);
  auto val = curve.valueAt(5.0);
  ASSERT_TRUE(val.has_value());
  EXPECT_DOUBLE_EQ(*val, 42.0);
}

TEST(PlotCurveTest, ValueAtInterpolatesMonotonic) {
  splot::PlotCurve<> curve;
  curve.data().pushBack(0.0, 0.0);
  curve.data().pushBack(1.0, 10.0);
  curve.data().pushBack(2.0, 20.0);

  // Midpoint interpolation
  auto val = curve.valueAt(0.5);
  ASSERT_TRUE(val.has_value());
  EXPECT_DOUBLE_EQ(*val, 5.0);

  val = curve.valueAt(1.5);
  ASSERT_TRUE(val.has_value());
  EXPECT_DOUBLE_EQ(*val, 15.0);
}

TEST(PlotCurveTest, ValueAtClampsToEnds) {
  splot::PlotCurve<> curve;
  curve.data().pushBack(1.0, 100.0);
  curve.data().pushBack(2.0, 200.0);
  curve.data().pushBack(3.0, 300.0);

  // Before first point
  auto val = curve.valueAt(0.0);
  ASSERT_TRUE(val.has_value());
  EXPECT_DOUBLE_EQ(*val, 100.0);

  // After last point
  val = curve.valueAt(10.0);
  ASSERT_TRUE(val.has_value());
  EXPECT_DOUBLE_EQ(*val, 300.0);
}

TEST(PlotCurveTest, ValueAtExactPoints) {
  splot::PlotCurve<> curve;
  curve.data().pushBack(0.0, 0.0);
  curve.data().pushBack(1.0, 10.0);
  curve.data().pushBack(2.0, 20.0);

  EXPECT_DOUBLE_EQ(*curve.valueAt(0.0), 0.0);
  EXPECT_DOUBLE_EQ(*curve.valueAt(1.0), 10.0);
  EXPECT_DOUBLE_EQ(*curve.valueAt(2.0), 20.0);
}

TEST(PlotCurveTest, ValueAtNonMonotonic) {
  splot::PlotCurve<> curve;
  // Non-monotonic X: 0, 2, 1, 3
  curve.data().pushBack(0.0, 10.0);
  curve.data().pushBack(2.0, 20.0);
  curve.data().pushBack(1.0, 30.0);
  curve.data().pushBack(3.0, 40.0);

  // Should find the closest X point (linear scan)
  auto val = curve.valueAt(0.9);  // closest to x=1.0 (index 2)
  ASSERT_TRUE(val.has_value());
  EXPECT_DOUBLE_EQ(*val, 30.0);
}

TEST(PlotCurveTest, NearestPointEmptyReturnsNullopt) {
  splot::PlotCurve<> curve;
  EXPECT_FALSE(curve.nearestPoint(1.0).has_value());
}

TEST(PlotCurveTest, NearestPointMonotonic) {
  splot::PlotCurve<> curve;
  curve.data().pushBack(0.0, 0.0);
  curve.data().pushBack(1.0, 10.0);
  curve.data().pushBack(2.0, 20.0);
  curve.data().pushBack(3.0, 30.0);

  // Closest to x=1.3 should be point (1.0, 10.0)
  auto pt = curve.nearestPoint(1.3);
  ASSERT_TRUE(pt.has_value());
  EXPECT_DOUBLE_EQ(pt->x, 1.0);
  EXPECT_DOUBLE_EQ(pt->y, 10.0);

  // Closest to x=1.7 should be point (2.0, 20.0)
  pt = curve.nearestPoint(1.7);
  ASSERT_TRUE(pt.has_value());
  EXPECT_DOUBLE_EQ(pt->x, 2.0);
  EXPECT_DOUBLE_EQ(pt->y, 20.0);
}

TEST(PlotCurveTest, NearestPointClampsToEnds) {
  splot::PlotCurve<> curve;
  curve.data().pushBack(1.0, 100.0);
  curve.data().pushBack(2.0, 200.0);

  auto pt = curve.nearestPoint(-10.0);
  ASSERT_TRUE(pt.has_value());
  EXPECT_DOUBLE_EQ(pt->x, 1.0);

  pt = curve.nearestPoint(100.0);
  ASSERT_TRUE(pt.has_value());
  EXPECT_DOUBLE_EQ(pt->x, 2.0);
}
