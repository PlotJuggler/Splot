/**
 * @file test_plot_panner.cpp
 * @brief Unit tests for PlotPanner class
 *
 * Tests cover:
 * - Basic pan functionality (mouse drag)
 * - Pan modes (BOTH_AXES, X_AXIS, Y_AXIS)
 * - Pan button configuration
 * - Pan limits
 * - Event consumption
 */

#include <gtest/gtest.h>
#include <splot/plot_panner.h>
#include <splot/plot_area.h>
#include <splot/input_events.h>
#include <cmath>

using namespace splot;

// =============================================================================
// Basic Pan Functionality
// =============================================================================

TEST(PlotPanner, PanRightMovesViewLeft) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotPanner panner(area);
  panner.setPanButton(PanButton::LEFT);  // Use left button for simpler test

  // Start pan at center
  MouseButtonEvent press{};
  press.x = 400.0;
  press.y = 300.0;
  press.button = 0;  // Left button
  press.pressed = true;
  press.timestamp = 0;

  panner.onMouseButton(press);
  EXPECT_TRUE(panner.isPanning());

  // Drag right (100 pixels)
  MouseMoveEvent move{};
  move.x = 500.0;
  move.y = 300.0;
  move.dx = 100.0;
  move.dy = 0.0;
  move.timestamp = 1;

  panner.onMouseMove(move);

  // Dragging right should move view left (data values decrease)
  // 100 pixels = 10.0 data range / 800 pixels * 100 = 1.25 data units
  double expected_shift = -1.25;

  EXPECT_NEAR(area.xScaleMap().dataRange().min, 0.0 + expected_shift, 0.01);
  EXPECT_NEAR(area.xScaleMap().dataRange().max, 10.0 + expected_shift, 0.01);

  // Y axis should be unchanged (only moved horizontally)
  EXPECT_NEAR(area.yScaleMap().dataRange().min, 0.0, 0.001);
  EXPECT_NEAR(area.yScaleMap().dataRange().max, 10.0, 0.001);
}

TEST(PlotPanner, PanDownMovesView) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));
  area.setYAxisInverted(true);  // Default: pixel 0 at top, data 0 at bottom

  PlotPanner panner(area);
  panner.setPanButton(PanButton::LEFT);

  double y_min_before = area.yScaleMap().dataRange().min;

  // Start pan
  MouseButtonEvent press{};
  press.x = 400.0;
  press.y = 300.0;
  press.button = 0;
  press.pressed = true;
  press.timestamp = 0;

  panner.onMouseButton(press);

  // Drag down (100 pixels)
  MouseMoveEvent move{};
  move.x = 400.0;
  move.y = 400.0;
  move.dx = 0.0;
  move.dy = 100.0;
  move.timestamp = 1;

  panner.onMouseMove(move);

  // Y axis should have changed (direction depends on implementation)
  double y_min_after = area.yScaleMap().dataRange().min;
  EXPECT_NE(y_min_after, y_min_before);

  // X axis should be unchanged
  EXPECT_NEAR(area.xScaleMap().dataRange().min, 0.0, 0.001);
  EXPECT_NEAR(area.xScaleMap().dataRange().max, 10.0, 0.001);
}

TEST(PlotPanner, ReleaseStopsPan) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotPanner panner(area);
  panner.setPanButton(PanButton::LEFT);

  // Start pan
  MouseButtonEvent press{};
  press.x = 400.0;
  press.y = 300.0;
  press.button = 0;
  press.pressed = true;
  press.timestamp = 0;

  panner.onMouseButton(press);
  EXPECT_TRUE(panner.isPanning());

  // Release
  MouseButtonEvent release{};
  release.x = 400.0;
  release.y = 300.0;
  release.button = 0;
  release.pressed = false;
  release.timestamp = 1;

  panner.onMouseButton(release);
  EXPECT_FALSE(panner.isPanning());

  // Move after release should not pan
  double x_min_before = area.xScaleMap().dataRange().min;

  MouseMoveEvent move{};
  move.x = 500.0;
  move.y = 300.0;
  move.dx = 100.0;
  move.dy = 0.0;
  move.timestamp = 2;

  panner.onMouseMove(move);

  // Should not have changed
  EXPECT_NEAR(area.xScaleMap().dataRange().min, x_min_before, 0.001);
}

