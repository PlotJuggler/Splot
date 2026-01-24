/**
 * @file test_plot_area.cpp
 * @brief Unit tests for PlotArea class
 *
 * Tests cover:
 * - Canvas rect and margins
 * - X/Y ScaleMap management
 * - Auto-scaling from data bounds
 * - Manual scale bounds API
 * - Coordinate transformation helpers
 */

#include <gtest/gtest.h>
#include <splot/plot_area.h>
#include <cmath>

using namespace splot;

// =============================================================================
// Construction and Basic Properties
// =============================================================================

TEST(PlotArea, DefaultConstruction) {
  PlotArea area;
  // Should have reasonable defaults
  EXPECT_GT(area.width(), 0);
  EXPECT_GT(area.height(), 0);
}

TEST(PlotArea, SetCanvasSize) {
  PlotArea area;
  area.setCanvasSize(1280, 720);
  EXPECT_EQ(area.canvasWidth(), 1280);
  EXPECT_EQ(area.canvasHeight(), 720);
}

TEST(PlotArea, DefaultMargins) {
  PlotArea area;
  // Should have some default margins
  EXPECT_GE(area.margins().left, 0);
  EXPECT_GE(area.margins().right, 0);
  EXPECT_GE(area.margins().top, 0);
  EXPECT_GE(area.margins().bottom, 0);
}

TEST(PlotArea, SetMargins) {
  PlotArea area;
  area.setMargins(Margins{ 50, 20, 30, 60 });  // left, right, top, bottom
  EXPECT_EQ(area.margins().left, 50);
  EXPECT_EQ(area.margins().right, 20);
  EXPECT_EQ(area.margins().top, 30);
  EXPECT_EQ(area.margins().bottom, 60);
}

// =============================================================================
// Plot Area Calculation
// =============================================================================

TEST(PlotArea, PlotAreaAfterMargins) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 50, 30, 20, 40 });  // left, right, top, bottom

  // Plot area should be canvas minus margins
  // Width: 800 - 50 - 30 = 720
  // Height: 600 - 20 - 40 = 540
  EXPECT_EQ(area.width(), 720);
  EXPECT_EQ(area.height(), 540);

  // Plot area origin (top-left of plot region)
  EXPECT_EQ(area.left(), 50);
  EXPECT_EQ(area.top(), 20);
  EXPECT_EQ(area.right(), 770);   // 800 - 30
  EXPECT_EQ(area.bottom(), 560);  // 600 - 40
}

// =============================================================================
// ScaleMap Access
// =============================================================================

TEST(PlotArea, XScaleMapAccess) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 50, 30, 20, 40 });

  ScaleMap& xMap = area.xScaleMap();
  // Pixel range should match plot area width
  EXPECT_DOUBLE_EQ(xMap.pixelRange().min, 50.0);
  EXPECT_DOUBLE_EQ(xMap.pixelRange().max, 770.0);
}

TEST(PlotArea, YScaleMapAccess) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 50, 30, 20, 40 });

  ScaleMap& yMap = area.yScaleMap();
  // Pixel range should match plot area height
  // Y typically inverted: top pixel is min, bottom pixel is max
  EXPECT_DOUBLE_EQ(yMap.pixelRange().min, 20.0);
  EXPECT_DOUBLE_EQ(yMap.pixelRange().max, 560.0);
}

// =============================================================================
// Data Range Setting
// =============================================================================

TEST(PlotArea, SetXRange) {
  PlotArea area;
  area.setXRange(splot::RangeD(0.0, 100.0));

  ScaleMap& xMap = area.xScaleMap();
  EXPECT_DOUBLE_EQ(xMap.dataRange().min, 0.0);
  EXPECT_DOUBLE_EQ(xMap.dataRange().max, 100.0);
}

TEST(PlotArea, SetYRange) {
  PlotArea area;
  area.setYRange(splot::RangeD(-50.0, 150.0));

  ScaleMap& yMap = area.yScaleMap();
  EXPECT_DOUBLE_EQ(yMap.dataRange().min, -50.0);
  EXPECT_DOUBLE_EQ(yMap.dataRange().max, 150.0);
}

