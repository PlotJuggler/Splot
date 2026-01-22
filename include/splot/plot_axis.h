/**
 * @file plot_axis.h
 * @brief Axis rendering for plots
 */

#pragma once

#include "splot/scale_engine.h"
#include "splot/scale_map.h"
#include "splot/tick_label_formatter.h"

#include <cstdint>
#include <memory>

namespace splot {

// Forward declarations
class LineRenderer;
class PlotArea;
class TextRenderer;

/**
 * @brief Axis position relative to plot area
 */
enum class AxisPosition { LEFT, RIGHT, TOP, BOTTOM };

/**
 * @brief Renders an axis with tick marks and labels
 *
 * Uses ScaleEngine for tick calculation, TickLabelFormatter for labels,
 * LineRenderer for axis line and ticks, TextRenderer for labels.
 */
class PlotAxis {
public:
  /**
   * @brief Construct axis at given position
   *
   * @param position Where to draw the axis
   * @param scale_map Pointer to ScaleMap (not owned, must outlive PlotAxis)
   */
  PlotAxis(AxisPosition position, ScaleMap* scale_map);
  ~PlotAxis();

  // Non-copyable, movable
  PlotAxis(const PlotAxis&) = delete;
  PlotAxis& operator=(const PlotAxis&) = delete;
  PlotAxis(PlotAxis&&) noexcept;
  PlotAxis& operator=(PlotAxis&&) noexcept;

  /**
   * @brief Render the axis
   *
   * @param line_renderer For axis line and tick marks
   * @param text_renderer For tick labels
   * @param area Plot area for positioning
   * @param canvas_width Total canvas width in pixels
   * @param canvas_height Total canvas height in pixels
   */
  void render(LineRenderer& line_renderer, TextRenderer& text_renderer, const PlotArea& area,
              int canvas_width, int canvas_height);

  /// Show/hide the axis
  void setVisible(bool visible);
  [[nodiscard]] bool isVisible() const;

  /// Set custom tick label formatter
  void setFormatter(std::unique_ptr<TickLabelFormatter> formatter);

  /// Set target number of major ticks
  void setMajorTickCount(int count);

  /// Set axis line and tick color (RGBA, 0xRRGGBBAA)
  void setAxisColor(uint32_t color);
  [[nodiscard]] uint32_t axisColor() const;

  /// Set label text color (RGBA, 0xRRGGBBAA)
  void setLabelColor(uint32_t color);
  [[nodiscard]] uint32_t labelColor() const;

  /// Get axis position
  [[nodiscard]] AxisPosition position() const;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace splot
