/**
 * @file plot_magnifier.h
 * @brief PlotMagnifier - interactive zoom handler
 *
 * Handles zoom operations via mouse wheel and keyboard shortcuts.
 * Zoom is centered on the mouse cursor position.
 */

#pragma once

#include "input_handler.h"

namespace splot {

// Forward declaration
class PlotArea;

/**
 * @brief Zoom modes for PlotMagnifier
 */
enum class ZoomMode {
  BOTH_AXES,  ///< Zoom both X and Y axes (default)
  X_AXIS,     ///< Zoom only X axis
  Y_AXIS      ///< Zoom only Y axis
};

/**
 * @brief Interactive zoom handler
 *
 * Provides mouse wheel zoom centered on cursor position.
 * Extracted from example 05_coordinates.cpp for reusability.
 *
 * Usage:
 * @code
 * PlotArea plot_area;
 * PlotMagnifier magnifier(plot_area);
 *
 * // In event handler:
 * ScrollEvent evt{mouse_x, mouse_y, 0, scroll_delta};
 * magnifier.onScroll(evt);
 * @endcode
 */
class PlotMagnifier : public InputHandler {
public:
  /**
   * @brief Construct magnifier for given plot area
   * @param area PlotArea to control (must outlive this object)
   */
  explicit PlotMagnifier(PlotArea& area);

  /**
   * @brief Handle scroll event (zoom)
   * @param event Scroll event with mouse position and delta
   * @return true (event consumed)
   */
  bool onScroll(const ScrollEvent& event) override;

  /**
   * @brief Handle keyboard event (Ctrl+Plus/Minus)
   * @param event Keyboard event
   * @return true if consumed, false otherwise
   */
  bool onKey(const KeyEvent& event) override;

  /**
   * @brief Set zoom factor per wheel tick
   * @param factor Zoom factor (default: 0.1 = 10% per tick)
   *
   * The actual zoom multiplier is calculated as:
   * - Zoom in (scroll up):   1.0 - factor = 0.9 (shrink range by 10%)
   * - Zoom out (scroll down): 1.0 + factor = 1.1 (grow range by 10%)
   */
  void setZoomFactor(double factor);

  /**
   * @brief Set which axes to zoom
   * @param mode ZoomMode (BOTH_AXES, X_AXIS, Y_AXIS)
   */
  void setZoomMode(ZoomMode mode);

  /**
   * @brief Set minimum allowed range (prevents infinite zoom in)
   * @param min_range Minimum range in data units (default: 0.001)
   */
  void setMinRange(double min_range);

  /**
   * @brief Set maximum allowed range (prevents infinite zoom out)
   * @param max_range Maximum range in data units (default: 1e9)
   */
  void setMaxRange(double max_range);

private:
  PlotArea& area_;
  double zoom_factor_ = 0.1;  ///< Zoom factor per tick (10% default)
  ZoomMode zoom_mode_ = ZoomMode::BOTH_AXES;
  double min_range_ = 0.001;  ///< Minimum range (prevent infinite zoom in)
  double max_range_ = 1e9;    ///< Maximum range (prevent infinite zoom out)
};

}  // namespace splot
