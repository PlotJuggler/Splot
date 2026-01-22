/**
 * @file test_plot_magnifier.cpp
 * @brief Unit tests for PlotMagnifier class
 *
 * Tests cover:
 * - Zoom centered on cursor position
 * - Zoom factor and direction
 * - Zoom modes (BOTH_AXES, X_AXIS, Y_AXIS)
 * - Zoom limits (min/max range)
 * - Keyboard zoom shortcuts
 */

#include <gtest/gtest.h>
#include <splot/plot_magnifier.h>
#include <splot/plot_area.h>
#include <splot/input_events.h>
#include <cmath>

using namespace splot;

// =============================================================================
// Basic Zoom Functionality
// =============================================================================

TEST(PlotMagnifier, ZoomInAtCenter) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(0, 0, 0, 0);  // No margins for simple math
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotMagnifier magnifier(area);

  // Zoom in at center (pixel 400, 300)
  ScrollEvent evt{};
  evt.x = 400.0;
  evt.y = 300.0;
  evt.dy = 1.0;  // Scroll up = zoom in
  evt.dx = 0.0;
  evt.timestamp = 0;

  magnifier.onScroll(evt);

  // Default zoom factor is 0.1, so zoom in multiplier is 0.9
  // New range should be 10.0 * 0.9 = 9.0
  double x_range = area.xScaleMap().dataMax() - area.xScaleMap().dataMin();
  double y_range = area.yScaleMap().dataMax() - area.yScaleMap().dataMin();

  EXPECT_NEAR(x_range, 9.0, 0.001);
  EXPECT_NEAR(y_range, 9.0, 0.001);

  // Center point should stay at pixel 400, 300
  // Original center was at data (5, 5)
  // After zoom, it should still be at data (5, 5)
  double center_x = area.pixelToDataX(400.0);
  double center_y = area.pixelToDataY(300.0);

  EXPECT_NEAR(center_x, 5.0, 0.001);
  EXPECT_NEAR(center_y, 5.0, 0.001);
}

TEST(PlotMagnifier, ZoomOutAtCenter) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(0, 0, 0, 0);
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotMagnifier magnifier(area);

  // Zoom out at center
  ScrollEvent evt{};
  evt.x = 400.0;
  evt.y = 300.0;
  evt.dy = -1.0;  // Scroll down = zoom out
  evt.dx = 0.0;
  evt.timestamp = 0;

  magnifier.onScroll(evt);

  // Zoom out multiplier is 1.1
  // New range should be 10.0 * 1.1 = 11.0
  double x_range = area.xScaleMap().dataMax() - area.xScaleMap().dataMin();
  double y_range = area.yScaleMap().dataMax() - area.yScaleMap().dataMin();

  EXPECT_NEAR(x_range, 11.0, 0.001);
  EXPECT_NEAR(y_range, 11.0, 0.001);
}

TEST(PlotMagnifier, ZoomCenteredOnCursor) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(0, 0, 0, 0);
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotMagnifier magnifier(area);

  // Zoom in at off-center position (pixel 600, 450)
  // This maps to data (7.5, 7.5)
  double cursor_x_before = area.pixelToDataX(600.0);
  double cursor_y_before = area.pixelToDataY(450.0);

  ScrollEvent evt{};
  evt.x = 600.0;
  evt.y = 450.0;
  evt.dy = 1.0;  // Zoom in
  evt.dx = 0.0;
  evt.timestamp = 0;

  magnifier.onScroll(evt);

  // After zoom, cursor should still point to same data location
  double cursor_x_after = area.pixelToDataX(600.0);
  double cursor_y_after = area.pixelToDataY(450.0);

  EXPECT_NEAR(cursor_x_after, cursor_x_before, 0.001);
  EXPECT_NEAR(cursor_y_after, cursor_y_before, 0.001);
}

// =============================================================================
// Zoom Factor
// =============================================================================

TEST(PlotMagnifier, CustomZoomFactor) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(0, 0, 0, 0);
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotMagnifier magnifier(area);
  magnifier.setZoomFactor(0.2);  // 20% zoom per tick

  ScrollEvent evt{};
  evt.x = 400.0;
  evt.y = 300.0;
  evt.dy = 1.0;  // Zoom in
  evt.dx = 0.0;
  evt.timestamp = 0;

  magnifier.onScroll(evt);

  // Zoom in multiplier is 1.0 - 0.2 = 0.8
  // New range should be 10.0 * 0.8 = 8.0
  double x_range = area.xScaleMap().dataMax() - area.xScaleMap().dataMin();

  EXPECT_NEAR(x_range, 8.0, 0.001);
}

// =============================================================================
// Zoom Modes
// =============================================================================

TEST(PlotMagnifier, ZoomXAxisOnly) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(0, 0, 0, 0);
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotMagnifier magnifier(area);
  magnifier.setZoomMode(ZoomMode::X_AXIS);

  ScrollEvent evt{};
  evt.x = 400.0;
  evt.y = 300.0;
  evt.dy = 1.0;  // Zoom in
  evt.dx = 0.0;
  evt.timestamp = 0;

  magnifier.onScroll(evt);

  // Only X axis should zoom
  double x_range = area.xScaleMap().dataMax() - area.xScaleMap().dataMin();
  double y_range = area.yScaleMap().dataMax() - area.yScaleMap().dataMin();

  EXPECT_NEAR(x_range, 9.0, 0.001);   // Zoomed
  EXPECT_NEAR(y_range, 10.0, 0.001);  // Unchanged
}

