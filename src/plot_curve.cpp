/**
 * @file plot_curve.cpp
 * @brief PlotCurve implementation
 */

#include "splot/plot_curve.h"

#include "splot/curve_attributes.h"
#include "splot/curve_style.h"
#include "splot/decimated_series.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_series_data.h"

#include <cassert>

namespace splot {

struct PlotCurve::Impl {
  std::unique_ptr<PlotSeriesData> data;
  std::unique_ptr<DecimatedSeries> decimated;
  std::unique_ptr<CurveStyle> style;
  CurveAttributes attrs;
  CurveStyleType style_type = CurveStyleType::Lines;
  bool decimated_dirty = true;

  void ensureDecimated() {
    if (!decimated_dirty && decimated) {
      return;
    }

    // Build or rebuild decimated series
    const size_t count = data->size();
    if (count == 0) {
      decimated_dirty = false;
      return;
    }

    // Copy data into arrays for DecimatedSeries
    std::vector<float> x_vals(count);
    std::vector<float> y_vals(count);
    for (size_t i = 0; i < count; ++i) {
      const Point2D pt = data->sample(i);
      x_vals[i] = static_cast<float>(pt.x);
      y_vals[i] = static_cast<float>(pt.y);
    }

    decimated = std::make_unique<DecimatedSeries>(count);
    decimated->setData(x_vals.data(), y_vals.data(), count);
    decimated->setDecimationEnabled(true);
    decimated_dirty = false;
  }

  bool shouldDecimate(const PlotArea& area) const {
    // Use decimation if we have more than 2× the plot width in points
    const size_t point_count = data->size();
    const size_t plot_width = static_cast<size_t>(area.width());
    return point_count > (plot_width * 2);
  }
};

PlotCurve::PlotCurve(std::unique_ptr<PlotSeriesData> data) : impl_(std::make_unique<Impl>()) {
  assert(data != nullptr && "Data cannot be null");
  impl_->data = std::move(data);
  impl_->style = createCurveStyle(CurveStyleType::Lines);
}

PlotCurve::~PlotCurve() = default;

PlotCurve::PlotCurve(PlotCurve&&) noexcept = default;
PlotCurve& PlotCurve::operator=(PlotCurve&&) noexcept = default;

void PlotCurve::setStyle(CurveStyleType type) {
  if (impl_->style_type != type) {
    impl_->style_type = type;
    impl_->style = createCurveStyle(type);
  }
}

CurveStyleType PlotCurve::style() const {
  return impl_->style_type;
}

void PlotCurve::setColor(const Color& color) {
  impl_->attrs.r = color.r;
  impl_->attrs.g = color.g;
  impl_->attrs.b = color.b;
  impl_->attrs.alpha = color.a;
}

void PlotCurve::setColor(float r, float g, float b) {
  impl_->attrs.r = r;
  impl_->attrs.g = g;
  impl_->attrs.b = b;
}

void PlotCurve::setColor(float r, float g, float b, float a) {
  impl_->attrs.r = r;
  impl_->attrs.g = g;
  impl_->attrs.b = b;
  impl_->attrs.alpha = a;
}

Color PlotCurve::color() const {
  return Color::rgba(impl_->attrs.r, impl_->attrs.g, impl_->attrs.b, impl_->attrs.alpha);
}

void PlotCurve::setLineWidth(float width) {
  impl_->attrs.line_width = width;
}

void PlotCurve::setMarkerSize(float size) {
  impl_->attrs.marker_size = size;
}

void PlotCurve::setMarkerShape(MarkerShape shape) {
  impl_->attrs.marker_shape = shape;
}

void PlotCurve::setVisible(bool visible) {
  impl_->attrs.visible = visible;
}

bool PlotCurve::isVisible() const {
  return impl_->attrs.visible;
}

void PlotCurve::setBaseline(double baseline) {
  impl_->attrs.baseline = baseline;
}

const PlotSeriesData& PlotCurve::data() const {
  return *impl_->data;
}

void PlotCurve::render(const PlotArea& area, LineRenderer& line_renderer,
                       MarkerRenderer& marker_renderer) {
  if (!impl_->attrs.visible || impl_->data->size() == 0) {
    return;
  }

  // Determine if we should use decimation
  DecimatedSeries* decimated_ptr = nullptr;
  if (impl_->shouldDecimate(area)) {
    impl_->ensureDecimated();
    decimated_ptr = impl_->decimated.get();
  }

  // Delegate to style
  impl_->style->render(*impl_->data, decimated_ptr, area, line_renderer, marker_renderer,
                       impl_->attrs);
}

void PlotCurve::invalidate() {
  impl_->decimated_dirty = true;
}

}  // namespace splot
