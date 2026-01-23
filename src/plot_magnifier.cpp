/**
 * @file plot_magnifier.cpp
 * @brief PlotMagnifier implementation - zoom logic extracted from 05_coordinates.cpp
 */

#include "splot/plot_magnifier.h"
#include "splot/plot_area.h"
#include "splot/rect.h"
#include "splot/scale_map.h"

#include <algorithm>

namespace splot {

PlotMagnifier::PlotMagnifier(PlotArea& area) : area_(area) {
}

bool PlotMagnifier::onScroll(const ScrollEvent& event) {
  // Zoom centered on mouse position (extracted from 05_coordinates.cpp:312-343)

  // Calculate zoom factor: scroll_y > 0 = zoom in (shrink range)
  float zoom_multiplier = (event.dy > 0) ? (1.0F - static_cast<float>(zoom_factor_)) :
                                           (1.0F + static_cast<float>(zoom_factor_));

  // Get mouse position in data coordinates
  double center_x = area_.pixelToDataX(event.x);
  double center_y = area_.pixelToDataY(event.y);

  // Get current ranges
  ScaleMap& x_map = area_.xScaleMap();
  ScaleMap& y_map = area_.yScaleMap();

  double x_range = x_map.dataRange().span();
  double y_range = y_map.dataRange().span();

  // Compute new ranges
  double new_x_min = x_map.dataRange().min;
  double new_x_max = x_map.dataRange().max;
  double new_y_min = y_map.dataRange().min;
  double new_y_max = y_map.dataRange().max;

  // Apply zoom to X axis if enabled
  if (zoom_mode_ == ZoomMode::BOTH_AXES || zoom_mode_ == ZoomMode::X_AXIS) {
    // Calculate new range
    double new_x_range = x_range * static_cast<double>(zoom_multiplier);

    // Enforce limits
    new_x_range = std::max(new_x_range, min_range_);
    new_x_range = std::min(new_x_range, max_range_);

    // Keep mouse position fixed (proportional distance from edges)
    double x_ratio = (center_x - x_map.dataRange().min) / x_range;

    new_x_min = center_x - x_ratio * new_x_range;
    new_x_max = new_x_min + new_x_range;
  }

  // Apply zoom to Y axis if enabled
  if (zoom_mode_ == ZoomMode::BOTH_AXES || zoom_mode_ == ZoomMode::Y_AXIS) {
    // Calculate new range
    double new_y_range = y_range * static_cast<double>(zoom_multiplier);

    // Enforce limits
    new_y_range = std::max(new_y_range, min_range_);
    new_y_range = std::min(new_y_range, max_range_);

    // Keep mouse position fixed (proportional distance from edges)
    double y_ratio = (center_y - y_map.dataRange().min) / y_range;

    new_y_min = center_y - y_ratio * new_y_range;
    new_y_max = new_y_min + new_y_range;
  }

  // Constrain to zoom base if set
  RectF proposed = RectF::fromCoords(new_x_min, new_y_min, new_x_max, new_y_max);
  area_.constrainToZoomBase(proposed);

  // Apply the constrained ranges
  x_map.setDataRange(RangeD{ proposed.xMin(), proposed.xMax() });
  y_map.setDataRange(RangeD{ proposed.yMin(), proposed.yMax() });

  return true;  // Event consumed
}

bool PlotMagnifier::onKey(const KeyEvent& event) {
  // Handle keyboard zoom shortcuts (layout-independent)
  if (!event.pressed || !event.ctrl) {
    return false;
  }

  // Use semantic key constants from input_events.h
  // Arrow keys work on ALL keyboard layouts (same physical position worldwide)
  // Numpad keys are a bonus for desktop users who have numeric keypads

  if (event.key == KEY_UP || event.key == KEY_KP_ADD) {
    // Zoom in at center of plot area
    ScrollEvent scroll_evt{};
    scroll_evt.x = static_cast<double>(area_.left()) + static_cast<double>(area_.width()) / 2.0;
    scroll_evt.y = static_cast<double>(area_.top()) + static_cast<double>(area_.height()) / 2.0;
    scroll_evt.dy = 1.0;  // Zoom in
    scroll_evt.dx = 0.0;
    scroll_evt.timestamp = 0;

    return onScroll(scroll_evt);
  }

  if (event.key == KEY_DOWN || event.key == KEY_KP_SUBTRACT) {
    // Zoom out at center of plot area
    ScrollEvent scroll_evt{};
    scroll_evt.x = static_cast<double>(area_.left()) + static_cast<double>(area_.width()) / 2.0;
    scroll_evt.y = static_cast<double>(area_.top()) + static_cast<double>(area_.height()) / 2.0;
    scroll_evt.dy = -1.0;  // Zoom out
    scroll_evt.dx = 0.0;
    scroll_evt.timestamp = 0;

    return onScroll(scroll_evt);
  }

  return false;
}

void PlotMagnifier::setZoomFactor(double factor) {
  zoom_factor_ = factor;
}

void PlotMagnifier::setZoomMode(ZoomMode mode) {
  zoom_mode_ = mode;
}

void PlotMagnifier::setMinRange(double min_range) {
  min_range_ = min_range;
}

void PlotMagnifier::setMaxRange(double max_range) {
  max_range_ = max_range;
}

}  // namespace splot
