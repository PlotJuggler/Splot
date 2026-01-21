/**
 * @file plot_grid.cpp
 * @brief Implementation of PlotGrid
 */

#include "splot/plot_grid.h"

#include "splot/line_renderer.h"
#include "splot/plot_area.h"
#include "splot/scale_engine.h"
#include "splot/scale_map.h"

#include <algorithm>
#include <cmath>

namespace splot {

struct PlotGrid::Impl {
  ScaleMap* x_scale_map = nullptr;
  ScaleMap* y_scale_map = nullptr;
  ScaleEngine engine;

  bool enabled = true;
  bool x_grid_enabled = true;
  bool y_grid_enabled = true;

  GridConfig major_config;
  GridConfig minor_config;

  // Dash pattern constants
  static constexpr float DASH_LENGTH = 6.0F;
  static constexpr float DASH_GAP = 4.0F;
  static constexpr float DOT_LENGTH = 2.0F;
  static constexpr float DOT_GAP = 3.0F;

  Impl() {
    // Default major grid: light gray, solid
    major_config.enabled = true;
    major_config.style = GridLineStyle::SOLID;
    major_config.line_width = 1.0F;
    major_config.color = 0xCCCCCCFF;
    major_config.alpha = 0.5F;

    // Default minor grid: disabled
    minor_config.enabled = false;
    minor_config.style = GridLineStyle::DOTTED;
    minor_config.line_width = 1.0F;
    minor_config.color = 0xDDDDDDFF;
    minor_config.alpha = 0.3F;
  }

  void extractColor(uint32_t color, float alpha_mult, float& r, float& g, float& b,
                    float& a) const {
    constexpr float SCALE = 1.0F / 255.0F;
    r = static_cast<float>((color >> 24U) & 0xFFU) * SCALE;
    g = static_cast<float>((color >> 16U) & 0xFFU) * SCALE;
    b = static_cast<float>((color >> 8U) & 0xFFU) * SCALE;
    a = static_cast<float>(color & 0xFFU) * SCALE * alpha_mult;
  }

  void addDashedLine(LineRenderer& lr, float x0, float y0, float x1, float y1, float r, float g,
                     float b, float a, float width, float dash_len, float gap_len) const {
    // Calculate line direction and length
    float dx = x1 - x0;
    float dy = y1 - y0;
    float length = std::sqrt(dx * dx + dy * dy);

    if (length < 1e-6F) {
      return;
    }

    // Normalize direction
    float nx = dx / length;
    float ny = dy / length;

    float pattern_len = dash_len + gap_len;
    float pos = 0.0F;

    while (pos < length) {
      float dash_start = pos;
      float dash_end = std::min(pos + dash_len, length);

      float sx = x0 + nx * dash_start;
      float sy = y0 + ny * dash_start;
      float ex = x0 + nx * dash_end;
      float ey = y0 + ny * dash_end;

      lr.addSegment(sx, sy, ex, ey, r, g, b, a, width);
      pos += pattern_len;
    }
  }

