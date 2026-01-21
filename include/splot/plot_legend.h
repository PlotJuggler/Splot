/**
 * @file plot_legend.h
 * @brief In-canvas legend for PlotCurve identification
 *
 * PlotLegend displays a list of curve names with color swatches.
 * Supports configurable positioning and click callbacks.
 */

#ifndef SPLOT_PLOT_LEGEND_H
#define SPLOT_PLOT_LEGEND_H

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "splot/color.h"
#include "splot/input_handler.h"
#include "splot/legend_item.h"

namespace splot {

// Forward declarations
class LineRenderer;
class MarkerRenderer;
class TextRenderer;
class PlotArea;

/**
 * @brief Legend position options
 */
enum class LegendPosition {
    TopLeft,
    TopRight,      ///< Default position
    BottomLeft,
    BottomRight,
    Floating       ///< User-draggable position
};

/**
 * @brief Legend appearance configuration
 */
struct LegendStyle {
    Color background = Color::rgba(1.0F, 1.0F, 1.0F, 0.9F);  ///< Semi-transparent white
    Color border = Color::rgba(0.5F, 0.5F, 0.5F, 1.0F);      ///< Gray border
    float border_width = 1.0F;
    float font_size = 14.0F;
    float padding = 8.0F;         ///< Inner padding
    float item_spacing = 4.0F;    ///< Vertical space between items
    float swatch_size = 12.0F;    ///< Color swatch dimensions
    float swatch_spacing = 6.0F;  ///< Space between swatch and text
};

/**
 * @brief In-canvas legend displaying curve names with color swatches
 *
 * Example:
 * @code
 * PlotLegend legend;
 * auto item = legend.addItem("Sensor A", Color::rgb(0.2f, 0.6f, 1.0f));
 * item->setOnClicked([&]() {
 *     curves[0]->setVisible(!curves[0]->isVisible());
 * });
 * legend.setPosition(LegendPosition::TopRight);
 *
 * // In render loop:
 * legend.render(line_renderer, marker_renderer, text_renderer, area, w, h);
 * @endcode
 */
class PlotLegend : public InputHandler {
public:
    PlotLegend();
    ~PlotLegend() override;

    // Non-copyable, movable
    PlotLegend(const PlotLegend&) = delete;
    PlotLegend& operator=(const PlotLegend&) = delete;
    PlotLegend(PlotLegend&&) noexcept;
    PlotLegend& operator=(PlotLegend&&) noexcept;

    // -------------------------------------------------------------------------
    // Item Management
    // -------------------------------------------------------------------------

    /**
     * @brief Add an item to the legend
     * @param name Display name
     * @param color Color swatch color
     * @return Shared pointer to the item (app keeps reference for callbacks)
     */
    std::shared_ptr<LegendItem> addItem(const std::string& name, const Color& color);

    /**
     * @brief Remove an item from the legend
     */
    void removeItem(const std::shared_ptr<LegendItem>& item);

    /**
     * @brief Remove all items
     */
    void clear();

    /**
     * @brief Get number of items
     */
    size_t itemCount() const;

    /**
     * @brief Get item by index
     */
    std::shared_ptr<LegendItem> item(size_t index) const;

    // -------------------------------------------------------------------------
    // Positioning
    // -------------------------------------------------------------------------

    /**
     * @brief Set legend position
     */
    void setPosition(LegendPosition pos);

    /**
     * @brief Get legend position
     */
    LegendPosition position() const;

    /**
     * @brief Set position for Floating mode (pixel coordinates)
     */
    void setFloatingPosition(float x, float y);

    /**
     * @brief Get floating X position
     */
    float floatingX() const;

    /**
     * @brief Get floating Y position
     */
    float floatingY() const;

    // -------------------------------------------------------------------------
    // Appearance
    // -------------------------------------------------------------------------

    /**
     * @brief Set legend style
     */
    void setStyle(const LegendStyle& style);

    /**
     * @brief Get legend style
     */
    LegendStyle style() const;

    /**
     * @brief Set legend visibility
     */
    void setVisible(bool visible);

    /**
     * @brief Check if legend is visible
     */
    bool isVisible() const;

    // -------------------------------------------------------------------------
    // Rendering
    // -------------------------------------------------------------------------

    /**
     * @brief Render the legend
     *
     * Call after rendering curves, before endFrame().
     */
    void render(LineRenderer& lines,
                MarkerRenderer& markers,
                TextRenderer& text,
                const PlotArea& area,
                int canvas_width, int canvas_height);

    // -------------------------------------------------------------------------
    // Input Handling
    // -------------------------------------------------------------------------

    /**
     * @brief Handle mouse button events (click detection, drag start/end)
     */
    bool onMouseButton(const MouseButtonEvent& event) override;

    /**
     * @brief Handle mouse move events (dragging in Floating mode)
     */
    bool onMouseMove(const MouseMoveEvent& event) override;

    /**
     * @brief Handle scroll events (font size adjustment when over legend)
     */
    bool onScroll(const ScrollEvent& event) override;

    /**
     * @brief Get item at pixel coordinates
     * @return Item under point, or nullptr if none
     */
    std::shared_ptr<LegendItem> itemAt(float x, float y) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace splot

#endif  // SPLOT_PLOT_LEGEND_H
