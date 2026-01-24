#include "splot/plot.h"

#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/margins.h"
#include "splot/plot_area.h"
#include "splot/plot_axis.h"
#include "splot/plot_curve.h"
#include "splot/plot_grid.h"
#include "splot/plot_magnifier.h"
#include "splot/plot_panner.h"
#include "splot/plot_series_data.h"
#include "splot/plot_zoomer.h"
#include "splot/rect.h"
#include "splot/text_renderer.h"

#include "sokol_gfx.h"

#include <algorithm>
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

  std::vector<PlotCurve*> curves;

  Color background_color = Color::rgb(1.0F, 1.0F, 1.0F);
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

  // 5. Render zoom rectangle if selecting
  if (impl_->rect_zoom_enabled && impl_->zoomer) {
    impl_->line_renderer.beginBatch();
    impl_->zoomer->render(impl_->line_renderer, canvas_width, canvas_height);
    impl_->line_renderer.draw(canvas_width, canvas_height);
  }

  // 6. Clear scissor
  sg_apply_scissor_rect(0, 0, canvas_width, canvas_height, true);

  // 7. Flush text
  impl_->text_renderer.flush(canvas_width, canvas_height);
}

void Plot::attachCurve(PlotCurve* curve) {
  if (curve != nullptr) {
    impl_->curves.push_back(curve);
    impl_->needs_auto_scale = true;
  }
}

void Plot::detachCurve(PlotCurve* curve) {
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
    if (!curve->isVisible()) {
      continue;
    }
    if (curve->data().size() == 0) {
      continue;
    }

    RectF bounds = curve->data().bounds();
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
  if (impl_->zoom_enabled && impl_->magnifier) {
    return impl_->magnifier->onScroll(event);
  }
  return false;
}

bool Plot::onMouseButton(const MouseButtonEvent& event) {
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

}  // namespace splot
