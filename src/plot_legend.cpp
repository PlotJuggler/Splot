/**
 * @file plot_legend.cpp
 * @brief PlotLegend implementation
 */

#include "splot/plot_legend.h"

#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/text_renderer.h"

#include <algorithm>

namespace splot {

struct PlotLegend::Impl {
    std::vector<std::shared_ptr<LegendItem>> items;
    LegendPosition position = LegendPosition::TopRight;
    LegendStyle style;
    bool visible = true;

    // Floating position (pixel coordinates)
    float floating_x = 100.0F;
    float floating_y = 100.0F;

    // Drag state
    bool dragging = false;
    float drag_offset_x = 0.0F;
    float drag_offset_y = 0.0F;

    // Cached layout (computed during render)
    float legend_x = 0.0F;
    float legend_y = 0.0F;
    float legend_width = 0.0F;
    float legend_height = 0.0F;
    std::vector<float> item_y_positions;  // Y position of each item

    /**
     * @brief Compute legend dimensions and position
     */
    void computeLayout(TextRenderer& text, const PlotArea& area,
                       int canvas_width, int canvas_height) {
        if (items.empty()) {
            legend_width = 0;
            legend_height = 0;
            return;
        }

        // Compute max text width
        float max_text_width = 0.0F;
        for (const auto& item : items) {
            if (item->isVisible()) {
                float w = text.textWidth(item->name().c_str(), style.font_size);
                max_text_width = std::max(max_text_width, w);
            }
        }

        // Count visible items
        size_t visible_count = 0;
        for (const auto& item : items) {
            if (item->isVisible()) {
                visible_count++;
            }
        }

        if (visible_count == 0) {
            legend_width = 0;
            legend_height = 0;
            return;
        }

        // Legend dimensions
        legend_width = style.padding * 2 + style.swatch_size + style.swatch_spacing + max_text_width;
        legend_height = style.padding * 2 +
                        static_cast<float>(visible_count) * style.font_size +
                        static_cast<float>(visible_count - 1) * style.item_spacing;

        // Position based on mode
        const float margin = 10.0F;  // Distance from edges
        float plot_left = static_cast<float>(area.left());
        float plot_right = static_cast<float>(area.right());
        float plot_top = static_cast<float>(area.top());
        float plot_bottom = static_cast<float>(area.bottom());

        switch (position) {
            case LegendPosition::TopLeft:
                legend_x = plot_left + margin;
                legend_y = plot_top + margin;
                break;
            case LegendPosition::TopRight:
                legend_x = plot_right - legend_width - margin;
                legend_y = plot_top + margin;
                break;
            case LegendPosition::BottomLeft:
                legend_x = plot_left + margin;
                legend_y = plot_bottom - legend_height - margin;
                break;
            case LegendPosition::BottomRight:
                legend_x = plot_right - legend_width - margin;
                legend_y = plot_bottom - legend_height - margin;
                break;
            case LegendPosition::Floating:
                legend_x = floating_x;
                legend_y = floating_y;
                // Clamp to canvas bounds
                legend_x = std::max(0.0F, std::min(legend_x, static_cast<float>(canvas_width) - legend_width));
                legend_y = std::max(0.0F, std::min(legend_y, static_cast<float>(canvas_height) - legend_height));
                break;
        }

        // Compute item Y positions
        item_y_positions.clear();
        float y = legend_y + style.padding;
        for (const auto& item : items) {
            if (item->isVisible()) {
                item_y_positions.push_back(y);
                y += style.font_size + style.item_spacing;
            } else {
                item_y_positions.push_back(-1.0F);  // Not visible
            }
        }
    }

    /**
     * @brief Check if point is inside legend bounds
     */
    bool containsPoint(float x, float y) const {
        return x >= legend_x && x <= legend_x + legend_width &&
               y >= legend_y && y <= legend_y + legend_height;
    }

