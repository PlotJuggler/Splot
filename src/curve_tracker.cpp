/**
 * @file curve_tracker.cpp
 * @brief Implementation of CurveTracker
 */

#include "splot/curve_tracker.h"

#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/text_renderer.h"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <iomanip>

namespace splot {

struct CurveTracker::Impl {
  PlotArea& area;

  // State
  bool enabled = true;
  bool active = false;
  double cursor_x = 0.0;  // Pixel coordinates
  double cursor_y = 0.0;
  double data_x = 0.0;  // Data coordinates

  // Configuration
  TrackerMode mode = TrackerMode::VALUE;
  uint32_t line_color = 0x808080FF;  // Gray
  float line_width = 1.0F;
  float marker_size = 8.0F;

  // Tracked curves
  std::vector<TrackedCurve> curves;

  explicit Impl(PlotArea& a) : area(a) {
  }

  void extractColor(uint32_t color, float& r, float& g, float& b, float& a) const {
    constexpr float SCALE = 1.0F / 255.0F;
    r = static_cast<float>((color >> 24U) & 0xFFU) * SCALE;
    g = static_cast<float>((color >> 16U) & 0xFFU) * SCALE;
    b = static_cast<float>((color >> 8U) & 0xFFU) * SCALE;
    a = static_cast<float>(color & 0xFFU) * SCALE;
  }

  std::string formatValue(double value) const {
    std::ostringstream oss;
    if (std::abs(value) < 0.001 || std::abs(value) >= 10000.0) {
      oss << std::scientific << std::setprecision(3) << value;
    } else {
      oss << std::fixed << std::setprecision(3) << value;
    }
    return oss.str();
  }
};

CurveTracker::CurveTracker(PlotArea& area) : impl_(std::make_unique<Impl>(area)) {
}

CurveTracker::~CurveTracker() = default;

CurveTracker::CurveTracker(CurveTracker&&) noexcept = default;
CurveTracker& CurveTracker::operator=(CurveTracker&&) noexcept = default;

bool CurveTracker::onMouseMove(const MouseMoveEvent& event) {
  if (!impl_->enabled) {
    impl_->active = false;
    return false;
  }

  impl_->cursor_x = event.x;
  impl_->cursor_y = event.y;

  // Check if inside plot area
  impl_->active = impl_->area.contains(static_cast<int>(event.x), static_cast<int>(event.y));

  if (impl_->active) {
    // Convert to data coordinates
    impl_->data_x = impl_->area.pixelToDataX(event.x);
  }

  return impl_->active;
}

void CurveTracker::render(LineRenderer& line_renderer, TextRenderer* text_renderer,
                          MarkerRenderer* marker_renderer, int canvas_width, int canvas_height) {
  if (!impl_->enabled || !impl_->active) {
    return;
  }

  // Pixel to NDC conversion
  auto px_to_ndc_x = [canvas_width](float px) {
    return (px / static_cast<float>(canvas_width)) * 2.0F - 1.0F;
  };
  auto px_to_ndc_y = [canvas_height](float py) {
    return 1.0F - (py / static_cast<float>(canvas_height)) * 2.0F;
  };

  // Get plot area bounds
  auto top = static_cast<float>(impl_->area.top());
  auto bottom = static_cast<float>(impl_->area.bottom());
  auto cursor_px = static_cast<float>(impl_->cursor_x);

  // Clamp cursor to plot area
  cursor_px = std::max(cursor_px, static_cast<float>(impl_->area.left()));
  cursor_px = std::min(cursor_px, static_cast<float>(impl_->area.right()));

  // Draw vertical crosshair line
  float r = 0.0F;
  float g = 0.0F;
  float b = 0.0F;
  float a = 0.0F;
  impl_->extractColor(impl_->line_color, r, g, b, a);

  float ndc_x = px_to_ndc_x(cursor_px);
  float ndc_top = px_to_ndc_y(top);
  float ndc_bottom = px_to_ndc_y(bottom);

  line_renderer.addSegment(ndc_x, ndc_top, ndc_x, ndc_bottom, r, g, b, a, impl_->line_width);

  // Process each tracked curve
  if (impl_->mode == TrackerMode::LINE_ONLY) {
    return;  // Only draw line, no values or markers
  }

  float label_y_offset = 20.0F;  // Starting offset from top of plot area
  constexpr float LABEL_SPACING = 18.0F;

  for (const auto& curve : impl_->curves) {
    if (!curve.value_at) {
      continue;
    }

    // Get value at tracker X position
    double value = curve.value_at(impl_->data_x);

    // Convert value to pixel Y
    auto value_py = static_cast<float>(impl_->area.dataToPixelY(value));

    // Draw marker at curve intersection
    if (marker_renderer != nullptr) {
      float mr = 0.0F;
      float mg = 0.0F;
      float mb = 0.0F;
      float ma = 0.0F;
      impl_->extractColor(curve.color, mr, mg, mb, ma);

      float marker_ndc_x = px_to_ndc_x(cursor_px);
      float marker_ndc_y = px_to_ndc_y(value_py);

      marker_renderer->addMarker(marker_ndc_x, marker_ndc_y, impl_->marker_size, mr, mg, mb, ma,
                                 MarkerShape::Circle);
    }

    // Draw value label
    if (text_renderer != nullptr) {
      std::string label;
      if (impl_->mode == TrackerMode::VALUE_NAME && !curve.name.empty()) {
        label = curve.name + ": " + impl_->formatValue(value);
      } else {
        label = impl_->formatValue(value);
      }

      // Position label near cursor
      float label_x = cursor_px + 10.0F;
      float label_y = top + label_y_offset;

      // Check if label would go off right edge
      if (label_x > static_cast<float>(impl_->area.right()) - 80.0F) {
        label_x = cursor_px - 80.0F;  // Move to left of cursor
      }

      float tr = 0.0F;
      float tg = 0.0F;
      float tb = 0.0F;
      float ta = 0.0F;
      impl_->extractColor(curve.color, tr, tg, tb, ta);

      // Convert color components to RGBA uint32
      auto rb = static_cast<uint32_t>(tr * 255.0F) & 0xFFU;
      auto gb = static_cast<uint32_t>(tg * 255.0F) & 0xFFU;
      auto bb = static_cast<uint32_t>(tb * 255.0F) & 0xFFU;
      auto ab = static_cast<uint32_t>(ta * 255.0F) & 0xFFU;
      uint32_t text_color = (rb << 24U) | (gb << 16U) | (bb << 8U) | ab;

      text_renderer->drawText(label.c_str(), label_x, label_y, 14.0F, text_color);

      label_y_offset += LABEL_SPACING;
    }
  }
}

void CurveTracker::addCurve(const TrackedCurve& curve) {
  impl_->curves.push_back(curve);
}

void CurveTracker::clearCurves() {
  impl_->curves.clear();
}

void CurveTracker::setMode(TrackerMode mode) {
  impl_->mode = mode;
}

TrackerMode CurveTracker::mode() const {
  return impl_->mode;
}

void CurveTracker::setEnabled(bool enabled) {
  impl_->enabled = enabled;
  if (!enabled) {
    impl_->active = false;
  }
}

bool CurveTracker::isEnabled() const {
  return impl_->enabled;
}

bool CurveTracker::isActive() const {
  return impl_->active;
}

double CurveTracker::trackerX() const {
  return impl_->data_x;
}

void CurveTracker::setLineColor(uint32_t color) {
  impl_->line_color = color;
}

void CurveTracker::setLineWidth(float width) {
  impl_->line_width = width;
}

void CurveTracker::setMarkerSize(float size) {
  impl_->marker_size = size;
}

}  // namespace splot
