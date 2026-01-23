/**
 * @file plot_grid.h
 * @brief Grid lines for plot background
 *
 * Renders major and minor grid lines aligned with axis ticks.
 */

#pragma once

#include "splot/color.h"

#include <memory>

namespace splot {

// Forward declarations
class LineRenderer;
class PlotArea;
class ScaleMap;

/**
 * @brief Grid line style
 */
enum class GridLineStyle {
  SOLID,   ///< Continuous line
  DASHED,  ///< Dashed line (- - - -)
  DOTTED   ///< Dotted line (. . . .)
};

/**
 * @brief Grid configuration for a single axis direction
 */
struct GridConfig {
  bool enabled = true;                          ///< Whether to draw grid lines
  GridLineStyle style = GridLineStyle::SOLID;   ///< Line style
  float line_width = 1.0F;                      ///< Line width in pixels
  Color color = Color::fromUint32(0xCCCCCCFF);  ///< Color (default: light gray)
  float alpha = 0.5F;                           ///< Additional alpha multiplier
};

/**
 * @brief Renders grid lines aligned with axis ticks
 *
 * The grid uses ScaleEngine to calculate tick positions that match
 * the axis ticks, ensuring perfect alignment. Grid is rendered
 * behind curves via draw order (call before curve rendering).
 *
 * Example usage:
 * @code
 *   PlotGrid grid(&plot_area.xScaleMap(), &plot_area.yScaleMap());
 *   grid.setMajorGridConfig({.enabled = true, .color = Color::fromUint32(0xCCCCCCFF)});
 *   grid.setMinorGridConfig({.enabled = false});
 *
 *   // In render loop (before curves):
 *   grid.render(line_renderer, plot_area, fb_width, fb_height);
 * @endcode
 */
class PlotGrid {
public:
  /**
   * @brief Construct grid for given scale maps
   *
   * @param x_scale_map X axis scale map (not owned, must outlive PlotGrid)
   * @param y_scale_map Y axis scale map (not owned, must outlive PlotGrid)
   */
  PlotGrid(ScaleMap* x_scale_map, ScaleMap* y_scale_map);
  ~PlotGrid();

  // Non-copyable, movable
  PlotGrid(const PlotGrid&) = delete;
  PlotGrid& operator=(const PlotGrid&) = delete;
  PlotGrid(PlotGrid&&) noexcept;
  PlotGrid& operator=(PlotGrid&&) noexcept;

  /**
   * @brief Render the grid
   *
   * Should be called before curve rendering so grid appears behind.
   *
   * @param line_renderer Line renderer for drawing
   * @param area Plot area for positioning
   * @param canvas_width Total canvas width in pixels
   * @param canvas_height Total canvas height in pixels
   */
  void render(LineRenderer& line_renderer, const PlotArea& area, int canvas_width,
              int canvas_height);

  /// Enable/disable entire grid
  void setEnabled(bool enabled);
  [[nodiscard]] bool isEnabled() const;

  /// Configure major grid lines (thicker, aligned with major ticks)
  void setMajorGridConfig(const GridConfig& config);
  [[nodiscard]] const GridConfig& majorGridConfig() const;

  /// Configure minor grid lines (lighter, aligned with minor ticks)
  void setMinorGridConfig(const GridConfig& config);
  [[nodiscard]] const GridConfig& minorGridConfig() const;

  /// Configure X (vertical) grid lines only
  void setXGridEnabled(bool enabled);
  [[nodiscard]] bool isXGridEnabled() const;

  /// Configure Y (horizontal) grid lines only
  void setYGridEnabled(bool enabled);
  [[nodiscard]] bool isYGridEnabled() const;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace splot
