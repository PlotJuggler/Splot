/**
 * @file plot_zoomer.h
 * @brief PlotZoomer - interactive rectangle zoom selection
 *
 * Handles rubber band rectangle selection for zooming to a specific region.
 */

#pragma once

#include "input_handler.h"
#include "splot/color.h"

#include <memory>

namespace splot {

// Forward declarations
class PlotArea;
class LineRenderer;

/**
 * @brief Mouse button for zoom selection
 *
 * Values match MouseButtonEvent::button (0=left, 1=right, 2=middle).
 */
enum class ZoomButton {
  LEFT = 0,    ///< Left mouse button (default)
  RIGHT = 1,   ///< Right mouse button
  MIDDLE = 2,  ///< Middle mouse button
};

/**
 * @brief Interactive rectangle zoom selection
 *
 * Draw a rubber band rectangle to zoom into a specific region.
 * Right-click (or configured button) to reset to previous zoom level.
 *
 * Usage:
 * @code
 * PlotArea plot_area;
 * PlotZoomer zoomer(plot_area);
 *
 * // In event handler:
 * zoomer.onMouseButton(btn_evt);
 * zoomer.onMouseMove(move_evt);
 *
 * // In render loop:
 * zoomer.render(line_renderer, fb_width, fb_height);
 * @endcode
 */
class PlotZoomer : public InputHandler {
public:
  /**
   * @brief Construct zoomer for given plot area
   * @param area PlotArea to control (must outlive this object)
   */
  explicit PlotZoomer(PlotArea& area);
  ~PlotZoomer();

  // Non-copyable, movable
  PlotZoomer(const PlotZoomer&) = delete;
  PlotZoomer& operator=(const PlotZoomer&) = delete;
  PlotZoomer(PlotZoomer&&) noexcept;
  PlotZoomer& operator=(PlotZoomer&&) noexcept;

  /**
   * @brief Handle mouse button event (start/end selection)
   * @param event Mouse button event
   * @return true if event was consumed
   */
  bool onMouseButton(const MouseButtonEvent& event) override;

  /**
   * @brief Handle mouse move event (update selection rectangle)
   * @param event Mouse move event
   * @return true if currently selecting
   */
  bool onMouseMove(const MouseMoveEvent& event) override;

  /**
   * @brief Render the rubber band rectangle
   *
   * Call this during the render loop if isSelecting() is true.
   *
   * @param line_renderer Line renderer for drawing
   * @param canvas_width Canvas width in pixels
   * @param canvas_height Canvas height in pixels
   */
  void render(LineRenderer& line_renderer, int canvas_width, int canvas_height);

  /// Check if currently making a selection
  [[nodiscard]] bool isSelecting() const;

  /// Set the mouse button used for selection
  void setZoomButton(ZoomButton button);

  /// Set minimum selection size in pixels (default: 10)
  void setMinSelectionSize(int size);

  /// Set rubber band color
  void setRubberBandColor(const Color& color);

  /// Set rubber band line width
  void setRubberBandWidth(float width);

  /// Push current zoom level to history stack
  void pushZoomStack();

  /// Pop and restore previous zoom level from history stack
  /// @return true if zoom was restored, false if stack was empty
  bool popZoomStack();

  /// Clear zoom history stack
  void clearZoomStack();

  /// Check if zoom stack has entries
  [[nodiscard]] bool canUnzoom() const;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace splot
