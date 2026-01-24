#include "splot/plot.h"

#include "splot/curve_tracker.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/margins.h"
#include "splot/plot_area.h"
#include "splot/plot_axis.h"
#include "splot/plot_curve_base.h"
#include "splot/plot_grid.h"
#include "splot/plot_legend.h"
#include "splot/plot_magnifier.h"
#include "splot/plot_marker.h"
#include "splot/plot_panner.h"
#include "splot/plot_series_data.h"
#include "splot/plot_zoomer.h"
#include "splot/rect.h"
#include "splot/text_renderer.h"

#include "sokol_gfx.h"

#include <algorithm>
#include <cassert>
#include <vector>

namespace splot {

struct Plot::Impl {
  PlotArea plot_area;
  LineRenderer line_renderer;
  MarkerRenderer marker_renderer;
  TextRenderer text_renderer;

  std::unique_ptr<PlotAxis> x_axis;
  std::unique_ptr<PlotAxis> y_axis;
  std::unique_ptr<PlotGrid> grid;

  std::unique_ptr<PlotMagnifier> magnifier;
  std::unique_ptr<PlotPanner> panner;
  std::unique_ptr<PlotZoomer> zoomer;

  std::unique_ptr<PlotLegend> legend;
  std::unique_ptr<CurveTracker> tracker;
  std::vector<std::unique_ptr<PlotMarker>> markers;

  std::vector<PlotCurveBase*> curves;

