/**
 * @file plot_area.h
 * @brief PlotArea class managing canvas, margins, and coordinate transformation
 *
 * PlotArea manages the relationship between canvas size, margins, and the
 * actual plotting region. It owns the X and Y ScaleMaps for coordinate
 * transformation.
 */

#pragma once

#include <splot/margins.h>
#include <splot/range.h>
#include <splot/rect.h>
#include <splot/scale_map.h>

namespace splot {

/**
 * @brief Manages canvas layout and coordinate transformation
 *
 * PlotArea handles:
 * - Canvas size and margins
 * - X and Y ScaleMaps for coordinate transformation
 * - Auto-scaling from data bounds
 * - Pixel coordinate queries
 */
class PlotArea {
public:
  PlotArea();

  /// Set the total canvas size in pixels
  void setCanvasSize(int width, int height);

  /// Set margins around the plot area
  void setMargins(const Margins& margins);

  /// Get canvas dimensions
  [[nodiscard]] int canvasWidth() const {
    return canvas_width_;
  }
  [[nodiscard]] int canvasHeight() const {
    return canvas_height_;
  }

  /// Get margins
  [[nodiscard]] const Margins& margins() const {
    return margins_;
  }

  /// Get plot area dimensions (canvas minus margins)
  [[nodiscard]] int width() const;
  [[nodiscard]] int height() const;

  /// Get plot area bounds
  [[nodiscard]] int left() const {
    return margins_.left;
  }
  [[nodiscard]] int right() const {
    return canvas_width_ - margins_.right;
  }
  [[nodiscard]] int top() const {
    return margins_.top;
  }
  [[nodiscard]] int bottom() const {
    return canvas_height_ - margins_.bottom;
  }

  /// Access scale maps (mutable for direct manipulation)
  [[nodiscard]] ScaleMap& xScaleMap() {
    return x_scale_;
  }
  [[nodiscard]] ScaleMap& yScaleMap() {
    return y_scale_;
  }
  [[nodiscard]] const ScaleMap& xScaleMap() const {
    return x_scale_;
  }
  [[nodiscard]] const ScaleMap& yScaleMap() const {
    return y_scale_;
  }

  /// Set data ranges
  void setXRange(RangeD x_range);
  void setYRange(RangeD y_range);

  /// Auto-scale from data bounds with optional padding (0.0 = no padding, 0.1 = 10% each side)
  void autoScale(const RectF& data_bounds, double padding = 0.0);

  /// Set Y-axis inversion (default: true, 0 at bottom)
  void setYAxisInverted(bool inverted);

  /// Coordinate transformation helpers
  [[nodiscard]] double dataToPixelX(double data) const;
  [[nodiscard]] double dataToPixelY(double data) const;
  [[nodiscard]] double pixelToDataX(double pixel) const;
  [[nodiscard]] double pixelToDataY(double pixel) const;

  /// Check if pixel coordinate is inside the plot area
  [[nodiscard]] bool contains(int x, int y) const;

  // =========================================================================
  // Zoom Base - Maximum visible bounds (prevents over-zooming)
  // =========================================================================

  /**
   * @brief Set the zoom base (maximum visible bounds)
   *
   * When set, zoom and pan operations cannot exceed these bounds.
   * This is the Qwt "zoom base" concept - the rectangle you cannot zoom beyond.
   *
   * @param bounds Rectangle defining the maximum visible area
   */
  void setZoomBase(const RectF& bounds);

  /// Clear zoom base (allow unlimited zoom/pan)
  void clearZoomBase();

  /// Check if zoom base is set
  [[nodiscard]] bool hasZoomBase() const;

  /// Get zoom base bounds (returns invalid RectF if not set)
  [[nodiscard]] const RectF& zoomBase() const;

  /**
   * @brief Constrain proposed range to zoom base
   *
   * Modifies the input range to fit within the zoom base.
   * If zoom base is not set, range is unchanged.
   *
   * @param rect Proposed visible range (modified in place)
   */
  void constrainToZoomBase(RectF& rect) const;

private:
  /// Update scale map pixel ranges when canvas/margins change
  void updateScaleMapRanges();

  int canvas_width_ = 800;
  int canvas_height_ = 600;
  Margins margins_;

  ScaleMap x_scale_;
  ScaleMap y_scale_;

  RectF zoom_base_;  ///< Maximum visible bounds (invalid = no limit)
  bool has_zoom_base_ = false;
};

}  // namespace splot