// =============================================================================
// Coordinate Transformation Helpers
// =============================================================================

TEST(PlotArea, DataToPixel) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });  // No margins for simple math
  area.setXRange(splot::RangeD(0.0, 100.0));
  area.setYRange(splot::RangeD(0.0, 100.0));

  // X: 0 -> 0, 100 -> 800, 50 -> 400
  double px = area.dataToPixelX(50.0);
  EXPECT_DOUBLE_EQ(px, 400.0);

  // Y: Note Y-axis typically inverted in screen coordinates
  // 0 data -> bottom pixel (600), 100 data -> top pixel (0)
  double py = area.dataToPixelY(50.0);
  EXPECT_DOUBLE_EQ(py, 300.0);  // Midpoint
}

TEST(PlotArea, PixelToData) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });
  area.setXRange(splot::RangeD(0.0, 100.0));
  area.setYRange(splot::RangeD(0.0, 100.0));

  // X: 400 pixel -> 50 data
  double dx = area.pixelToDataX(400.0);
  EXPECT_DOUBLE_EQ(dx, 50.0);

  // Y: 300 pixel -> 50 data
  double dy = area.pixelToDataY(300.0);
  EXPECT_DOUBLE_EQ(dy, 50.0);
}

TEST(PlotArea, DataToPixelWithMargins) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 100, 100, 50, 50 });  // Plot area: 600 x 500
  area.setXRange(splot::RangeD(0.0, 100.0));
  area.setYRange(splot::RangeD(0.0, 100.0));

  // Data 0 should map to left margin edge (100)
  EXPECT_DOUBLE_EQ(area.dataToPixelX(0.0), 100.0);
  // Data 100 should map to right edge (800 - 100 = 700)
  EXPECT_DOUBLE_EQ(area.dataToPixelX(100.0), 700.0);
  // Data 50 -> 400 (midpoint of 100-700)
  EXPECT_DOUBLE_EQ(area.dataToPixelX(50.0), 400.0);
}

// =============================================================================
// Auto-Scaling Tests
// =============================================================================

TEST(PlotArea, AutoScaleFromDataBounds) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });

  // Provide data bounds: fromCoords(x1, y1, x2, y2)
  area.autoScale(splot::RectF::fromCoords(-10.0, -5.0, 110.0, 55.0));

  ScaleMap& xMap = area.xScaleMap();
  ScaleMap& yMap = area.yScaleMap();

  EXPECT_DOUBLE_EQ(xMap.dataRange().min, -10.0);
  EXPECT_DOUBLE_EQ(xMap.dataRange().max, 110.0);
  EXPECT_DOUBLE_EQ(yMap.dataRange().min, -5.0);
  EXPECT_DOUBLE_EQ(yMap.dataRange().max, 55.0);
}

TEST(PlotArea, AutoScaleWithPadding) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });

  // Auto-scale with 10% padding
  area.autoScale(splot::RectF::fromCoords(0.0, 0.0, 100.0, 100.0), 0.1);

  ScaleMap& xMap = area.xScaleMap();
  ScaleMap& yMap = area.yScaleMap();

  // With 10% padding on each side: range = 100, padding = 10 each side
  EXPECT_DOUBLE_EQ(xMap.dataRange().min, -10.0);
  EXPECT_DOUBLE_EQ(xMap.dataRange().max, 110.0);
  EXPECT_DOUBLE_EQ(yMap.dataRange().min, -10.0);
  EXPECT_DOUBLE_EQ(yMap.dataRange().max, 110.0);
}

// =============================================================================
// Y-Axis Inversion Tests
// =============================================================================

