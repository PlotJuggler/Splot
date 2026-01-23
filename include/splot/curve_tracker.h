/**
 * @file curve_tracker.h
 * @brief CurveTracker - crosshair cursor tracking with value display
 *
 * Displays a vertical line at the cursor position and shows
 * interpolated values for all visible curves.
 */

#pragma once

#include "input_handler.h"
#include "splot/color.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace splot {

// Forward declarations
class PlotArea;
class LineRenderer;
class TextRenderer;
class MarkerRenderer;

/**
 * @brief Tracker display modes
 */
enum class TrackerMode {
  LINE_ONLY,   ///< Just the vertical crosshair line
  VALUE,       ///< Line + value labels
  VALUE_NAME,  ///< Line + curve name + value labels
};

/**
 * @brief Information about a tracked curve
 */
struct TrackedCurve {
  std::string name;                                    ///< Curve name for display
  Color color = Color::red();                          ///< Curve color
  std::function<double(double)> value_at;              ///< Function to get Y value at X
  std::function<bool(double, double&)> nearest_point;  ///< Get nearest point (for markers)
};

/**
 * @brief Cursor tracking with value display
 *
 * Shows a vertical crosshair line following the cursor and displays
 * the interpolated values of all registered curves at that X position.
 *
 * Usage:
 * @code
 * PlotArea plot_area;
 * CurveTracker tracker(plot_area);
 *
 * // Register curves to track
 * tracker.addCurve({
 *   .name = "Temperature",
 *   .color = Color::red(),
 *   .value_at = [&](double x) { return data.interpolate(x); }
 * });
 *
 * // In event handler:
 * tracker.onMouseMove(move_evt);
 *
 * // In render loop:
 * tracker.render(line_renderer, text_renderer, marker_renderer, fb_w, fb_h);
 * @endcode
 */
class CurveTracker : public InputHandler {
public:
  /**
   * @brief Construct tracker for given plot area
   * @param area PlotArea to track (must outlive this object)
   */
  explicit CurveTracker(PlotArea& area);
  ~CurveTracker();

  // Non-copyable, movable
  CurveTracker(const CurveTracker&) = delete;
  CurveTracker& operator=(const CurveTracker&) = delete;
  CurveTracker(CurveTracker&&) noexcept;
  CurveTracker& operator=(CurveTracker&&) noexcept;

  /**
   * @brief Handle mouse move event (update tracker position)
   * @param event Mouse move event
   * @return true if cursor is inside plot area
   */
  bool onMouseMove(const MouseMoveEvent& event) override;

  /**
   * @brief Render the tracker (line, markers, values)
   *
   * @param line_renderer For crosshair line
   * @param text_renderer For value labels (can be nullptr if mode is LINE_ONLY)
   * @param marker_renderer For point markers (can be nullptr)
   * @param canvas_width Canvas width in pixels
   * @param canvas_height Canvas height in pixels
   */
  void render(LineRenderer& line_renderer, TextRenderer* text_renderer,
              MarkerRenderer* marker_renderer, int canvas_width, int canvas_height);

  /// Add a curve to track
  void addCurve(const TrackedCurve& curve);

  /// Remove all tracked curves
  void clearCurves();

  /// Set display mode
  void setMode(TrackerMode mode);

  /// Get current display mode
  [[nodiscard]] TrackerMode mode() const;

  /// Enable/disable the tracker
  void setEnabled(bool enabled);

  /// Check if tracker is enabled
  [[nodiscard]] bool isEnabled() const;

  /// Check if cursor is currently inside plot area
  [[nodiscard]] bool isActive() const;

  /// Get current tracker X position in data coordinates
  [[nodiscard]] double trackerX() const;

  /// Set crosshair line color
  void setLineColor(const Color& color);

  /// Set crosshair line width
  void setLineWidth(float width);

  /// Set marker size for point indicators
  void setMarkerSize(float size);

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace splot
