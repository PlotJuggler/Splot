/**
 * @file plot_axis.cpp
 * @brief PlotAxis rendering implementation
 */

#include "splot/plot_axis.h"
#include "splot/line_renderer.h"
#include "splot/plot_area.h"
#include "splot/text_renderer.h"

namespace splot {

struct PlotAxis::Impl {
  AxisPosition position = AxisPosition::BOTTOM;
  ScaleMap* scale_map = nullptr;
  ScaleEngine engine;
  std::unique_ptr<TickLabelFormatter> formatter;
  bool visible = true;
  int major_tick_count = 5;

  // Configurable colors (RGBA format: 0xRRGGBBAA)
  uint32_t axis_color = 0x000000FFU;   // Black
  uint32_t label_color = 0x000000FFU;  // Black

  // Styling constants
  static constexpr float AXIS_LINE_WIDTH = 1.0F;
  static constexpr float MAJOR_TICK_LENGTH = 10.0F;
  static constexpr float MINOR_TICK_LENGTH = 5.0F;
  static constexpr float LABEL_OFFSET = 6.0F;
  static constexpr float FONT_SIZE = 16.0F;
};

PlotAxis::PlotAxis(AxisPosition position, ScaleMap* scale_map) : impl_(std::make_unique<Impl>()) {
  impl_->position = position;
  impl_->scale_map = scale_map;
  impl_->formatter = std::make_unique<NumericFormatter>();
}

PlotAxis::~PlotAxis() = default;
PlotAxis::PlotAxis(PlotAxis&&) noexcept = default;
PlotAxis& PlotAxis::operator=(PlotAxis&&) noexcept = default;

void PlotAxis::setVisible(bool visible) {
  impl_->visible = visible;
}

bool PlotAxis::isVisible() const {
  return impl_->visible;
}

void PlotAxis::setFormatter(std::unique_ptr<TickLabelFormatter> formatter) {
  impl_->formatter = std::move(formatter);
}

void PlotAxis::setMajorTickCount(int count) {
  impl_->major_tick_count = count;
}

void PlotAxis::setAxisColor(uint32_t color) {
  impl_->axis_color = color;
}

uint32_t PlotAxis::axisColor() const {
  return impl_->axis_color;
}

void PlotAxis::setLabelColor(uint32_t color) {
  impl_->label_color = color;
}

uint32_t PlotAxis::labelColor() const {
  return impl_->label_color;
}

AxisPosition PlotAxis::position() const {
  return impl_->position;
}

void PlotAxis::render(LineRenderer& line_renderer, TextRenderer& text_renderer,
                      const PlotArea& area, int canvas_width, int canvas_height) {
  if (!impl_->visible || impl_->scale_map == nullptr) {
    return;
  }

  // Calculate dynamic tick count based on axis pixel length
  // Heuristic: ~1 major tick per 80 pixels for horizontal, 60 pixels for vertical
  bool is_horizontal =
      (impl_->position == AxisPosition::TOP || impl_->position == AxisPosition::BOTTOM);

  float axis_length_px = 0.0F;
  float pixels_per_tick = 80.0F;
  if (is_horizontal) {
    axis_length_px = static_cast<float>(area.right() - area.left());
    pixels_per_tick = 80.0F;
  } else {
    axis_length_px = static_cast<float>(area.bottom() - area.top());
    pixels_per_tick = 60.0F;
  }

  int dynamic_tick_count = static_cast<int>(axis_length_px / pixels_per_tick);
  dynamic_tick_count = std::max(2, std::min(dynamic_tick_count, 15));  // Clamp to reasonable range

  // Calculate ticks
  TickResult ticks = impl_->engine.calculate(impl_->scale_map->dataMin(),
                                             impl_->scale_map->dataMax(), dynamic_tick_count);

  // Get plot area bounds in pixels
  auto left = static_cast<float>(area.left());
  auto right = static_cast<float>(area.right());
  auto top_bound = static_cast<float>(area.top());
  auto bottom_bound = static_cast<float>(area.bottom());

  // Pixel to NDC conversion lambdas
  auto px_to_ndc_x = [canvas_width](float px) {
    return (px / static_cast<float>(canvas_width)) * 2.0F - 1.0F;
  };
  auto px_to_ndc_y = [canvas_height](float py) {
    return 1.0F - (py / static_cast<float>(canvas_height)) * 2.0F;
  };

  // Extract color components from axis color (RGBA format)
  constexpr float COLOR_SCALE = 1.0F / 255.0F;
  float r_color = static_cast<float>((impl_->axis_color >> 24U) & 0xFFU) * COLOR_SCALE;
  float g_color = static_cast<float>((impl_->axis_color >> 16U) & 0xFFU) * COLOR_SCALE;
  float b_color = static_cast<float>((impl_->axis_color >> 8U) & 0xFFU) * COLOR_SCALE;
  float a_color = static_cast<float>(impl_->axis_color & 0xFFU) * COLOR_SCALE;

  if (is_horizontal) {
    // Bottom or Top axis
    float axis_y = (impl_->position == AxisPosition::BOTTOM) ? bottom_bound : top_bound;
    float tick_dir = (impl_->position == AxisPosition::BOTTOM) ? 1.0F : -1.0F;

    // Axis line
    line_renderer.addSegment(px_to_ndc_x(left), px_to_ndc_y(axis_y), px_to_ndc_x(right),
                             px_to_ndc_y(axis_y), r_color, g_color, b_color, a_color,
                             Impl::AXIS_LINE_WIDTH);

    // Major ticks and labels
    for (double tick : ticks.major_ticks) {
      auto px = static_cast<float>(impl_->scale_map->transform(tick));
      if (px < left || px > right) {
        continue;
      }

      // Tick mark
      line_renderer.addSegment(px_to_ndc_x(px), px_to_ndc_y(axis_y), px_to_ndc_x(px),
                               px_to_ndc_y(axis_y + tick_dir * Impl::MAJOR_TICK_LENGTH), r_color,
                               g_color, b_color, a_color, Impl::AXIS_LINE_WIDTH);

      // Label
      std::string label = impl_->formatter->format(tick);
      float label_y = axis_y + tick_dir * (Impl::MAJOR_TICK_LENGTH + Impl::LABEL_OFFSET);
      TextBaseline baseline =
          (impl_->position == AxisPosition::BOTTOM) ? TextBaseline::TOP : TextBaseline::BOTTOM;
      text_renderer.drawText(label.c_str(), px, label_y, Impl::FONT_SIZE, impl_->label_color,
                             TextAlign::CENTER, baseline);
    }

    // Minor ticks
    for (double tick : ticks.minor_ticks) {
      auto px = static_cast<float>(impl_->scale_map->transform(tick));
      if (px < left || px > right) {
        continue;
      }

      line_renderer.addSegment(px_to_ndc_x(px), px_to_ndc_y(axis_y), px_to_ndc_x(px),
                               px_to_ndc_y(axis_y + tick_dir * Impl::MINOR_TICK_LENGTH), r_color,
                               g_color, b_color, a_color, Impl::AXIS_LINE_WIDTH);
    }
  } else {
    // Left or Right axis
    float axis_x = (impl_->position == AxisPosition::LEFT) ? left : right;
    float tick_dir = (impl_->position == AxisPosition::LEFT) ? -1.0F : 1.0F;

    // Axis line
    line_renderer.addSegment(px_to_ndc_x(axis_x), px_to_ndc_y(top_bound), px_to_ndc_x(axis_x),
                             px_to_ndc_y(bottom_bound), r_color, g_color, b_color, a_color,
                             Impl::AXIS_LINE_WIDTH);

    // Major ticks and labels
    for (double tick : ticks.major_ticks) {
      auto py = static_cast<float>(impl_->scale_map->transform(tick));
      if (py < top_bound || py > bottom_bound) {
        continue;
      }

      // Tick mark
      line_renderer.addSegment(px_to_ndc_x(axis_x), px_to_ndc_y(py),
                               px_to_ndc_x(axis_x + tick_dir * Impl::MAJOR_TICK_LENGTH),
                               px_to_ndc_y(py), r_color, g_color, b_color, a_color,
                               Impl::AXIS_LINE_WIDTH);

      // Label
      std::string label = impl_->formatter->format(tick);
      float label_x = axis_x + tick_dir * (Impl::MAJOR_TICK_LENGTH + Impl::LABEL_OFFSET);
      TextAlign align =
          (impl_->position == AxisPosition::LEFT) ? TextAlign::RIGHT : TextAlign::LEFT;
      text_renderer.drawText(label.c_str(), label_x, py, Impl::FONT_SIZE, impl_->label_color, align,
                             TextBaseline::MIDDLE);
    }

    // Minor ticks
    for (double tick : ticks.minor_ticks) {
      auto py = static_cast<float>(impl_->scale_map->transform(tick));
      if (py < top_bound || py > bottom_bound) {
        continue;
      }

      line_renderer.addSegment(px_to_ndc_x(axis_x), px_to_ndc_y(py),
                               px_to_ndc_x(axis_x + tick_dir * Impl::MINOR_TICK_LENGTH),
                               px_to_ndc_y(py), r_color, g_color, b_color, a_color,
                               Impl::AXIS_LINE_WIDTH);
    }
  }
}

}  // namespace splot