  Color background_color = Color::rgba(0.0F, 0.0F, 0.0F, 0.0F);  // transparent = no background
  bool auto_scale_enabled = true;
  bool zoom_enabled = true;
  bool pan_enabled = true;
  bool rect_zoom_enabled = false;
  bool needs_auto_scale = true;
};

Plot::Plot() : impl_(std::make_unique<Impl>()) {
}
Plot::~Plot() = default;
Plot::Plot(Plot&&) noexcept = default;
Plot& Plot::operator=(Plot&&) noexcept = default;

void Plot::init() {
  impl_->line_renderer.init();
  // Round caps prevent visible gaps between sub-pixel line segments on diagonals
  impl_->line_renderer.setLineCap(LineCap::Round);
  impl_->marker_renderer.init();
  impl_->text_renderer.init();

  // Default margins
  impl_->plot_area.setMargins(Margins{ 60, 20, 20, 40 });

  // Create axes (LEFT for Y, BOTTOM for X)
  impl_->x_axis = std::make_unique<PlotAxis>(AxisPosition::BOTTOM, &impl_->plot_area.xScaleMap());
  impl_->y_axis = std::make_unique<PlotAxis>(AxisPosition::LEFT, &impl_->plot_area.yScaleMap());

  // Create grid
  impl_->grid =
      std::make_unique<PlotGrid>(&impl_->plot_area.xScaleMap(), &impl_->plot_area.yScaleMap());

  // Create interaction handlers
  impl_->magnifier = std::make_unique<PlotMagnifier>(impl_->plot_area);
  impl_->panner = std::make_unique<PlotPanner>(impl_->plot_area);
  impl_->zoomer = std::make_unique<PlotZoomer>(impl_->plot_area);

  // Create legend and tracker (hidden by default)
  impl_->legend = std::make_unique<PlotLegend>();
  impl_->legend->setVisible(false);
  impl_->tracker = std::make_unique<CurveTracker>(impl_->plot_area);
  impl_->tracker->setEnabled(false);
}

void Plot::render(int canvas_width, int canvas_height) {
  auto& area = impl_->plot_area;
  area.setCanvasSize(canvas_width, canvas_height);

  // Auto-scale if enabled and data changed
  if (impl_->auto_scale_enabled && impl_->needs_auto_scale) {
    autoScale(0.05);
  }

  // Set up text renderer projection
  impl_->text_renderer.beginFrame(canvas_width, canvas_height);

  // 1. Render axes (unclipped)
  impl_->line_renderer.beginBatch();
  if (impl_->x_axis) {
    impl_->x_axis->render(impl_->line_renderer, impl_->text_renderer, area, canvas_width,
                          canvas_height);
  }
  if (impl_->y_axis) {
    impl_->y_axis->render(impl_->line_renderer, impl_->text_renderer, area, canvas_width,
                          canvas_height);
  }
  impl_->line_renderer.draw(canvas_width, canvas_height);

  // 2. Apply scissor clipping to plot area
  sg_apply_scissor_rect(area.left(), area.top(), area.width(), area.height(), true);

  // 2b. Draw plot area background (if non-transparent)
  if (impl_->background_color.a > 0.0F) {
    impl_->line_renderer.beginBatch();
    // Draw a horizontal line spanning the plot area with width = area height
    float left_px = static_cast<float>(area.left());
    float right_px = left_px + static_cast<float>(area.width());
    float center_y_px = static_cast<float>(area.top()) + static_cast<float>(area.height()) * 0.5F;
    float w = static_cast<float>(canvas_width);
    float h = static_cast<float>(canvas_height);
    float ndc_y = 1.0F - (center_y_px / h) * 2.0F;
    Point2F left_ndc((left_px / w) * 2.0F - 1.0F, ndc_y);
    Point2F right_ndc((right_px / w) * 2.0F - 1.0F, ndc_y);
    impl_->line_renderer.addSegment(left_ndc, right_ndc, impl_->background_color,
                                    static_cast<float>(area.height()));
    impl_->line_renderer.draw(canvas_width, canvas_height);
  }

  // 3. Render grid (clipped)
  impl_->line_renderer.beginBatch();
  if (impl_->grid) {
    impl_->grid->render(impl_->line_renderer, area, canvas_width, canvas_height);
  }
  impl_->line_renderer.draw(canvas_width, canvas_height);

  // 4. Render curves (clipped)
  impl_->line_renderer.beginBatch();
  for (auto* curve : impl_->curves) {
    if (curve != nullptr && curve->isVisible()) {
      curve->render(area, impl_->line_renderer, impl_->marker_renderer);
    }
  }
  impl_->line_renderer.draw(canvas_width, canvas_height);

  // 5. Render markers (clipped - in data space)
  if (!impl_->markers.empty()) {
    impl_->line_renderer.beginBatch();
    impl_->marker_renderer.beginBatch();
    for (const auto& m : impl_->markers) {
      if (m && m->isVisible()) {
        m->render(impl_->line_renderer, impl_->marker_renderer, area, canvas_width, canvas_height);
      }
    }
    impl_->line_renderer.draw(canvas_width, canvas_height);
    impl_->marker_renderer.draw(canvas_width, canvas_height);
  }

  // 6. Render tracker (clipped)
  if (impl_->tracker && impl_->tracker->isEnabled() && impl_->tracker->isActive()) {
    impl_->line_renderer.beginBatch();
    impl_->marker_renderer.beginBatch();
    impl_->tracker->render(impl_->line_renderer, &impl_->text_renderer, &impl_->marker_renderer,
                           canvas_width, canvas_height);
    impl_->line_renderer.draw(canvas_width, canvas_height);
    impl_->marker_renderer.draw(canvas_width, canvas_height);
  }

  // 7. Render zoom rectangle if selecting
  if (impl_->rect_zoom_enabled && impl_->zoomer) {
    impl_->line_renderer.beginBatch();
    impl_->zoomer->render(impl_->line_renderer, canvas_width, canvas_height);
    impl_->line_renderer.draw(canvas_width, canvas_height);
  }

  // 8. Clear scissor
  sg_apply_scissor_rect(0, 0, canvas_width, canvas_height, true);

  // 9. Render legend (unclipped overlay)
  if (impl_->legend && impl_->legend->isVisible()) {
    impl_->line_renderer.beginBatch();
    impl_->marker_renderer.beginBatch();
    impl_->legend->render(impl_->line_renderer, impl_->marker_renderer, impl_->text_renderer, area,
                          canvas_width, canvas_height);
    impl_->line_renderer.draw(canvas_width, canvas_height);
    impl_->marker_renderer.draw(canvas_width, canvas_height);
  }

  // 10. Flush text
  impl_->text_renderer.flush(canvas_width, canvas_height);
}

void Plot::attachCurve(PlotCurveBase* curve) {
  if (curve != nullptr) {
    impl_->curves.push_back(curve);
    impl_->needs_auto_scale = true;
  }
}

void Plot::detachCurve(PlotCurveBase* curve) {
  auto& curves = impl_->curves;
  curves.erase(std::remove(curves.begin(), curves.end(), curve), curves.end());
}

void Plot::detachAllCurves() {
  impl_->curves.clear();
}

size_t Plot::curveCount() const {
  return impl_->curves.size();
}

void Plot::setAutoScaleEnabled(bool enabled) {
  impl_->auto_scale_enabled = enabled;
}

bool Plot::isAutoScaleEnabled() const {
  return impl_->auto_scale_enabled;
}

void Plot::autoScale(double padding) {
  if (impl_->curves.empty()) {
    return;
  }

  // Compute union of all visible curve data bounds
  RectF combined;
  bool first = true;
  for (const auto* curve : impl_->curves) {
    if (!curve->isVisible() || !curve->hasData()) {
      continue;
    }

    RectF bounds = curve->bounds();
    if (!bounds.isValid()) {
      continue;
    }

    if (first) {
      combined = bounds;
      first = false;
    } else {
      combined = combined.united(bounds);
    }
  }

  if (first) {
    return;  // No valid bounds found
  }

  impl_->plot_area.autoScale(combined, padding);
  impl_->needs_auto_scale = false;
}

void Plot::setMargins(const Margins& margins) {
  impl_->plot_area.setMargins(margins);
}

void Plot::setXRange(RangeD range) {
  impl_->plot_area.setXRange(range);
}

void Plot::setYRange(RangeD range) {
  impl_->plot_area.setYRange(range);
}

void Plot::setBackgroundColor(const Color& color) {
  impl_->background_color = color;
}

PlotArea& Plot::plotArea() {
  return impl_->plot_area;
}
const PlotArea& Plot::plotArea() const {
  return impl_->plot_area;
}

PlotAxis& Plot::xAxis() {
  return *impl_->x_axis;
}
const PlotAxis& Plot::xAxis() const {
  return *impl_->x_axis;
}

PlotAxis& Plot::yAxis() {
  return *impl_->y_axis;
}
const PlotAxis& Plot::yAxis() const {
  return *impl_->y_axis;
}

PlotGrid& Plot::grid() {
  return *impl_->grid;
}
const PlotGrid& Plot::grid() const {
  return *impl_->grid;
}

PlotMagnifier& Plot::magnifier() {
  return *impl_->magnifier;
}
PlotPanner& Plot::panner() {
  return *impl_->panner;
}
PlotZoomer& Plot::zoomer() {
  return *impl_->zoomer;
}

bool Plot::onScroll(const ScrollEvent& event) {
  // Legend gets first priority for scroll (font size adjustment)
  if (impl_->legend && impl_->legend->isVisible()) {
    if (impl_->legend->onScroll(event)) {
      return true;
    }
  }
  if (impl_->zoom_enabled && impl_->magnifier) {
    return impl_->magnifier->onScroll(event);
  }
  return false;
}

bool Plot::onMouseButton(const MouseButtonEvent& event) {
  // Legend gets first priority (click/drag)
  if (impl_->legend && impl_->legend->isVisible()) {
    if (impl_->legend->onMouseButton(event)) {
      return true;
    }
  }
  if (impl_->rect_zoom_enabled && impl_->zoomer) {
    if (impl_->zoomer->onMouseButton(event)) {
      return true;
    }
  }
  if (impl_->pan_enabled && impl_->panner) {
    if (impl_->panner->onMouseButton(event)) {
      return true;
    }
  }
  return false;
}

bool Plot::onMouseMove(const MouseMoveEvent& event) {
  // Legend gets first priority (drag)
  if (impl_->legend && impl_->legend->isVisible()) {
    if (impl_->legend->onMouseMove(event)) {
      return true;
    }
  }
  // Tracker doesn't consume events — it just updates position
  if (impl_->tracker && impl_->tracker->isEnabled()) {
    impl_->tracker->onMouseMove(event);
  }
  if (impl_->rect_zoom_enabled && impl_->zoomer) {
    if (impl_->zoomer->onMouseMove(event)) {
      return true;
    }
  }
  if (impl_->pan_enabled && impl_->panner) {
    if (impl_->panner->onMouseMove(event)) {
      return true;
    }
  }
  return false;
}

bool Plot::onKey(const KeyEvent& event) {
  if (impl_->zoom_enabled && impl_->magnifier) {
    if (impl_->magnifier->onKey(event)) {
      return true;
    }
  }
  return false;
}

void Plot::setZoomEnabled(bool enabled) {
  impl_->zoom_enabled = enabled;
}
bool Plot::isZoomEnabled() const {
  return impl_->zoom_enabled;
}

void Plot::setPanEnabled(bool enabled) {
  impl_->pan_enabled = enabled;
}
bool Plot::isPanEnabled() const {
  return impl_->pan_enabled;
}

void Plot::setRectZoomEnabled(bool enabled) {
  impl_->rect_zoom_enabled = enabled;
}
bool Plot::isRectZoomEnabled() const {
  return impl_->rect_zoom_enabled;
}

// --- Renderer Access ---

LineRenderer& Plot::lineRenderer() {
  return impl_->line_renderer;
}
MarkerRenderer& Plot::markerRenderer() {
  return impl_->marker_renderer;
}
TextRenderer& Plot::textRenderer() {
  return impl_->text_renderer;
}

// --- Legend ---

void Plot::setLegendVisible(bool visible) {
  if (impl_->legend) {
    impl_->legend->setVisible(visible);
  }
}

bool Plot::isLegendVisible() const {
  return impl_->legend && impl_->legend->isVisible();
}

void Plot::setLegendPosition(LegendPosition pos) {
  if (impl_->legend) {
    impl_->legend->setPosition(pos);
  }
}

PlotLegend& Plot::legend() {
  return *impl_->legend;
}

// --- Markers ---

PlotMarker& Plot::addMarker(MarkerType type, Point2D position) {
  impl_->markers.push_back(std::make_unique<PlotMarker>(type, position));
  return *impl_->markers.back();
}

void Plot::removeMarker(size_t index) {
  assert(index < impl_->markers.size() && "Marker index out of bounds");
  impl_->markers.erase(impl_->markers.begin() + static_cast<ptrdiff_t>(index));
}

void Plot::clearMarkers() {
  impl_->markers.clear();
}

size_t Plot::markerCount() const {
  return impl_->markers.size();
}

PlotMarker& Plot::marker(size_t index) {
  assert(index < impl_->markers.size() && "Marker index out of bounds");
  return *impl_->markers[index];
}

// --- Tracker ---

void Plot::setTrackerEnabled(bool enabled) {
  if (impl_->tracker) {
    impl_->tracker->setEnabled(enabled);
  }
}

bool Plot::isTrackerEnabled() const {
  return impl_->tracker && impl_->tracker->isEnabled();
}

void Plot::setTrackerMode(TrackerMode mode) {
  if (impl_->tracker) {
    impl_->tracker->setMode(mode);
  }
}

CurveTracker& Plot::tracker() {
  return *impl_->tracker;
}

}  // namespace splot