TEST(PlotArea, YAxisInvertedByDefault) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });
  area.setYRange(splot::RangeD(0.0, 100.0));

  // Screen coordinates: Y=0 at top
  // Data coordinates: Y=0 typically at bottom
  // So data Y=0 should map to pixel Y=600 (bottom)
  // and data Y=100 should map to pixel Y=0 (top)
  double py0 = area.dataToPixelY(0.0);
  double py100 = area.dataToPixelY(100.0);

  EXPECT_DOUBLE_EQ(py0, 600.0);  // Bottom of screen
  EXPECT_DOUBLE_EQ(py100, 0.0);  // Top of screen
}

TEST(PlotArea, SetYAxisNotInverted) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 0, 0, 0, 0 });
  area.setYRange(splot::RangeD(0.0, 100.0));
  area.setYAxisInverted(false);

  // Without inversion: data Y=0 -> pixel Y=0
  double py0 = area.dataToPixelY(0.0);
  double py100 = area.dataToPixelY(100.0);

  EXPECT_DOUBLE_EQ(py0, 0.0);
  EXPECT_DOUBLE_EQ(py100, 600.0);
}

// =============================================================================
// Point Inside Tests
// =============================================================================

TEST(PlotArea, PixelInsidePlotArea) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 50, 50, 50, 50 });  // Plot area: 100-750 x 50-550

  EXPECT_TRUE(area.contains(400, 300));   // Center
  EXPECT_TRUE(area.contains(100, 100));   // Near top-left of plot area
  EXPECT_FALSE(area.contains(25, 300));   // In left margin
  EXPECT_FALSE(area.contains(775, 300));  // In right margin
  EXPECT_FALSE(area.contains(400, 25));   // In top margin
  EXPECT_FALSE(area.contains(400, 575));  // In bottom margin
}

// =============================================================================
// Resize Handling
// =============================================================================

TEST(PlotArea, ResizeUpdatesScaleMaps) {
  PlotArea area;
  area.setCanvasSize(800, 600);
  area.setMargins(Margins{ 50, 50, 50, 50 });
  area.setXRange(splot::RangeD(0.0, 100.0));
  area.setYRange(splot::RangeD(0.0, 100.0));

  // Resize canvas
  area.setCanvasSize(1600, 1200);

  ScaleMap& xMap = area.xScaleMap();
  ScaleMap& yMap = area.yScaleMap();

  // Pixel ranges should update (margins stay same, plot area grows)
  // New plot width: 1600 - 100 = 1500
  // New plot height: 1200 - 100 = 1100
  EXPECT_DOUBLE_EQ(xMap.pixelRange().min, 50.0);
  EXPECT_DOUBLE_EQ(xMap.pixelRange().max, 1550.0);

  // Data ranges should stay the same
  EXPECT_DOUBLE_EQ(xMap.dataRange().min, 0.0);
  EXPECT_DOUBLE_EQ(xMap.dataRange().max, 100.0);
}

// =============================================================================
// Robustness: Margins Exceeding Canvas Size
// =============================================================================

TEST(PlotArea, MarginsExceedCanvasWidth) {
  PlotArea area;
  area.setCanvasSize(100, 600);
  area.setMargins(Margins{ 60, 60, 0, 0 });  // total horizontal margins = 120 > 100

  // width() must never be negative (would wrap to huge value as size_t)
  EXPECT_GE(area.width(), 0);
}

TEST(PlotArea, MarginsExceedCanvasHeight) {
  PlotArea area;
  area.setCanvasSize(800, 50);
  area.setMargins(Margins{ 0, 0, 30, 30 });  // total vertical margins = 60 > 50

  EXPECT_GE(area.height(), 0);
}

TEST(PlotArea, MarginsEqualCanvas) {
  PlotArea area;
  area.setCanvasSize(100, 100);
  area.setMargins(Margins{ 50, 50, 50, 50 });  // exactly fills canvas

  EXPECT_EQ(area.width(), 0);
  EXPECT_EQ(area.height(), 0);
}

TEST(PlotArea, ZeroCanvasSize) {
  PlotArea area;
  area.setCanvasSize(0, 0);

  EXPECT_GE(area.width(), 0);
  EXPECT_GE(area.height(), 0);
}
