/**
 * @file test_plot_legend.cpp
 * @brief Unit tests for PlotLegend and LegendItem classes
 */

#include <gtest/gtest.h>

#include "splot/color.h"
#include "splot/input_events.h"
#include "splot/legend_item.h"
#include "splot/plot_legend.h"

using namespace splot;

// ============================================================================
// Color Tests
// ============================================================================

TEST(Color, DefaultValues) {
    Color c;
    EXPECT_FLOAT_EQ(c.r, 0.0F);
    EXPECT_FLOAT_EQ(c.g, 0.0F);
    EXPECT_FLOAT_EQ(c.b, 0.0F);
    EXPECT_FLOAT_EQ(c.a, 1.0F);
}

TEST(Color, RgbFactory) {
    Color c = Color::rgb(0.5F, 0.6F, 0.7F);
    EXPECT_FLOAT_EQ(c.r, 0.5F);
    EXPECT_FLOAT_EQ(c.g, 0.6F);
    EXPECT_FLOAT_EQ(c.b, 0.7F);
    EXPECT_FLOAT_EQ(c.a, 1.0F);
}

TEST(Color, RgbaFactory) {
    Color c = Color::rgba(0.1F, 0.2F, 0.3F, 0.4F);
    EXPECT_FLOAT_EQ(c.r, 0.1F);
    EXPECT_FLOAT_EQ(c.g, 0.2F);
    EXPECT_FLOAT_EQ(c.b, 0.3F);
    EXPECT_FLOAT_EQ(c.a, 0.4F);
}

TEST(Color, ToUint32) {
    Color c = Color::rgba(1.0F, 0.5F, 0.0F, 1.0F);
    uint32_t expected = 0xFF8000FF;  // RRGGBBAA
    EXPECT_EQ(c.toUint32(), expected);
}

TEST(Color, FromUint32) {
    Color c = Color::fromUint32(0xFF8000FF);
    EXPECT_NEAR(c.r, 1.0F, 0.01F);
    EXPECT_NEAR(c.g, 0.5F, 0.01F);
    EXPECT_NEAR(c.b, 0.0F, 0.01F);
    EXPECT_NEAR(c.a, 1.0F, 0.01F);
}

TEST(Color, PredefinedColors) {
    EXPECT_FLOAT_EQ(Color::black().r, 0.0F);
    EXPECT_FLOAT_EQ(Color::white().r, 1.0F);
    EXPECT_FLOAT_EQ(Color::gray().r, 0.5F);
    EXPECT_FLOAT_EQ(Color::red().r, 1.0F);
    EXPECT_FLOAT_EQ(Color::green().g, 1.0F);
    EXPECT_FLOAT_EQ(Color::blue().b, 1.0F);
}

// ============================================================================
// LegendItem Tests
// ============================================================================

TEST(LegendItem, Construction) {
    LegendItem item("Test", Color::red());
    EXPECT_EQ(item.name(), "Test");
    EXPECT_FLOAT_EQ(item.color().r, 1.0F);
    EXPECT_TRUE(item.isVisible());
}

TEST(LegendItem, SetName) {
    LegendItem item("Original", Color::blue());
    item.setName("Changed");
    EXPECT_EQ(item.name(), "Changed");
}

TEST(LegendItem, SetColor) {
    LegendItem item("Test", Color::red());
    item.setColor(Color::green());
    EXPECT_FLOAT_EQ(item.color().g, 1.0F);
}

TEST(LegendItem, DefaultTextColor) {
    LegendItem item("Test", Color::red());
    // Default text color should be black
    EXPECT_FLOAT_EQ(item.textColor().r, 0.0F);
    EXPECT_FLOAT_EQ(item.textColor().g, 0.0F);
    EXPECT_FLOAT_EQ(item.textColor().b, 0.0F);
}

TEST(LegendItem, SetTextColor) {
    LegendItem item("Test", Color::red());
    item.setTextColor(Color::gray());
    EXPECT_FLOAT_EQ(item.textColor().r, 0.5F);
}

TEST(LegendItem, SetVisible) {
    LegendItem item("Test", Color::red());
    EXPECT_TRUE(item.isVisible());
    item.setVisible(false);
    EXPECT_FALSE(item.isVisible());
}

TEST(LegendItem, ClickCallback) {
    LegendItem item("Test", Color::red());
    int click_count = 0;
    item.setOnClicked([&click_count]() { click_count++; });

    EXPECT_EQ(click_count, 0);
    item.invokeClicked();
    EXPECT_EQ(click_count, 1);
    item.invokeClicked();
    EXPECT_EQ(click_count, 2);
}

TEST(LegendItem, NoCallbackNoCrash) {
    LegendItem item("Test", Color::red());
    // Should not crash when no callback is set
    EXPECT_NO_THROW(item.invokeClicked());
}

// ============================================================================
// PlotLegend Tests
// ============================================================================

