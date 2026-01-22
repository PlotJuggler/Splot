/**
 * @file plot_zoomer.cpp
 * @brief Implementation of PlotZoomer
 */

#include "splot/plot_zoomer.h"

#include "splot/line_renderer.h"
#include "splot/plot_area.h"

#include <algorithm>
#include <vector>

namespace splot {

struct ZoomLevel {
  double x_min;
  double x_max;
  double y_min;
  double y_max;
};

struct PlotZoomer::Impl {
  PlotArea& area;

  // Selection state
  bool selecting = false;
  double start_x = 0.0;
  double start_y = 0.0;
  double current_x = 0.0;
  double current_y = 0.0;

  // Configuration
  ZoomButton zoom_button = ZoomButton::LEFT;
  int min_selection_size = 10;
  uint32_t rubber_band_color = 0x4080FFFF;  // Blue with alpha
  float rubber_band_width = 1.0F;

  // Zoom history stack
  std::vector<ZoomLevel> zoom_stack;

  explicit Impl(PlotArea& a) : area(a) {
  }

  void extractColor(uint32_t color, float& r, float& g, float& b, float& a) const {
    constexpr float SCALE = 1.0F / 255.0F;
    r = static_cast<float>((color >> 24U) & 0xFFU) * SCALE;
    g = static_cast<float>((color >> 16U) & 0xFFU) * SCALE;
    b = static_cast<float>((color >> 8U) & 0xFFU) * SCALE;
    a = static_cast<float>(color & 0xFFU) * SCALE;
  }
};

PlotZoomer::PlotZoomer(PlotArea& area) : impl_(std::make_unique<Impl>(area)) {
}

PlotZoomer::~PlotZoomer() = default;

PlotZoomer::PlotZoomer(PlotZoomer&&) noexcept = default;
PlotZoomer& PlotZoomer::operator=(PlotZoomer&&) noexcept = default;

bool PlotZoomer::onMouseButton(const MouseButtonEvent& event) {
  int expected_button = static_cast<int>(impl_->zoom_button);

  if (event.button == expected_button) {
    if (event.pressed) {
      // Start selection if inside plot area
      if (impl_->area.contains(static_cast<int>(event.x), static_cast<int>(event.y))) {
        impl_->selecting = true;
        impl_->start_x = event.x;
        impl_->start_y = event.y;
        impl_->current_x = event.x;
        impl_->current_y = event.y;
        return true;
      }
    } else if (impl_->selecting) {
      // End selection
      impl_->selecting = false;

      // Calculate selection rectangle in pixels
      double min_px = std::min(impl_->start_x, impl_->current_x);
      double max_px = std::max(impl_->start_x, impl_->current_x);
      double min_py = std::min(impl_->start_y, impl_->current_y);
      double max_py = std::max(impl_->start_y, impl_->current_y);

      // Check minimum size
      double width = max_px - min_px;
      double height = max_py - min_py;

      if (width >= impl_->min_selection_size && height >= impl_->min_selection_size) {
        // Save current zoom level to stack
        pushZoomStack();

        // Convert pixel coordinates to data coordinates
        double data_x_min = impl_->area.pixelToDataX(min_px);
        double data_x_max = impl_->area.pixelToDataX(max_px);
        double data_y_min = impl_->area.pixelToDataY(max_py);  // Y is inverted
        double data_y_max = impl_->area.pixelToDataY(min_py);

        // Apply new zoom
        impl_->area.setXRange(splot::RangeD(data_x_min, data_x_max));
        impl_->area.setYRange(splot::RangeD(data_y_min, data_y_max));
      }

      return true;
    }
  }

  // Right-click to unzoom (if not using right button for selection)
  if (event.button == static_cast<int>(ZoomButton::RIGHT) &&
      impl_->zoom_button != ZoomButton::RIGHT && event.pressed) {
    if (impl_->area.contains(static_cast<int>(event.x), static_cast<int>(event.y))) {
      popZoomStack();
      return true;
    }
  }

  return false;
}

bool PlotZoomer::onMouseMove(const MouseMoveEvent& event) {
  if (impl_->selecting) {
    impl_->current_x = event.x;
    impl_->current_y = event.y;
    return true;
  }
  return false;
}

void PlotZoomer::render(LineRenderer& line_renderer, int canvas_width, int canvas_height) {
  if (!impl_->selecting) {
    return;
  }

  // Get selection bounds
  auto min_px = static_cast<float>(std::min(impl_->start_x, impl_->current_x));
  auto max_px = static_cast<float>(std::max(impl_->start_x, impl_->current_x));
  auto min_py = static_cast<float>(std::min(impl_->start_y, impl_->current_y));
  auto max_py = static_cast<float>(std::max(impl_->start_y, impl_->current_y));

  // Clamp to plot area
  min_px = std::max(min_px, static_cast<float>(impl_->area.left()));
  max_px = std::min(max_px, static_cast<float>(impl_->area.right()));
  min_py = std::max(min_py, static_cast<float>(impl_->area.top()));
  max_py = std::min(max_py, static_cast<float>(impl_->area.bottom()));

  // Convert to NDC
  auto px_to_ndc_x = [canvas_width](float px) {
    return (px / static_cast<float>(canvas_width)) * 2.0F - 1.0F;
  };
  auto px_to_ndc_y = [canvas_height](float py) {
    return 1.0F - (py / static_cast<float>(canvas_height)) * 2.0F;
  };

  float ndc_left = px_to_ndc_x(min_px);
  float ndc_right = px_to_ndc_x(max_px);
  float ndc_top = px_to_ndc_y(min_py);
  float ndc_bottom = px_to_ndc_y(max_py);

  // Get color
  float r = 0.0F;
  float g = 0.0F;
  float b = 0.0F;
  float a = 0.0F;
  impl_->extractColor(impl_->rubber_band_color, r, g, b, a);

  float w = impl_->rubber_band_width;

  // Draw rectangle outline
  line_renderer.addSegment(ndc_left, ndc_top, ndc_right, ndc_top, r, g, b, a, w);        // Top
  line_renderer.addSegment(ndc_right, ndc_top, ndc_right, ndc_bottom, r, g, b, a, w);    // Right
  line_renderer.addSegment(ndc_right, ndc_bottom, ndc_left, ndc_bottom, r, g, b, a, w);  // Bottom
  line_renderer.addSegment(ndc_left, ndc_bottom, ndc_left, ndc_top, r, g, b, a, w);      // Left
}

bool PlotZoomer::isSelecting() const {
  return impl_->selecting;
}

void PlotZoomer::setZoomButton(ZoomButton button) {
  impl_->zoom_button = button;
}

void PlotZoomer::setMinSelectionSize(int size) {
  impl_->min_selection_size = size;
}

void PlotZoomer::setRubberBandColor(uint32_t color) {
  impl_->rubber_band_color = color;
}

void PlotZoomer::setRubberBandWidth(float width) {
  impl_->rubber_band_width = width;
}

void PlotZoomer::pushZoomStack() {
  ZoomLevel level;
  level.x_min = impl_->area.xScaleMap().dataMin();
  level.x_max = impl_->area.xScaleMap().dataMax();
  level.y_min = impl_->area.yScaleMap().dataMin();
  level.y_max = impl_->area.yScaleMap().dataMax();
  impl_->zoom_stack.push_back(level);
}

bool PlotZoomer::popZoomStack() {
  if (impl_->zoom_stack.empty()) {
    return false;
  }

  ZoomLevel level = impl_->zoom_stack.back();
  impl_->zoom_stack.pop_back();

  impl_->area.setXRange(splot::RangeD(level.x_min, level.x_max));
  impl_->area.setYRange(splot::RangeD(level.y_min, level.y_max));

  return true;
}

void PlotZoomer::clearZoomStack() {
  impl_->zoom_stack.clear();
}

bool PlotZoomer::canUnzoom() const {
  return !impl_->zoom_stack.empty();
}

}  // namespace splot
