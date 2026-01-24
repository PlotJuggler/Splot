/**
 * @file plot_curve_base.cpp
 * @brief PlotCurveBase implementation
 */

#include "splot/plot_curve_base.h"

#include "splot/curve_attributes.h"
#include "splot/curve_style.h"
#include "splot/line_renderer.h"
#include "splot/m4_decimation.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_series_data.h"

#include <vector>

namespace splot {

struct PlotCurveBase::Impl {
  PlotSeriesData* data_source = nullptr;  // non-owning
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

  Impl() : style(createCurveStyle(CurveStyleType::Lines)) {
  }

  void ensureCache() {
    if (data_source == nullptr) {
      return;
    }

    if (!cache_dirty) {
      // Detect external data mutations via version counter
      if (data_source->version() != cache_version) {
        cache_dirty = true;
      }
    }

    if (!cache_dirty) {
      return;
    }

    const size_t count = data_source->size();
    x_cache.resize(count);
    y_cache.resize(count);

    for (size_t i = 0; i < count; ++i) {
      const Point2D pt = data_source->sample(i);
      x_cache[i] = static_cast<float>(pt.x);
      y_cache[i] = static_cast<float>(pt.y);
    }

    cache_version = data_source->version();
    cache_dirty = false;
  }

  bool shouldDecimate(const PlotArea& area) const {
    if (!decimation_enabled || data_source == nullptr) {
      return false;
    }
    if (!data_source->isXMonotonic()) {
      return false;
    }
    const size_t point_count = data_source->size();
    const int plot_width = area.width();
    if (plot_width <= 0) {
      return false;
    }
    return point_count > (static_cast<size_t>(plot_width) * 2);
  }
};

PlotCurveBase::PlotCurveBase() : impl_(std::make_unique<Impl>()) {
}

PlotCurveBase::~PlotCurveBase() = default;

PlotCurveBase::PlotCurveBase(PlotCurveBase&&) noexcept = default;
PlotCurveBase& PlotCurveBase::operator=(PlotCurveBase&&) noexcept = default;

void PlotCurveBase::setStyle(CurveStyleType type) {
  if (impl_->style_type != type) {
    impl_->style_type = type;
    impl_->style = createCurveStyle(type);
  }
}

CurveStyleType PlotCurveBase::style() const {
  return impl_->style_type;
}

void PlotCurveBase::setColor(const Color& color) {
  impl_->attrs.color = color;
}

void PlotCurveBase::setColor(float r, float g, float b) {
  impl_->attrs.color = Color::rgb(r, g, b);
}

void PlotCurveBase::setColor(float r, float g, float b, float a) {
  impl_->attrs.color = Color::rgba(r, g, b, a);
}

Color PlotCurveBase::color() const {
  return impl_->attrs.color;
}

void PlotCurveBase::setLineWidth(float width) {
  impl_->attrs.line_width = width;
}

void PlotCurveBase::setMarkerSize(float size) {
  impl_->attrs.marker_size = size;
}

void PlotCurveBase::setMarkerShape(MarkerShape shape) {
  impl_->attrs.marker_shape = shape;
}

void PlotCurveBase::setVisible(bool visible) {
  impl_->attrs.visible = visible;
}

bool PlotCurveBase::isVisible() const {
  return impl_->attrs.visible;
}

void PlotCurveBase::setDecimationEnabled(bool enabled) {
  impl_->decimation_enabled = enabled;
}

bool PlotCurveBase::isDecimationEnabled() const {
  return impl_->decimation_enabled;
}

void PlotCurveBase::setBaseline(double baseline) {
  impl_->attrs.baseline = baseline;
}

const PlotSeriesData* PlotCurveBase::seriesData() const {
  return impl_->data_source;
}

bool PlotCurveBase::hasData() const {
  return impl_->data_source != nullptr && impl_->data_source->size() > 0;
}

RectF PlotCurveBase::bounds() const {
  if (!hasData()) {
    return {};
  }
  return impl_->data_source->bounds();
}

void PlotCurveBase::render(const PlotArea& area, LineRenderer& line_renderer,
                           MarkerRenderer& marker_renderer) {
  if (!impl_->attrs.visible || !hasData()) {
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

  impl_->style->render(*impl_->data_source, m4_ptr, area, line_renderer, marker_renderer,
                       impl_->attrs);
}

void PlotCurveBase::invalidate() {
  impl_->cache_dirty = true;
}

void PlotCurveBase::setDataSource(PlotSeriesData* src) {
  impl_->data_source = src;
  impl_->cache_dirty = true;
}

}  // namespace splot