TEST(PlotMagnifier, ZoomYAxisOnly) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(0, 0, 0, 0);
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotMagnifier magnifier(area);
  magnifier.setZoomMode(ZoomMode::Y_AXIS);

  ScrollEvent evt{};
  evt.x = 400.0;
  evt.y = 300.0;
  evt.dy = 1.0;  // Zoom in
  evt.dx = 0.0;
  evt.timestamp = 0;

  magnifier.onScroll(evt);

  // Only Y axis should zoom
  double x_range = area.xScaleMap().dataMax() - area.xScaleMap().dataMin();
  double y_range = area.yScaleMap().dataMax() - area.yScaleMap().dataMin();

  EXPECT_NEAR(x_range, 10.0, 0.001);  // Unchanged
  EXPECT_NEAR(y_range, 9.0, 0.001);   // Zoomed
}

// =============================================================================
// Zoom Limits
// =============================================================================

TEST(PlotMagnifier, MinRangeLimit) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(0, 0, 0, 0);
  area.setXRange(splot::RangeD(0.0, 0.01));  // Very small range
  area.setYRange(splot::RangeD(0.0, 0.01));

  PlotMagnifier magnifier(area);
  magnifier.setMinRange(0.005);  // Minimum range of 0.005

  // Try to zoom in (should be limited)
  ScrollEvent evt{};
  evt.x = 400.0;
  evt.y = 300.0;
  evt.dy = 1.0;  // Zoom in
  evt.dx = 0.0;
  evt.timestamp = 0;

  magnifier.onScroll(evt);

  // Should be limited to min range
  double x_range = area.xScaleMap().dataMax() - area.xScaleMap().dataMin();
  double y_range = area.yScaleMap().dataMax() - area.yScaleMap().dataMin();

  EXPECT_GE(x_range, 0.005);
  EXPECT_GE(y_range, 0.005);
}

TEST(PlotMagnifier, MaxRangeLimit) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(0, 0, 0, 0);
  area.setXRange(splot::RangeD(0.0, 100.0));
  area.setYRange(splot::RangeD(0.0, 100.0));

  PlotMagnifier magnifier(area);
  magnifier.setMaxRange(150.0);  // Maximum range of 150

  // Try to zoom out (should be limited)
  ScrollEvent evt{};
  evt.x = 400.0;
  evt.y = 300.0;
  evt.dy = -1.0;  // Zoom out
  evt.dx = 0.0;
  evt.timestamp = 0;

  magnifier.onScroll(evt);

  // Should be limited to max range
  double x_range = area.xScaleMap().dataMax() - area.xScaleMap().dataMin();
  double y_range = area.yScaleMap().dataMax() - area.yScaleMap().dataMin();

  EXPECT_LE(x_range, 150.0);
  EXPECT_LE(y_range, 150.0);
}

// =============================================================================
// Keyboard Shortcuts
// =============================================================================

TEST(PlotMagnifier, KeyboardZoomIn) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(0, 0, 0, 0);
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotMagnifier magnifier(area);

  // Ctrl+Up Arrow (zoom in)
  KeyEvent evt{};
  evt.key = KEY_UP;
  evt.pressed = true;
  evt.ctrl = true;
  evt.shift = false;
  evt.alt = false;
  evt.timestamp = 0;

  magnifier.onKey(evt);

  // Should zoom in (centered on plot area center)
  double x_range = area.xScaleMap().dataMax() - area.xScaleMap().dataMin();
  double y_range = area.yScaleMap().dataMax() - area.yScaleMap().dataMin();

  EXPECT_LT(x_range, 10.0);  // Range decreased
  EXPECT_LT(y_range, 10.0);
}

TEST(PlotMagnifier, KeyboardZoomOut) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(0, 0, 0, 0);
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotMagnifier magnifier(area);

  // Ctrl+Down Arrow (zoom out)
  KeyEvent evt{};
  evt.key = KEY_DOWN;
  evt.pressed = true;
  evt.ctrl = true;
  evt.shift = false;
  evt.alt = false;
  evt.timestamp = 0;

  magnifier.onKey(evt);

  // Should zoom out
  double x_range = area.xScaleMap().dataMax() - area.xScaleMap().dataMin();
  double y_range = area.yScaleMap().dataMax() - area.yScaleMap().dataMin();

  EXPECT_GT(x_range, 10.0);  // Range increased
  EXPECT_GT(y_range, 10.0);
}

TEST(PlotMagnifier, KeyboardRequiresCtrl) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(0, 0, 0, 0);
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotMagnifier magnifier(area);

  // Up arrow without Ctrl (should not zoom)
  KeyEvent evt{};
  evt.key = KEY_UP;
  evt.pressed = true;
  evt.ctrl = false;  // No Ctrl
  evt.shift = false;
  evt.alt = false;
  evt.timestamp = 0;

  bool consumed = magnifier.onKey(evt);

  EXPECT_FALSE(consumed);  // Event not handled

  // Range should be unchanged
  double x_range = area.xScaleMap().dataMax() - area.xScaleMap().dataMin();
  EXPECT_NEAR(x_range, 10.0, 0.001);
}

// =============================================================================
// Event Consumption
// =============================================================================

TEST(PlotMagnifier, ScrollEventConsumed) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(0, 0, 0, 0);
  area.setXRange(splot::RangeD(0.0, 10.0));
  area.setYRange(splot::RangeD(0.0, 10.0));

  PlotMagnifier magnifier(area);

  ScrollEvent evt{};
  evt.x = 400.0;
  evt.y = 300.0;
  evt.dy = 1.0;
  evt.dx = 0.0;
  evt.timestamp = 0;

  bool consumed = magnifier.onScroll(evt);

  EXPECT_TRUE(consumed);  // Magnifier should consume scroll events
}
