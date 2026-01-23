/**
 * @file test_plot_marker.cpp
 * @brief Unit tests for PlotMarker class
 */

#include <gtest/gtest.h>

#include "splot/color.h"
#include "splot/curve_attributes.h"
#include "splot/plot_marker.h"
#include "splot/point.h"

using namespace splot;

// ============================================================================
// PlotMarker Construction Tests
// ============================================================================

TEST(PlotMarker, ConstructPoint) {
  PlotMarker marker(MarkerType::POINT, Point2D(5.0, 3.0));
  EXPECT_EQ(marker.type(), MarkerType::POINT);
  EXPECT_DOUBLE_EQ(marker.position().x, 5.0);
  EXPECT_DOUBLE_EQ(marker.position().y, 3.0);
}

TEST(PlotMarker, ConstructHLine) {
  PlotMarker marker(MarkerType::HLINE, Point2D(0.0, 100.0));
  EXPECT_EQ(marker.type(), MarkerType::HLINE);
  EXPECT_DOUBLE_EQ(marker.position().y, 100.0);
}

TEST(PlotMarker, ConstructVLine) {
  PlotMarker marker(MarkerType::VLINE, Point2D(2.5, 0.0));
  EXPECT_EQ(marker.type(), MarkerType::VLINE);
  EXPECT_DOUBLE_EQ(marker.position().x, 2.5);
}

// ============================================================================
// PlotMarker Position Tests
// ============================================================================

TEST(PlotMarker, SetPosition) {
  PlotMarker marker(MarkerType::POINT, Point2D(0.0, 0.0));
  marker.setPosition(Point2D(10.0, 20.0));
  EXPECT_DOUBLE_EQ(marker.position().x, 10.0);
  EXPECT_DOUBLE_EQ(marker.position().y, 20.0);
}

// ============================================================================
// PlotMarker Point Properties Tests
// ============================================================================

TEST(PlotMarker, DefaultShape) {
  PlotMarker marker(MarkerType::POINT, Point2D(0.0, 0.0));
  EXPECT_EQ(marker.shape(), MarkerShape::Circle);
}

TEST(PlotMarker, SetShape) {
  PlotMarker marker(MarkerType::POINT, Point2D(0.0, 0.0));
  marker.setShape(MarkerShape::Diamond);
  EXPECT_EQ(marker.shape(), MarkerShape::Diamond);
}

TEST(PlotMarker, DefaultSize) {
  PlotMarker marker(MarkerType::POINT, Point2D(0.0, 0.0));
  EXPECT_FLOAT_EQ(marker.size(), 8.0F);
}

TEST(PlotMarker, SetSize) {
  PlotMarker marker(MarkerType::POINT, Point2D(0.0, 0.0));
  marker.setSize(16.0F);
  EXPECT_FLOAT_EQ(marker.size(), 16.0F);
}

// ============================================================================
// PlotMarker Line Properties Tests
// ============================================================================

TEST(PlotMarker, DefaultLineStyle) {
  PlotMarker marker(MarkerType::HLINE, Point2D(0.0, 0.0));
  EXPECT_EQ(marker.lineStyle(), LineStyle::SOLID);
}

TEST(PlotMarker, SetLineStyleDashed) {
  PlotMarker marker(MarkerType::HLINE, Point2D(0.0, 50.0));
  marker.setLineStyle(LineStyle::DASHED);
  EXPECT_EQ(marker.lineStyle(), LineStyle::DASHED);
}

TEST(PlotMarker, SetLineStyleDotted) {
  PlotMarker marker(MarkerType::VLINE, Point2D(5.0, 0.0));
  marker.setLineStyle(LineStyle::DOTTED);
  EXPECT_EQ(marker.lineStyle(), LineStyle::DOTTED);
}

TEST(PlotMarker, DefaultLineWidth) {
  PlotMarker marker(MarkerType::HLINE, Point2D(0.0, 0.0));
  EXPECT_FLOAT_EQ(marker.lineWidth(), 1.0F);
}

TEST(PlotMarker, SetLineWidth) {
  PlotMarker marker(MarkerType::HLINE, Point2D(0.0, 0.0));
  marker.setLineWidth(2.5F);
  EXPECT_FLOAT_EQ(marker.lineWidth(), 2.5F);
}

// ============================================================================
// PlotMarker Common Properties Tests
// ============================================================================

TEST(PlotMarker, DefaultColor) {
  PlotMarker marker(MarkerType::POINT, Point2D(0.0, 0.0));
  // Default is red
  EXPECT_FLOAT_EQ(marker.color().r, 1.0F);
  EXPECT_FLOAT_EQ(marker.color().g, 0.0F);
  EXPECT_FLOAT_EQ(marker.color().b, 0.0F);
}

TEST(PlotMarker, SetColor) {
  PlotMarker marker(MarkerType::POINT, Point2D(0.0, 0.0));
  marker.setColor(Color::blue());
  EXPECT_FLOAT_EQ(marker.color().b, 1.0F);
}

TEST(PlotMarker, DefaultVisible) {
  PlotMarker marker(MarkerType::POINT, Point2D(0.0, 0.0));
  EXPECT_TRUE(marker.isVisible());
}

TEST(PlotMarker, SetVisible) {
  PlotMarker marker(MarkerType::POINT, Point2D(0.0, 0.0));
  marker.setVisible(false);
  EXPECT_FALSE(marker.isVisible());
}

TEST(PlotMarker, DefaultLabel) {
  PlotMarker marker(MarkerType::POINT, Point2D(0.0, 0.0));
  EXPECT_TRUE(marker.label().empty());
}

TEST(PlotMarker, SetLabel) {
  PlotMarker marker(MarkerType::POINT, Point2D(0.0, 0.0));
  marker.setLabel("Anomaly");
  EXPECT_EQ(marker.label(), "Anomaly");
}

// ============================================================================
// PlotMarker Move Semantics Tests
// ============================================================================

TEST(PlotMarker, MoveConstruct) {
  PlotMarker original(MarkerType::POINT, Point2D(5.0, 3.0));
  original.setColor(Color::green());
  original.setLabel("Test");

  PlotMarker moved(std::move(original));
  EXPECT_EQ(moved.type(), MarkerType::POINT);
  EXPECT_DOUBLE_EQ(moved.position().x, 5.0);
  EXPECT_DOUBLE_EQ(moved.position().y, 3.0);
  EXPECT_FLOAT_EQ(moved.color().g, 1.0F);
  EXPECT_EQ(moved.label(), "Test");
}

TEST(PlotMarker, MoveAssign) {
  PlotMarker original(MarkerType::HLINE, Point2D(0.0, 100.0));
  original.setLineStyle(LineStyle::DASHED);

  PlotMarker target(MarkerType::POINT, Point2D(0.0, 0.0));
  target = std::move(original);

  EXPECT_EQ(target.type(), MarkerType::HLINE);
  EXPECT_DOUBLE_EQ(target.position().y, 100.0);
  EXPECT_EQ(target.lineStyle(), LineStyle::DASHED);
}
