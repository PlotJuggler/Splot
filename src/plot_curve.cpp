/**
 * @file plot_curve.cpp
 * @brief PlotCurve implementation
 */

#include "splot/plot_curve.h"

#include "splot/curve_attributes.h"
#include "splot/curve_style.h"
#include "splot/line_renderer.h"
#include "splot/m4_decimation.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_series_data.h"

#include <cassert>
#include <vector>

namespace splot {

struct PlotCurve::Impl {
  std::unique_ptr<PlotSeriesData> data;
  std::unique_ptr<CurveStyle> style;
  CurveAttributes attrs;
  CurveStyleType style_type = CurveStyleType::Lines;

  // Float cache for M4 computation (PlotSeriesData stores doubles in deques)
  std::vector<float> x_cache;
  std::vector<float> y_cache;
  bool cache_dirty = true;
  bool decimation_enabled = true;

  // Cache validity tracking via version counter
  uint64_t cache_version = 0;

  void ensureCache() {
    if (!cache_dirty) {
      // Detect external data mutations via version counter
      if (data->version() != cache_version) {
        cache_dirty = true;
      }
    }

    if (!cache_dirty) {
      return;
    }

    const size_t count = data->size();
    x_cache.resize(count);
    y_cache.resize(count);

    for (size_t i = 0; i < count; ++i) {
      const Point2D pt = data->sample(i);
      x_cache[i] = static_cast<float>(pt.x);
      y_cache[i] = static_cast<float>(pt.y);
    }

    cache_version = data->version();
    cache_dirty = false;
  }

  bool shouldDecimate(const PlotArea& area) const {
    if (!decimation_enabled) {
      return false;
    }
    if (!data->isXMonotonic()) {
      return false;
    }
    const size_t point_count = data->size();
    const int plot_width = area.width();
    if (plot_width <= 0) {
      return false;
    }
    return point_count > (static_cast<size_t>(plot_width) * 2);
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
  impl_->attrs.color = color;
}

void PlotCurve::setColor(float r, float g, float b) {
  impl_->attrs.color = Color::rgb(r, g, b);
}

void PlotCurve::setColor(float r, float g, float b, float a) {
  impl_->attrs.color = Color::rgba(r, g, b, a);
}

Color PlotCurve::color() const {
  return impl_->attrs.color;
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

void PlotCurve::setDecimationEnabled(bool enabled) {
  impl_->decimation_enabled = enabled;
}

bool PlotCurve::isDecimationEnabled() const {
  return impl_->decimation_enabled;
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

  const std::vector<M4Line>* m4_ptr = nullptr;
  std::vector<M4Line> m4_lines;

  if (impl_->shouldDecimate(area)) {
    impl_->ensureCache();

    RangeF x_range(static_cast<float>(area.xScaleMap().dataRange().min),
                   static_cast<float>(area.xScaleMap().dataRange().max));
    const size_t pixel_count =
        static_cast<size_t>(area.width());  // safe: shouldDecimate checked > 0

    m4_lines = computeM4Lines(impl_->x_cache.data(), impl_->y_cache.data(), impl_->x_cache.size(),
                              pixel_count, x_range);

    if (!m4_lines.empty()) {
      m4_ptr = &m4_lines;
    }
  }

  impl_->style->render(*impl_->data, m4_ptr, area, line_renderer, marker_renderer, impl_->attrs);
}

void PlotCurve::invalidate() {
  impl_->cache_dirty = true;
}

}  // namespace splot