    /**
     * @brief Find item index at point, or -1 if none
     */
    int itemIndexAt(float x, float y) const {
        if (!containsPoint(x, y)) {
            return -1;
        }

        for (size_t i = 0; i < items.size(); i++) {
            if (!items[i]->isVisible()) {
                continue;
            }
            float item_y = item_y_positions[i];
            if (item_y < 0) {
                continue;
            }
            if (y >= item_y && y < item_y + style.font_size) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
};

PlotLegend::PlotLegend() : impl_(std::make_unique<Impl>()) {}

PlotLegend::~PlotLegend() = default;

PlotLegend::PlotLegend(PlotLegend&&) noexcept = default;
PlotLegend& PlotLegend::operator=(PlotLegend&&) noexcept = default;

std::shared_ptr<LegendItem> PlotLegend::addItem(const std::string& name, const Color& color) {
    auto item = std::make_shared<LegendItem>(name, color);
    impl_->items.push_back(item);
    return item;
}

void PlotLegend::removeItem(const std::shared_ptr<LegendItem>& item) {
    auto it = std::find(impl_->items.begin(), impl_->items.end(), item);
    if (it != impl_->items.end()) {
        impl_->items.erase(it);
    }
}

void PlotLegend::clear() {
    impl_->items.clear();
}

size_t PlotLegend::itemCount() const {
    return impl_->items.size();
}

std::shared_ptr<LegendItem> PlotLegend::item(size_t index) const {
    if (index < impl_->items.size()) {
        return impl_->items[index];
    }
    return nullptr;
}

void PlotLegend::setPosition(LegendPosition pos) {
    impl_->position = pos;
}

LegendPosition PlotLegend::position() const {
    return impl_->position;
}

void PlotLegend::setFloatingPosition(float x, float y) {
    impl_->floating_x = x;
    impl_->floating_y = y;
}

float PlotLegend::floatingX() const {
    return impl_->floating_x;
}

float PlotLegend::floatingY() const {
    return impl_->floating_y;
}

void PlotLegend::setStyle(const LegendStyle& style) {
    impl_->style = style;
}

LegendStyle PlotLegend::style() const {
    return impl_->style;
}

void PlotLegend::setVisible(bool visible) {
    impl_->visible = visible;
}

bool PlotLegend::isVisible() const {
    return impl_->visible;
}

void PlotLegend::render(LineRenderer& lines,
                        MarkerRenderer& /*markers*/,
                        TextRenderer& text,
                        const PlotArea& area,
                        int canvas_width, int canvas_height) {
    if (!impl_->visible || impl_->items.empty()) {
        return;
    }

    // Compute layout
    impl_->computeLayout(text, area, canvas_width, canvas_height);

    if (impl_->legend_width <= 0 || impl_->legend_height <= 0) {
        return;
    }

    // Convert pixel coords to NDC for LineRenderer
    auto toNdcX = [canvas_width](float px) {
        return (px / static_cast<float>(canvas_width)) * 2.0F - 1.0F;
    };
    auto toNdcY = [canvas_height](float py) {
        return 1.0F - (py / static_cast<float>(canvas_height)) * 2.0F;
    };

    const auto& s = impl_->style;
    float x = impl_->legend_x;
    float y = impl_->legend_y;
    float w = impl_->legend_width;
    float h = impl_->legend_height;

    // Draw background (filled rectangle as two triangles via line renderer is complex,
    // so we draw a border only for now - background would need MarkerRenderer quad or
    // a dedicated quad renderer)
    // TODO: Add proper background fill

    // Draw border
    float bw = s.border_width;
    const Color& bc = s.border;

    // Top edge
    lines.addSegment(toNdcX(x), toNdcY(y), toNdcX(x + w), toNdcY(y),
                     bc.r, bc.g, bc.b, bc.a, bw);
    // Bottom edge
    lines.addSegment(toNdcX(x), toNdcY(y + h), toNdcX(x + w), toNdcY(y + h),
                     bc.r, bc.g, bc.b, bc.a, bw);
    // Left edge
    lines.addSegment(toNdcX(x), toNdcY(y), toNdcX(x), toNdcY(y + h),
                     bc.r, bc.g, bc.b, bc.a, bw);
    // Right edge
    lines.addSegment(toNdcX(x + w), toNdcY(y), toNdcX(x + w), toNdcY(y + h),
                     bc.r, bc.g, bc.b, bc.a, bw);

    // Draw items
    for (size_t i = 0; i < impl_->items.size(); i++) {
        const auto& item = impl_->items[i];
        if (!item->isVisible()) {
            continue;
        }

        float item_y = impl_->item_y_positions[i];
        if (item_y < 0) {
            continue;
        }

        // Color swatch (filled square)
        float swatch_x = x + s.padding;
        float swatch_y = item_y + (s.font_size - s.swatch_size) / 2.0F;
        const Color& sc = item->color();

        // Draw swatch as a filled rectangle (4 lines forming a box with thick lines)
        // For a proper fill, we'd need triangles. Using a thick center line as approximation.
        float swatch_center_y = swatch_y + s.swatch_size / 2.0F;
        lines.addSegment(toNdcX(swatch_x), toNdcY(swatch_center_y),
                         toNdcX(swatch_x + s.swatch_size), toNdcY(swatch_center_y),
                         sc.r, sc.g, sc.b, sc.a, s.swatch_size);

        // Draw text
        float text_x = swatch_x + s.swatch_size + s.swatch_spacing;
        float text_y = item_y;
        const Color& tc = item->textColor();

        text.drawText(item->name().c_str(), text_x, text_y, s.font_size,
                      tc.toUint32(), TextAlign::LEFT, TextBaseline::TOP);
    }
}

bool PlotLegend::onMouseButton(const MouseButtonEvent& event) {
    if (!impl_->visible) {
        return false;
    }

    float x = static_cast<float>(event.x);
    float y = static_cast<float>(event.y);

    if (event.pressed && event.button == 0) {  // Left click
        // Check if clicking on an item
        int idx = impl_->itemIndexAt(x, y);
        if (idx >= 0) {
            impl_->items[static_cast<size_t>(idx)]->invokeClicked();
            return true;
        }

        // Start drag in floating mode
        if (impl_->position == LegendPosition::Floating && impl_->containsPoint(x, y)) {
            impl_->dragging = true;
            impl_->drag_offset_x = x - impl_->legend_x;
            impl_->drag_offset_y = y - impl_->legend_y;
            return true;
        }
    } else if (!event.pressed && event.button == 0) {  // Left release
        if (impl_->dragging) {
            impl_->dragging = false;
            return true;
        }
    }

    return false;
}

bool PlotLegend::onMouseMove(const MouseMoveEvent& event) {
    if (!impl_->visible) {
        return false;
    }

    if (impl_->dragging) {
        impl_->floating_x = static_cast<float>(event.x) - impl_->drag_offset_x;
        impl_->floating_y = static_cast<float>(event.y) - impl_->drag_offset_y;
        return true;
    }

    return false;
}

bool PlotLegend::onScroll(const ScrollEvent& event) {
    if (!impl_->visible) {
        return false;
    }

    float x = static_cast<float>(event.x);
    float y = static_cast<float>(event.y);

    // Only handle scroll when mouse is over the legend
    if (!impl_->containsPoint(x, y)) {
        return false;
    }

    // Adjust font size based on scroll direction
    const float step = 1.0F;
    const float min_size = 8.0F;
    const float max_size = 32.0F;

    float new_size = impl_->style.font_size;
    if (event.dy > 0) {
        new_size += step;
    } else if (event.dy < 0) {
        new_size -= step;
    }

    // Clamp to reasonable range
    new_size = std::max(min_size, std::min(max_size, new_size));
    impl_->style.font_size = new_size;

    return true;  // Consume event to prevent plot zoom
}

std::shared_ptr<LegendItem> PlotLegend::itemAt(float x, float y) const {
    int idx = impl_->itemIndexAt(x, y);
    if (idx >= 0) {
        return impl_->items[static_cast<size_t>(idx)];
    }
    return nullptr;
}

}  // namespace splot