TEST(PlotLegend, EmptyByDefault) {
    PlotLegend legend;
    EXPECT_EQ(legend.itemCount(), 0U);
    EXPECT_TRUE(legend.isVisible());
}

TEST(PlotLegend, AddItem) {
    PlotLegend legend;
    auto item = legend.addItem("Curve 1", Color::red());
    EXPECT_EQ(legend.itemCount(), 1U);
    EXPECT_EQ(item->name(), "Curve 1");
}

TEST(PlotLegend, AddMultipleItems) {
    PlotLegend legend;
    legend.addItem("Curve 1", Color::red());
    legend.addItem("Curve 2", Color::green());
    legend.addItem("Curve 3", Color::blue());
    EXPECT_EQ(legend.itemCount(), 3U);
}

TEST(PlotLegend, GetItemByIndex) {
    PlotLegend legend;
    legend.addItem("First", Color::red());
    legend.addItem("Second", Color::green());

    auto item0 = legend.item(0);
    auto item1 = legend.item(1);
    auto item2 = legend.item(2);  // Out of bounds

    EXPECT_NE(item0, nullptr);
    EXPECT_NE(item1, nullptr);
    EXPECT_EQ(item2, nullptr);

    EXPECT_EQ(item0->name(), "First");
    EXPECT_EQ(item1->name(), "Second");
}

TEST(PlotLegend, RemoveItem) {
    PlotLegend legend;
    auto item1 = legend.addItem("Curve 1", Color::red());
    auto item2 = legend.addItem("Curve 2", Color::green());

    EXPECT_EQ(legend.itemCount(), 2U);

    legend.removeItem(item1);
    EXPECT_EQ(legend.itemCount(), 1U);
    EXPECT_EQ(legend.item(0)->name(), "Curve 2");
}

TEST(PlotLegend, Clear) {
    PlotLegend legend;
    legend.addItem("Curve 1", Color::red());
    legend.addItem("Curve 2", Color::green());
    EXPECT_EQ(legend.itemCount(), 2U);

    legend.clear();
    EXPECT_EQ(legend.itemCount(), 0U);
}

TEST(PlotLegend, SharedOwnership) {
    std::shared_ptr<LegendItem> external_ref;
    {
        PlotLegend legend;
        external_ref = legend.addItem("Test", Color::red());
        EXPECT_EQ(external_ref->name(), "Test");
    }
    // Legend is destroyed but item still accessible via shared_ptr
    EXPECT_EQ(external_ref->name(), "Test");
}

TEST(PlotLegend, DefaultPosition) {
    PlotLegend legend;
    EXPECT_EQ(legend.position(), LegendPosition::TopRight);
}

TEST(PlotLegend, SetPosition) {
    PlotLegend legend;
    legend.setPosition(LegendPosition::BottomLeft);
    EXPECT_EQ(legend.position(), LegendPosition::BottomLeft);
}

TEST(PlotLegend, FloatingPosition) {
    PlotLegend legend;
    legend.setPosition(LegendPosition::Floating);
    legend.setFloatingPosition(150.0F, 200.0F);

    EXPECT_FLOAT_EQ(legend.floatingX(), 150.0F);
    EXPECT_FLOAT_EQ(legend.floatingY(), 200.0F);
}

TEST(PlotLegend, SetStyle) {
    PlotLegend legend;

    LegendStyle style;
    style.font_size = 18.0F;
    style.padding = 12.0F;
    legend.setStyle(style);

    EXPECT_FLOAT_EQ(legend.style().font_size, 18.0F);
    EXPECT_FLOAT_EQ(legend.style().padding, 12.0F);
}

TEST(PlotLegend, SetVisible) {
    PlotLegend legend;
    EXPECT_TRUE(legend.isVisible());

    legend.setVisible(false);
    EXPECT_FALSE(legend.isVisible());
}

TEST(PlotLegend, ItemModification) {
    PlotLegend legend;
    auto item = legend.addItem("Original", Color::red());

    // Modify through returned pointer
    item->setName("Modified");
    item->setColor(Color::blue());

    // Check through legend.item()
    EXPECT_EQ(legend.item(0)->name(), "Modified");
    EXPECT_FLOAT_EQ(legend.item(0)->color().b, 1.0F);
}

TEST(PlotLegend, ScrollWhenNotVisible) {
    PlotLegend legend;
    legend.setVisible(false);

    ScrollEvent evt{};
    evt.x = 100.0;
    evt.y = 100.0;
    evt.dy = 1.0;

    // Should return false when legend is not visible
    EXPECT_FALSE(legend.onScroll(evt));
}

TEST(PlotLegend, ScrollOutsideBounds) {
    PlotLegend legend;
    legend.addItem("Test", Color::red());

    // Legend bounds are (0,0) with 0 size until render() is called
    // Scroll at a point far from origin should not be consumed
    ScrollEvent evt{};
    evt.x = 1000.0;
    evt.y = 1000.0;
    evt.dy = 1.0;

    // Should return false when point is outside legend bounds
    EXPECT_FALSE(legend.onScroll(evt));
}