  void addGridLine(LineRenderer& lr, float x0, float y0, float x1, float y1,
                   const GridConfig& config) const {
    float r_color = 0.0F;
    float g_color = 0.0F;
    float b_color = 0.0F;
    float a_color = 0.0F;
    extractColor(config.color, config.alpha, r_color, g_color, b_color, a_color);

    switch (config.style) {
      case GridLineStyle::SOLID:
        lr.addSegment(x0, y0, x1, y1, r_color, g_color, b_color, a_color, config.line_width);
        break;
      case GridLineStyle::DASHED:
        addDashedLine(lr, x0, y0, x1, y1, r_color, g_color, b_color, a_color, config.line_width,
                      DASH_LENGTH, DASH_GAP);
        break;
      case GridLineStyle::DOTTED:
        addDashedLine(lr, x0, y0, x1, y1, r_color, g_color, b_color, a_color, config.line_width,
                      DOT_LENGTH, DOT_GAP);
        break;
    }
  }
};

PlotGrid::PlotGrid(ScaleMap* x_scale_map, ScaleMap* y_scale_map) : impl_(std::make_unique<Impl>()) {
  impl_->x_scale_map = x_scale_map;
  impl_->y_scale_map = y_scale_map;
}

PlotGrid::~PlotGrid() = default;

PlotGrid::PlotGrid(PlotGrid&&) noexcept = default;
PlotGrid& PlotGrid::operator=(PlotGrid&&) noexcept = default;

void PlotGrid::render(LineRenderer& line_renderer, const PlotArea& area, int canvas_width,
                      int canvas_height) {
  if (!impl_->enabled) {
    return;
  }

  if (impl_->x_scale_map == nullptr || impl_->y_scale_map == nullptr) {
    return;
  }

  // Get plot area bounds in pixels
  auto left = static_cast<float>(area.left());
  auto right = static_cast<float>(area.right());
  auto top = static_cast<float>(area.top());
  auto bottom = static_cast<float>(area.bottom());

  // Pixel to NDC conversion
  auto px_to_ndc_x = [canvas_width](float px) {
    return (px / static_cast<float>(canvas_width)) * 2.0F - 1.0F;
  };
  auto px_to_ndc_y = [canvas_height](float py) {
    return 1.0F - (py / static_cast<float>(canvas_height)) * 2.0F;
  };

  // Calculate dynamic tick count based on axis pixel length
  float x_length = right - left;
  float y_length = bottom - top;

  int x_tick_count = static_cast<int>(x_length / 80.0F);
  int y_tick_count = static_cast<int>(y_length / 60.0F);
  x_tick_count = std::max(2, std::min(x_tick_count, 15));
  y_tick_count = std::max(2, std::min(y_tick_count, 15));

  // Calculate X (vertical) grid lines
  if (impl_->x_grid_enabled) {
    TickResult x_ticks = impl_->engine.calculate(impl_->x_scale_map->dataMin(),
                                                 impl_->x_scale_map->dataMax(), x_tick_count);

    // Minor grid lines first (behind major)
    if (impl_->minor_config.enabled) {
      for (double tick : x_ticks.minor_ticks) {
        auto px = static_cast<float>(impl_->x_scale_map->transform(tick));
        if (px >= left && px <= right) {
          float ndc_x = px_to_ndc_x(px);
          float ndc_top = px_to_ndc_y(top);
          float ndc_bottom = px_to_ndc_y(bottom);
          impl_->addGridLine(line_renderer, ndc_x, ndc_top, ndc_x, ndc_bottom, impl_->minor_config);
        }
      }
    }

    // Major grid lines
    if (impl_->major_config.enabled) {
      for (double tick : x_ticks.major_ticks) {
        auto px = static_cast<float>(impl_->x_scale_map->transform(tick));
        if (px >= left && px <= right) {
          float ndc_x = px_to_ndc_x(px);
          float ndc_top = px_to_ndc_y(top);
          float ndc_bottom = px_to_ndc_y(bottom);
          impl_->addGridLine(line_renderer, ndc_x, ndc_top, ndc_x, ndc_bottom, impl_->major_config);
        }
      }
    }
  }

  // Calculate Y (horizontal) grid lines
  if (impl_->y_grid_enabled) {
    TickResult y_ticks = impl_->engine.calculate(impl_->y_scale_map->dataMin(),
                                                 impl_->y_scale_map->dataMax(), y_tick_count);

    // Minor grid lines first
    if (impl_->minor_config.enabled) {
      for (double tick : y_ticks.minor_ticks) {
        auto py = static_cast<float>(impl_->y_scale_map->transform(tick));
        if (py >= top && py <= bottom) {
          float ndc_y = px_to_ndc_y(py);
          float ndc_left = px_to_ndc_x(left);
          float ndc_right = px_to_ndc_x(right);
          impl_->addGridLine(line_renderer, ndc_left, ndc_y, ndc_right, ndc_y, impl_->minor_config);
        }
      }
    }

    // Major grid lines
    if (impl_->major_config.enabled) {
      for (double tick : y_ticks.major_ticks) {
        auto py = static_cast<float>(impl_->y_scale_map->transform(tick));
        if (py >= top && py <= bottom) {
          float ndc_y = px_to_ndc_y(py);
          float ndc_left = px_to_ndc_x(left);
          float ndc_right = px_to_ndc_x(right);
          impl_->addGridLine(line_renderer, ndc_left, ndc_y, ndc_right, ndc_y, impl_->major_config);
        }
      }
    }
  }
}

void PlotGrid::setEnabled(bool enabled) {
  impl_->enabled = enabled;
}

bool PlotGrid::isEnabled() const {
  return impl_->enabled;
}

void PlotGrid::setMajorGridConfig(const GridConfig& config) {
  impl_->major_config = config;
}

const GridConfig& PlotGrid::majorGridConfig() const {
  return impl_->major_config;
}

void PlotGrid::setMinorGridConfig(const GridConfig& config) {
  impl_->minor_config = config;
}

const GridConfig& PlotGrid::minorGridConfig() const {
  return impl_->minor_config;
}

void PlotGrid::setXGridEnabled(bool enabled) {
  impl_->x_grid_enabled = enabled;
}

bool PlotGrid::isXGridEnabled() const {
  return impl_->x_grid_enabled;
}

void PlotGrid::setYGridEnabled(bool enabled) {
  impl_->y_grid_enabled = enabled;
}

bool PlotGrid::isYGridEnabled() const {
  return impl_->y_grid_enabled;
}

}  // namespace splot