// =============================================================================
// Pan Button Configuration
// =============================================================================

TEST(PlotPanner, MiddleButtonDefault) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotPanner panner(area);
  // Default is MIDDLE button

  // Left button should not start pan
  MouseButtonEvent left_press{};
  left_press.x = 400.0;
  left_press.y = 300.0;
  left_press.button = 0;  // Left
  left_press.pressed = true;
  left_press.timestamp = 0;

  panner.onMouseButton(left_press);
  EXPECT_FALSE(panner.isPanning());

  // Middle button should start pan
  MouseButtonEvent middle_press{};
  middle_press.x = 400.0;
  middle_press.y = 300.0;
  middle_press.button = 2;  // Middle
  middle_press.pressed = true;
  middle_press.timestamp = 1;

  panner.onMouseButton(middle_press);
  EXPECT_TRUE(panner.isPanning());
}

TEST(PlotPanner, RightButtonConfig) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotPanner panner(area);
  panner.setPanButton(PanButton::RIGHT);

  // Right button should start pan
  MouseButtonEvent press{};
  press.x = 400.0;
  press.y = 300.0;
  press.button = 1;  // Right
  press.pressed = true;
  press.timestamp = 0;

  panner.onMouseButton(press);
  EXPECT_TRUE(panner.isPanning());
}

// =============================================================================
// Pan Modes
// =============================================================================

TEST(PlotPanner, PanXAxisOnly) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotPanner panner(area);
  panner.setPanButton(PanButton::LEFT);
  panner.setPanMode(PanMode::X_AXIS);

  // Start pan
  MouseButtonEvent press{};
  press.x = 400.0;
  press.y = 300.0;
  press.button = 0;
  press.pressed = true;
  press.timestamp = 0;

  panner.onMouseButton(press);

  // Drag diagonally
  MouseMoveEvent move{};
  move.x = 500.0;
  move.y = 400.0;
  move.dx = 100.0;
  move.dy = 100.0;
  move.timestamp = 1;

  panner.onMouseMove(move);

  // Only X should change
  EXPECT_NE(area.xScaleMap().dataRange().min, 0.0);           // Changed
  EXPECT_NEAR(area.yScaleMap().dataRange().min, 0.0, 0.001);  // Unchanged
  EXPECT_NEAR(area.yScaleMap().dataRange().max, 10.0, 0.001);
}

TEST(PlotPanner, PanYAxisOnly) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotPanner panner(area);
  panner.setPanButton(PanButton::LEFT);
  panner.setPanMode(PanMode::Y_AXIS);

  // Start pan
  MouseButtonEvent press{};
  press.x = 400.0;
  press.y = 300.0;
  press.button = 0;
  press.pressed = true;
  press.timestamp = 0;

  panner.onMouseButton(press);

  // Drag diagonally
  MouseMoveEvent move{};
  move.x = 500.0;
  move.y = 400.0;
  move.dx = 100.0;
  move.dy = 100.0;
  move.timestamp = 1;

  panner.onMouseMove(move);

  // Only Y should change
  EXPECT_NEAR(area.xScaleMap().dataRange().min, 0.0, 0.001);  // Unchanged
  EXPECT_NEAR(area.xScaleMap().dataRange().max, 10.0, 0.001);
  EXPECT_NE(area.yScaleMap().dataRange().min, 0.0);  // Changed
}

// =============================================================================
// Pan Limits
// =============================================================================

