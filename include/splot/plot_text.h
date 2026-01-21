/**
 * @file plot_text.h
 * @brief Text annotations at data positions
 *
 * PlotText renders text labels anchored to data coordinates.
 * Supports configurable alignment and optional background box.
 */

#ifndef SPLOT_PLOT_TEXT_H
#define SPLOT_PLOT_TEXT_H

#include "splot/color.h"
#include "splot/text_renderer.h"

#include <memory>
#include <string>

namespace splot {

// Forward declarations
class LineRenderer;
class PlotArea;

/**
 * @brief Text annotation at data position
 *
 * PlotText renders text labels that are anchored to data coordinates,
 * meaning they move with pan/zoom operations.
 *
 * Example usage:
 * @code
 * // Simple text label
 * PlotText label(3.14, 1.0, "Pi");
 * label.setColor(Color::black());
 *
 * // Text with background for readability
 * PlotText annotation(5.0, 2.5, "Sensor Fault");
 * annotation.setBackgroundEnabled(true);
 * annotation.setBackgroundColor(Color::rgba(1.0f, 1.0f, 0.8f, 0.9f));
 * annotation.setAlign(TextAlign::CENTER);
 * annotation.setBaseline(TextBaseline::BOTTOM);
 *
 * // In render loop:
 * text_annotation.render(lines, text_renderer, area, canvas_width, canvas_height);
 * @endcode
 */
class PlotText {
public:
    /**
     * @brief Construct a text annotation
     * @param x X data coordinate (anchor position)
     * @param y Y data coordinate (anchor position)
     * @param text Text content to display
     */
    PlotText(double x, double y, const std::string& text);
    ~PlotText();

    // Non-copyable, movable
    PlotText(const PlotText&) = delete;
    PlotText& operator=(const PlotText&) = delete;
    PlotText(PlotText&&) noexcept;
    PlotText& operator=(PlotText&&) noexcept;

    // -------------------------------------------------------------------------
    // Position
    // -------------------------------------------------------------------------

    /**
     * @brief Set data position
     */
    void setPosition(double x, double y);

    /**
     * @brief Get X data coordinate
     */
    [[nodiscard]] double x() const;

    /**
     * @brief Get Y data coordinate
     */
    [[nodiscard]] double y() const;

    // -------------------------------------------------------------------------
    // Text content
    // -------------------------------------------------------------------------

    /**
     * @brief Set text content
     */
    void setText(const std::string& text);

    /**
     * @brief Get text content
     */
    [[nodiscard]] const std::string& text() const;

    // -------------------------------------------------------------------------
    // Text appearance
    // -------------------------------------------------------------------------

    /**
     * @brief Set text color
     */
    void setColor(const Color& color);

    /**
     * @brief Get text color
     */
    [[nodiscard]] Color color() const;

    /**
     * @brief Set font size in pixels
     */
    void setFontSize(float size);

    /**
     * @brief Get font size
     */
    [[nodiscard]] float fontSize() const;

    /**
     * @brief Set horizontal alignment relative to anchor
     */
    void setAlign(TextAlign align);

    /**
     * @brief Get horizontal alignment
     */
    [[nodiscard]] TextAlign align() const;

    /**
     * @brief Set vertical baseline relative to anchor
     */
    void setBaseline(TextBaseline baseline);

    /**
     * @brief Get vertical baseline
     */
    [[nodiscard]] TextBaseline baseline() const;

    // -------------------------------------------------------------------------
    // Background box
    // -------------------------------------------------------------------------

    /**
     * @brief Enable/disable background box
     */
    void setBackgroundEnabled(bool enabled);

    /**
     * @brief Check if background is enabled
     */
    [[nodiscard]] bool isBackgroundEnabled() const;

    /**
     * @brief Set background color
     */
    void setBackgroundColor(const Color& color);

    /**
     * @brief Get background color
     */
    [[nodiscard]] Color backgroundColor() const;

    /**
     * @brief Set padding around text (for background box)
     */
    void setPadding(float padding);

    /**
     * @brief Get padding
     */
    [[nodiscard]] float padding() const;

    // -------------------------------------------------------------------------
    // Visibility
    // -------------------------------------------------------------------------

    /**
     * @brief Set visibility
     */
    void setVisible(bool visible);

    /**
     * @brief Check visibility
     */
    [[nodiscard]] bool isVisible() const;

    // -------------------------------------------------------------------------
    // Rendering
    // -------------------------------------------------------------------------

    /**
     * @brief Render the text annotation
     *
     * @param lines Line renderer for background box
     * @param text Text renderer for the label
     * @param area Plot area for coordinate transformation
     * @param canvas_width Canvas width in pixels
     * @param canvas_height Canvas height in pixels
     */
    void render(LineRenderer& lines,
                TextRenderer& text,
                const PlotArea& area,
                int canvas_width, int canvas_height) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace splot

#endif  // SPLOT_PLOT_TEXT_H
