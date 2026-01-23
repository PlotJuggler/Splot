/**
 * @file test_plot_text.cpp
 * @brief Unit tests for PlotText class
 */

#include <gtest/gtest.h>

#include "splot/color.h"
#include "splot/point.h"
#include "splot/plot_text.h"

using namespace splot;

// ============================================================================
// PlotText Construction Tests
// ============================================================================

TEST(PlotText, Construction) {
  PlotText text(Point2D(5.0, 3.0), "Hello");
  EXPECT_DOUBLE_EQ(text.position().x, 5.0);
  EXPECT_DOUBLE_EQ(text.position().y, 3.0);
  EXPECT_EQ(text.text(), "Hello");
}

TEST(PlotText, ConstructionEmptyText) {
  PlotText text(Point2D(0.0, 0.0), "");
  EXPECT_TRUE(text.text().empty());
}

// ============================================================================
// PlotText Position Tests
// ============================================================================

TEST(PlotText, SetPosition) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  text.setPosition(Point2D(10.0, 20.0));
  EXPECT_DOUBLE_EQ(text.position().x, 10.0);
  EXPECT_DOUBLE_EQ(text.position().y, 20.0);
}

// ============================================================================
// PlotText Content Tests
// ============================================================================

TEST(PlotText, SetText) {
  PlotText text(Point2D(0.0, 0.0), "Original");
  text.setText("Changed");
  EXPECT_EQ(text.text(), "Changed");
}

// ============================================================================
// PlotText Appearance Tests
// ============================================================================

TEST(PlotText, DefaultColor) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  // Default is black
  EXPECT_FLOAT_EQ(text.color().r, 0.0F);
  EXPECT_FLOAT_EQ(text.color().g, 0.0F);
  EXPECT_FLOAT_EQ(text.color().b, 0.0F);
}

TEST(PlotText, SetColor) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  text.setColor(Color::red());
  EXPECT_FLOAT_EQ(text.color().r, 1.0F);
}

TEST(PlotText, DefaultFontSize) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  EXPECT_FLOAT_EQ(text.fontSize(), 14.0F);
}

TEST(PlotText, SetFontSize) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  text.setFontSize(20.0F);
  EXPECT_FLOAT_EQ(text.fontSize(), 20.0F);
}

TEST(PlotText, DefaultAlign) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  EXPECT_EQ(text.align(), TextAlign::LEFT);
}

TEST(PlotText, SetAlign) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  text.setAlign(TextAlign::CENTER);
  EXPECT_EQ(text.align(), TextAlign::CENTER);
}

TEST(PlotText, DefaultBaseline) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  EXPECT_EQ(text.baseline(), TextBaseline::TOP);
}

TEST(PlotText, SetBaseline) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  text.setBaseline(TextBaseline::BOTTOM);
  EXPECT_EQ(text.baseline(), TextBaseline::BOTTOM);
}

// ============================================================================
// PlotText Background Tests
// ============================================================================

TEST(PlotText, DefaultBackgroundDisabled) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  EXPECT_FALSE(text.isBackgroundEnabled());
}

TEST(PlotText, EnableBackground) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  text.setBackgroundEnabled(true);
  EXPECT_TRUE(text.isBackgroundEnabled());
}

TEST(PlotText, DefaultBackgroundColor) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  // Default is semi-transparent white
  EXPECT_FLOAT_EQ(text.backgroundColor().r, 1.0F);
  EXPECT_FLOAT_EQ(text.backgroundColor().g, 1.0F);
  EXPECT_FLOAT_EQ(text.backgroundColor().b, 1.0F);
  EXPECT_FLOAT_EQ(text.backgroundColor().a, 0.9F);
}

TEST(PlotText, SetBackgroundColor) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  text.setBackgroundColor(Color::rgba(1.0F, 1.0F, 0.0F, 0.8F));
  EXPECT_FLOAT_EQ(text.backgroundColor().r, 1.0F);
  EXPECT_FLOAT_EQ(text.backgroundColor().g, 1.0F);
  EXPECT_FLOAT_EQ(text.backgroundColor().b, 0.0F);
  EXPECT_FLOAT_EQ(text.backgroundColor().a, 0.8F);
}

TEST(PlotText, DefaultPadding) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  EXPECT_FLOAT_EQ(text.padding(), 4.0F);
}

TEST(PlotText, SetPadding) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  text.setPadding(8.0F);
  EXPECT_FLOAT_EQ(text.padding(), 8.0F);
}

// ============================================================================
// PlotText Visibility Tests
// ============================================================================

TEST(PlotText, DefaultVisible) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  EXPECT_TRUE(text.isVisible());
}

TEST(PlotText, SetVisible) {
  PlotText text(Point2D(0.0, 0.0), "Test");
  text.setVisible(false);
  EXPECT_FALSE(text.isVisible());
}

// ============================================================================
// PlotText Move Semantics Tests
// ============================================================================

TEST(PlotText, MoveConstruct) {
  PlotText original(Point2D(5.0, 3.0), "Hello");
  original.setColor(Color::blue());
  original.setBackgroundEnabled(true);

  PlotText moved(std::move(original));
  EXPECT_DOUBLE_EQ(moved.position().x, 5.0);
  EXPECT_DOUBLE_EQ(moved.position().y, 3.0);
  EXPECT_EQ(moved.text(), "Hello");
  EXPECT_FLOAT_EQ(moved.color().b, 1.0F);
  EXPECT_TRUE(moved.isBackgroundEnabled());
}

TEST(PlotText, MoveAssign) {
  PlotText original(Point2D(10.0, 20.0), "World");
  original.setFontSize(24.0F);

  PlotText target(Point2D(0.0, 0.0), "");
  target = std::move(original);

  EXPECT_DOUBLE_EQ(target.position().x, 10.0);
  EXPECT_DOUBLE_EQ(target.position().y, 20.0);
  EXPECT_EQ(target.text(), "World");
  EXPECT_FLOAT_EQ(target.fontSize(), 24.0F);
}
