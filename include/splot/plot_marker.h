/**
 * @file plot_marker.h
 * @brief Annotation markers at data positions
 *
 * PlotMarker provides three types of markers:
 * - Point: A symbol (circle, square, etc.) at a specific (X, Y) data position
 * - HLine: A horizontal line spanning the full plot width at a Y value
 * - VLine: A vertical line spanning the full plot height at an X value
 *
 * All markers use data coordinates and move with pan/zoom.
 */

#ifndef SPLOT_PLOT_MARKER_H
#define SPLOT_PLOT_MARKER_H

#include "splot/color.h"
#include "splot/curve_attributes.h"

#include <memory>
#include <string>

namespace splot {

// Forward declarations
class LineRenderer;
class MarkerRenderer;
class PlotArea;

/**
 * @brief Marker type enumeration
 */
enum class MarkerType {
    POINT,  ///< Symbol at (X, Y) data position
    HLINE,  ///< Horizontal line at Y value (spans full width)
    VLINE   ///< Vertical line at X value (spans full height)
};

/**
 * @brief Line style for reference lines
 */
enum class LineStyle {
    SOLID,   ///< Continuous line
    DASHED,  ///< Dashed line (- - - -)
    DOTTED   ///< Dotted line (. . . .)
};

/**
 * @brief Annotation marker at data positions
 *
 * PlotMarker renders markers that are anchored to data coordinates,
 * meaning they move with pan/zoom operations.
 *
 * Example usage:
 * @code
 * // Point marker at data position
 * PlotMarker anomaly(MarkerType::POINT, 5.0, 3.2);
 * anomaly.setShape(MarkerShape::Diamond);
 * anomaly.setColor(Color::red());
 * anomaly.setSize(12.0f);
 *
 * // Horizontal threshold line
 * PlotMarker threshold(MarkerType::HLINE, 0.0, 100.0);  // X ignored for HLINE
 * threshold.setLineStyle(LineStyle::DASHED);
 * threshold.setColor(Color::rgba(1.0f, 0.0f, 0.0f, 0.5f));
 *
 * // Vertical event marker
 * PlotMarker event(MarkerType::VLINE, 2.5, 0.0);  // Y ignored for VLINE
 * event.setLineStyle(LineStyle::DOTTED);
 *
 * // In render loop:
 * marker.render(lines, markers, area, canvas_width, canvas_height);
 * @endcode
 */
class PlotMarker {
public:
    /**
     * @brief Construct a marker
     * @param type Marker type (Point, HLine, VLine)
     * @param x X data coordinate (used for Point and VLine)
     * @param y Y data coordinate (used for Point and HLine)
     */
    PlotMarker(MarkerType type, double x, double y);
    ~PlotMarker();

    // Non-copyable, movable
    PlotMarker(const PlotMarker&) = delete;
    PlotMarker& operator=(const PlotMarker&) = delete;
    PlotMarker(PlotMarker&&) noexcept;
    PlotMarker& operator=(PlotMarker&&) noexcept;

    // -------------------------------------------------------------------------
    // Position
    // -------------------------------------------------------------------------

    /**
     * @brief Get marker type
     */
    [[nodiscard]] MarkerType type() const;

    /**
     * @brief Set data position
     * @param x X coordinate (used for Point and VLine)
     * @param y Y coordinate (used for Point and HLine)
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
    // Point marker properties (only used when type == Point)
    // -------------------------------------------------------------------------

    /**
     * @brief Set marker shape (for Point type)
     */
    void setShape(MarkerShape shape);

    /**
     * @brief Get marker shape
     */
    [[nodiscard]] MarkerShape shape() const;

    /**
     * @brief Set marker size in pixels (for Point type)
     */
    void setSize(float size);

    /**
     * @brief Get marker size
     */
    [[nodiscard]] float size() const;

    // -------------------------------------------------------------------------
    // Line properties (only used when type == HLine or VLine)
    // -------------------------------------------------------------------------

    /**
     * @brief Set line style (for HLine/VLine types)
     */
    void setLineStyle(LineStyle style);

    /**
     * @brief Get line style
     */
    [[nodiscard]] LineStyle lineStyle() const;

    /**
     * @brief Set line width in pixels (for HLine/VLine types)
     */
    void setLineWidth(float width);

    /**
     * @brief Get line width
     */
    [[nodiscard]] float lineWidth() const;

    // -------------------------------------------------------------------------
    // Common properties
    // -------------------------------------------------------------------------

    /**
     * @brief Set marker color
     */
    void setColor(const Color& color);

    /**
     * @brief Get marker color
     */
    [[nodiscard]] Color color() const;

    /**
     * @brief Set visibility
     */
    void setVisible(bool visible);

    /**
     * @brief Check visibility
     */
    [[nodiscard]] bool isVisible() const;

    /**
     * @brief Set optional label (for identification, not rendered)
     */
    void setLabel(const std::string& label);

    /**
     * @brief Get label
     */
    [[nodiscard]] const std::string& label() const;

    // -------------------------------------------------------------------------
    // Rendering
    // -------------------------------------------------------------------------

    /**
     * @brief Render the marker
     *
     * @param lines Line renderer for HLine/VLine
     * @param markers Marker renderer for Point
     * @param area Plot area for coordinate transformation
     * @param canvas_width Canvas width in pixels
     * @param canvas_height Canvas height in pixels
     */
    void render(LineRenderer& lines,
                MarkerRenderer& markers,
                const PlotArea& area,
                int canvas_width, int canvas_height) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace splot

#endif  // SPLOT_PLOT_MARKER_H
