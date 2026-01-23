/**
 * @file plot_panner.cpp
 * @brief PlotPanner implementation - pan via mouse drag
 */

#include "splot/plot_panner.h"
#include "splot/plot_area.h"
#include "splot/rect.h"
#include "splot/scale_map.h"

#include <algorithm>

namespace splot {

PlotPanner::PlotPanner(PlotArea& area) : area_(area) {
}

bool PlotPanner::matchesButton(const MouseButtonEvent& event, bool pressed) const {
  // Check if the event matches the configured pan button
  // Button indices: 0=left, 1=right, 2=middle

  switch (pan_button_) {
    case PanButton::MIDDLE:
      return event.button == 2;

    case PanButton::LEFT:
      return event.button == 0;

    case PanButton::RIGHT:
      return event.button == 1;

    case PanButton::CTRL_LEFT:
      // For press: check ctrl is held. For release: check we started with ctrl
      if (pressed) {
        // Note: MouseButtonEvent doesn't have modifiers, so we need to track them
        // from the KeyEvent. For now, we rely on the adapter providing accurate
        // button info. In practice, CTRL_LEFT is checked via the start_ctrl_ flag.
        return event.button == 0;
      }
      return event.button == 0 && start_ctrl_;

    case PanButton::SHIFT_LEFT:
      if (pressed) {
        return event.button == 0;
      }
      return event.button == 0 && start_shift_;
  }

  return false;
}

bool PlotPanner::onMouseButton(const MouseButtonEvent& event) {
  if (event.pressed) {
    // Start pan
    if (!is_panning_ && matchesButton(event, true)) {
      // Check if mouse is inside the plot area
      if (!area_.contains(static_cast<int>(event.x), static_cast<int>(event.y))) {
        return false;
      }

      is_panning_ = true;
      pan_start_x_ = event.x;
      pan_start_y_ = event.y;

      // For modifier-based buttons, we'd need to track modifiers
      // This is a limitation of the current event structure
      // In a real implementation, the adapter would provide modifier state
      start_ctrl_ = false;   // Would come from event if available
      start_shift_ = false;  // Would come from event if available

      return true;
    }
  } else {
    // End pan
    if (is_panning_ && matchesButton(event, false)) {
      is_panning_ = false;
      return true;
    }
  }

  return false;
}

bool PlotPanner::onMouseMove(const MouseMoveEvent& event) {
  if (!is_panning_) {
    return false;
  }

  // Calculate delta in pixels
  double dx_px = event.x - pan_start_x_;
  double dy_px = event.y - pan_start_y_;

  // Update start position for next move
  pan_start_x_ = event.x;
  pan_start_y_ = event.y;

  // Convert pixel delta to data delta
  // Note: We need to compute how many data units correspond to the pixel movement
  // Using invTransform to get the data delta

  ScaleMap& x_map = area_.xScaleMap();
  ScaleMap& y_map = area_.yScaleMap();

  double new_x_min = x_map.dataRange().min;
  double new_x_max = x_map.dataRange().max;
  double new_y_min = y_map.dataRange().min;
  double new_y_max = y_map.dataRange().max;

  // Pan X axis if enabled
  if (pan_mode_ == PanMode::BOTH_AXES || pan_mode_ == PanMode::X_AXIS) {
    // Convert pixel delta to data delta
    // Moving mouse right (dx > 0) should move the view left (data decreases)
    double data_per_pixel_x = x_map.dataRange().span() / x_map.pixelRange().span();
    double dx_data = -dx_px * data_per_pixel_x;  // Negative: drag right = view moves left

    new_x_min = x_map.dataRange().min + dx_data;
    new_x_max = x_map.dataRange().max + dx_data;
  }

  // Pan Y axis if enabled
  if (pan_mode_ == PanMode::BOTH_AXES || pan_mode_ == PanMode::Y_AXIS) {
    // Convert pixel delta to data delta
    // Y axis is typically inverted (pixel 0 at top, data 0 at bottom)
    // The sign of data_per_pixel_y handles the inversion automatically:
    // - Inverted Y: pixelMax < pixelMin, so data_per_pixel_y is negative
    // - Not negating dy_px gives correct "grab and drag" behavior
    double data_per_pixel_y = y_map.dataRange().span() / y_map.pixelRange().span();
    double dy_data = dy_px * data_per_pixel_y;

    new_y_min = y_map.dataRange().min + dy_data;
    new_y_max = y_map.dataRange().max + dy_data;
  }

  // Constrain to zoom base if set (centralized limits from PlotArea)
  RectF proposed = RectF::fromCoords(new_x_min, new_y_min, new_x_max, new_y_max);
  area_.constrainToZoomBase(proposed);

  // Apply the constrained ranges
  x_map.setDataRange(RangeD{ proposed.xMin(), proposed.xMax() });
  y_map.setDataRange(RangeD{ proposed.yMin(), proposed.yMax() });

  // Apply per-panner limits if enabled (legacy behavior)
  if (limits_enabled_) {
    applyLimits();
  }

  return true;  // Event consumed
}

void PlotPanner::applyLimits() {
  ScaleMap& x_map = area_.xScaleMap();
  ScaleMap& y_map = area_.yScaleMap();

  // Apply X limits
  if (pan_mode_ == PanMode::BOTH_AXES || pan_mode_ == PanMode::X_AXIS) {
    double x_min = x_map.dataRange().min;
    double x_max = x_map.dataRange().max;
    double x_range = x_max - x_min;

    // Clamp to limits (preserve range)
    if (x_min < limit_x_min_) {
      x_min = limit_x_min_;
      x_max = x_min + x_range;
    }
    if (x_max > limit_x_max_) {
      x_max = limit_x_max_;
      x_min = x_max - x_range;
    }

    // Final clamp if range is larger than limits
    x_min = std::max(x_min, limit_x_min_);
    x_max = std::min(x_max, limit_x_max_);

    x_map.setDataRange(RangeD{ x_min, x_max });
  }

  // Apply Y limits
  if (pan_mode_ == PanMode::BOTH_AXES || pan_mode_ == PanMode::Y_AXIS) {
    double y_min = y_map.dataRange().min;
    double y_max = y_map.dataRange().max;
    double y_range = y_max - y_min;

    // Clamp to limits (preserve range)
    if (y_min < limit_y_min_) {
      y_min = limit_y_min_;
      y_max = y_min + y_range;
    }
    if (y_max > limit_y_max_) {
      y_max = limit_y_max_;
      y_min = y_max - y_range;
    }

    // Final clamp if range is larger than limits
    y_min = std::max(y_min, limit_y_min_);
    y_max = std::min(y_max, limit_y_max_);

    y_map.setDataRange(RangeD{ y_min, y_max });
  }
}

void PlotPanner::setPanButton(PanButton button) {
  pan_button_ = button;
}

void PlotPanner::setPanMode(PanMode mode) {
  pan_mode_ = mode;
}

void PlotPanner::setLimits(const RectF& limits) {
  limit_x_min_ = limits.xMin();
  limit_x_max_ = limits.xMax();
  limit_y_min_ = limits.yMin();
  limit_y_max_ = limits.yMax();
}

void PlotPanner::setLimitsEnabled(bool enabled) {
  limits_enabled_ = enabled;
}

}  // namespace splot