TEST(PlotPanner, PanLimitsPreventOverPan) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotPanner panner(area);
  panner.setPanButton(PanButton::LEFT);
  panner.setLimits(splot::RectF::fromCoords(0.0, 0.0, 10.0, 10.0));  // Limit to data bounds
  panner.setLimitsEnabled(true);

  // Start pan
  MouseButtonEvent press{};
  press.x = 400.0;
  press.y = 300.0;
  press.button = 0;
  press.pressed = true;
  press.timestamp = 0;

  panner.onMouseButton(press);

  // Try to drag way beyond limits
  MouseMoveEvent move{};
  move.x = 800.0;  // Way right
  move.y = 300.0;
  move.dx = 400.0;
  move.dy = 0.0;
  move.timestamp = 1;

  panner.onMouseMove(move);

  // Should be clamped to limits
  EXPECT_GE(area.xScaleMap().dataRange().min, 0.0);
  EXPECT_LE(area.xScaleMap().dataRange().max, 10.0);
}

TEST(PlotPanner, LimitsDisabledByDefault) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotPanner panner(area);

  EXPECT_FALSE(panner.areLimitsEnabled());
}

TEST(PlotPanner, EnableDisableLimits) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  PlotPanner panner(area);

  panner.setLimitsEnabled(true);
  EXPECT_TRUE(panner.areLimitsEnabled());

  panner.setLimitsEnabled(false);
  EXPECT_FALSE(panner.areLimitsEnabled());
}

// =============================================================================
// Event Consumption
// =============================================================================

TEST(PlotPanner, ButtonPressConsumedWhenMatches) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });

  PlotPanner panner(area);
  panner.setPanButton(PanButton::MIDDLE);

  // Matching button press
  MouseButtonEvent press{};
  press.x = 400.0;
  press.y = 300.0;
  press.button = 2;  // Middle
  press.pressed = true;
  press.timestamp = 0;

  bool consumed = panner.onMouseButton(press);
  EXPECT_TRUE(consumed);
}

TEST(PlotPanner, ButtonPressNotConsumedWhenNoMatch) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });

  PlotPanner panner(area);
  panner.setPanButton(PanButton::MIDDLE);

  // Non-matching button press
  MouseButtonEvent press{};
  press.x = 400.0;
  press.y = 300.0;
  press.button = 0;  // Left, but expecting Middle
  press.pressed = true;
  press.timestamp = 0;

  bool consumed = panner.onMouseButton(press);
  EXPECT_FALSE(consumed);
}

TEST(PlotPanner, MoveConsumedDuringPan) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });

  PlotPanner panner(area);
  panner.setPanButton(PanButton::LEFT);

  // Start pan
  MouseButtonEvent press{};
  press.x = 400.0;
  press.y = 300.0;
  press.button = 0;
  press.pressed = true;
  press.timestamp = 0;

  panner.onMouseButton(press);

  // Move
  MouseMoveEvent move{};
  move.x = 450.0;
  move.y = 300.0;
  move.dx = 50.0;
  move.dy = 0.0;
  move.timestamp = 1;

  bool consumed = panner.onMouseMove(move);
  EXPECT_TRUE(consumed);
}

TEST(PlotPanner, MoveNotConsumedWhenNotPanning) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });

  PlotPanner panner(area);

  // Move without starting pan
  MouseMoveEvent move{};
  move.x = 450.0;
  move.y = 300.0;
  move.dx = 50.0;
  move.dy = 0.0;
  move.timestamp = 0;

  bool consumed = panner.onMouseMove(move);
  EXPECT_FALSE(consumed);
}

// =============================================================================
// Outside Plot Area
// =============================================================================

TEST(PlotPanner, PanNotStartedOutsidePlotArea) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 60, 40, 40, 60 });  // With margins
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotPanner panner(area);
  panner.setPanButton(PanButton::LEFT);

  // Click in margin area (outside plot)
  MouseButtonEvent press{};
  press.x = 30.0;  // In left margin
  press.y = 300.0;
  press.button = 0;
  press.pressed = true;
  press.timestamp = 0;

  bool consumed = panner.onMouseButton(press);
  EXPECT_FALSE(consumed);
  EXPECT_FALSE(panner.isPanning());
}
