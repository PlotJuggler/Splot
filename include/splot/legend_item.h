/**
 * @file legend_item.h
 * @brief Individual legend entry
 *
 * LegendItem represents a single entry in a PlotLegend, with its own
 * color swatch, name, text styling, and click callback.
 */

#ifndef SPLOT_LEGEND_ITEM_H
#define SPLOT_LEGEND_ITEM_H

#include <functional>
#include <memory>
#include <string>

#include "splot/color.h"

namespace splot {

/**
 * @brief Individual legend entry with color swatch and name
 *
 * Each item has its own properties and click callback. Ownership is
 * shared between PlotLegend and the application via shared_ptr.
 *
 * Example:
 * @code
 * auto item = legend.addItem("Sensor A", Color::rgb(0.2f, 0.6f, 1.0f));
 * item->setOnClicked([&]() {
 *     curve->setVisible(!curve->isVisible());
 *     item->setTextColor(curve->isVisible() ? Color::black() : Color::gray());
 * });
 * @endcode
 */
class LegendItem {
public:
    LegendItem(const std::string& name, const Color& color);
    ~LegendItem();

    // Non-copyable, movable
    LegendItem(const LegendItem&) = delete;
    LegendItem& operator=(const LegendItem&) = delete;
    LegendItem(LegendItem&&) noexcept;
    LegendItem& operator=(LegendItem&&) noexcept;

    /**
     * @brief Set the item name displayed in legend
     */
    void setName(const std::string& name);

    /**
     * @brief Get the item name
     */
    std::string name() const;

    /**
     * @brief Set the color swatch color
     */
    void setColor(const Color& color);

    /**
     * @brief Get the color swatch color
     */
    Color color() const;

    /**
     * @brief Set the text color (default: black)
     */
    void setTextColor(const Color& color);

    /**
     * @brief Get the text color
     */
    Color textColor() const;

    /**
     * @brief Set visibility (for future use)
     */
    void setVisible(bool visible);

    /**
     * @brief Check if item is visible
     */
    bool isVisible() const;

    /**
     * @brief Set callback invoked when item is clicked
     */
    void setOnClicked(std::function<void()> callback);

    /**
     * @brief Invoke the click callback (called by PlotLegend)
     */
    void invokeClicked();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace splot

#endif  // SPLOT_LEGEND_ITEM_H
