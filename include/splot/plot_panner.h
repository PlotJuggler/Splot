/**
 * @file plot_panner.h
 * @brief PlotPanner - interactive pan handler
 *
 * Handles pan operations via mouse drag.
 */

#pragma once

#include "input_handler.h"

namespace splot {

// Forward declaration
class PlotArea;

/**
 * @brief Mouse button configuration for panning
 */
enum class PanButton {
  MIDDLE,     ///< Middle mouse button (default)
  LEFT,       ///< Left mouse button
  RIGHT,      ///< Right mouse button
  CTRL_LEFT,  ///< Ctrl + Left mouse button
  SHIFT_LEFT  ///< Shift + Left mouse button
};

/**
 * @brief Pan axis mode
 */
enum class PanMode {
  BOTH_AXES,  ///< Pan both X and Y axes (default)
  X_AXIS,     ///< Pan only X axis
  Y_AXIS      ///< Pan only Y axis
};

/**
 * @brief Interactive pan handler
 *
 * Provides mouse drag panning for plot navigation.
 *
 * Usage:
 * @code
 * PlotArea plot_area;
 * PlotPanner panner(plot_area);
 *
 * // In event handler:
 * MouseButtonEvent btn_evt{...};
 * if (panner.onMouseButton(btn_evt)) { ... }
 *
 * MouseMoveEvent move_evt{...};
 * if (panner.onMouseMove(move_evt)) { ... }
 * @endcode
 */
class PlotPanner : public InputHandler {
public:
  /**
   * @brief Construct panner for given plot area
   * @param area PlotArea to control (must outlive this object)
   */
  explicit PlotPanner(PlotArea& area);

  /**
   * @brief Handle mouse button event (start/end pan)
   * @param event Mouse button event
   * @return true if pan started/ended, false if not the configured button
   */
  bool onMouseButton(const MouseButtonEvent& event) override;

  /**
   * @brief Handle mouse move event (during pan)
   * @param event Mouse move event
   * @return true if panning (event consumed), false otherwise
   */
  bool onMouseMove(const MouseMoveEvent& event) override;

  /**
   * @brief Check if currently panning
   * @return true if a pan operation is in progress
   */
  [[nodiscard]] bool isPanning() const {
    return is_panning_;
  }

  /**
   * @brief Set which mouse button triggers panning
   * @param button PanButton configuration (default: MIDDLE)
   */
  void setPanButton(PanButton button);

  /**
   * @brief Set which axes to pan
   * @param mode PanMode (BOTH_AXES, X_AXIS, Y_AXIS)
   */
  void setPanMode(PanMode mode);

  /**
   * @brief Set pan limits (optional bounds)
   *
   * When enabled, panning cannot move the view beyond these data bounds.
   *
   * @param x_min Minimum X data value
   * @param x_max Maximum X data value
   * @param y_min Minimum Y data value
   * @param y_max Maximum Y data value
   */
  void setLimits(double x_min, double x_max, double y_min, double y_max);

  /**
   * @brief Enable or disable pan limits
   * @param enabled true to enforce limits, false to allow unlimited panning
   */
  void setLimitsEnabled(bool enabled);

  /**
   * @brief Check if pan limits are enabled
   * @return true if limits are enforced
   */
  [[nodiscard]] bool areLimitsEnabled() const {
    return limits_enabled_;
  }

private:
  /**
   * @brief Check if the button event matches the configured pan button
   */
  [[nodiscard]] bool matchesButton(const MouseButtonEvent& event, bool pressed) const;

  /**
   * @brief Apply pan limits to keep the view within bounds
   */
  void applyLimits();

  PlotArea& area_;
  PanButton pan_button_ = PanButton::MIDDLE;
  PanMode pan_mode_ = PanMode::BOTH_AXES;

  // Pan state
  bool is_panning_ = false;
  double pan_start_x_ = 0.0;  ///< Mouse X position when pan started (pixels)
  double pan_start_y_ = 0.0;  ///< Mouse Y position when pan started (pixels)

  // Limits
  bool limits_enabled_ = false;
  double limit_x_min_ = 0.0;
  double limit_x_max_ = 1.0;
  double limit_y_min_ = 0.0;
  double limit_y_max_ = 1.0;

  // Track modifiers when pan started (for CTRL_LEFT, SHIFT_LEFT modes)
  bool start_ctrl_ = false;
  bool start_shift_ = false;
};

}  // namespace splot
