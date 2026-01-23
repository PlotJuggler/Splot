/**
 * @file curve_tracker.cpp
 * @brief Implementation of CurveTracker
 */

#include "splot/curve_tracker.h"

#include "splot/color.h"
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
  Color line_color = Color::gray();
  float line_width = 1.0F;
  float marker_size = 8.0F;

  // Tracked curves
  std::vector<TrackedCurve> curves;

  explicit Impl(PlotArea& a) : area(a) {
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
  const Color& line_color = impl_->line_color;

  float ndc_x = px_to_ndc_x(cursor_px);
  float ndc_top = px_to_ndc_y(top);
  float ndc_bottom = px_to_ndc_y(bottom);

  line_renderer.addSegment(Point2F(ndc_x, ndc_top), Point2F(ndc_x, ndc_bottom), line_color,
                           impl_->line_width);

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
      float marker_ndc_x = px_to_ndc_x(cursor_px);
      float marker_ndc_y = px_to_ndc_y(value_py);

      marker_renderer->addMarker(Point2F(marker_ndc_x, marker_ndc_y), impl_->marker_size,
                                 curve.color, MarkerShape::Circle);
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

      text_renderer->drawText(label.c_str(), label_x, label_y, 14.0F, curve.color);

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

void CurveTracker::setLineColor(const Color& color) {
  impl_->line_color = color;
}

void CurveTracker::setLineWidth(float width) {
  impl_->line_width = width;
}

void CurveTracker::setMarkerSize(float size) {
  impl_->marker_size = size;
}

}  // namespace splot
