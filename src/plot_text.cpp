/**
 * @file plot_text.cpp
 * @brief PlotText implementation
 */

#include "splot/plot_text.h"

#include "splot/line_renderer.h"
#include "splot/plot_area.h"

namespace splot {

struct PlotText::Impl {
    double data_x = 0.0;
    double data_y = 0.0;
    std::string text_content;

    // Text appearance
    Color text_color = Color::black();
    float font_size = 14.0F;
    TextAlign align = TextAlign::LEFT;
    TextBaseline baseline = TextBaseline::TOP;

    // Background
    bool background_enabled = false;
    Color background_color = Color::rgba(1.0F, 1.0F, 1.0F, 0.9F);
    float padding = 4.0F;

    // Visibility
    bool visible = true;
};

PlotText::PlotText(double x, double y, const std::string& text)
    : impl_(std::make_unique<Impl>()) {
    impl_->data_x = x;
    impl_->data_y = y;
    impl_->text_content = text;
}

PlotText::~PlotText() = default;

PlotText::PlotText(PlotText&&) noexcept = default;
PlotText& PlotText::operator=(PlotText&&) noexcept = default;

void PlotText::setPosition(double x, double y) {
    impl_->data_x = x;
    impl_->data_y = y;
}

double PlotText::x() const {
    return impl_->data_x;
}

double PlotText::y() const {
    return impl_->data_y;
}

void PlotText::setText(const std::string& text) {
    impl_->text_content = text;
}

const std::string& PlotText::text() const {
    return impl_->text_content;
}

void PlotText::setColor(const Color& color) {
    impl_->text_color = color;
}

Color PlotText::color() const {
    return impl_->text_color;
}

void PlotText::setFontSize(float size) {
    impl_->font_size = size;
}

float PlotText::fontSize() const {
    return impl_->font_size;
}

void PlotText::setAlign(TextAlign align) {
    impl_->align = align;
}

TextAlign PlotText::align() const {
    return impl_->align;
}

void PlotText::setBaseline(TextBaseline baseline) {
    impl_->baseline = baseline;
}

TextBaseline PlotText::baseline() const {
    return impl_->baseline;
}

void PlotText::setBackgroundEnabled(bool enabled) {
    impl_->background_enabled = enabled;
}

bool PlotText::isBackgroundEnabled() const {
    return impl_->background_enabled;
}

void PlotText::setBackgroundColor(const Color& color) {
    impl_->background_color = color;
}

Color PlotText::backgroundColor() const {
    return impl_->background_color;
}

void PlotText::setPadding(float padding) {
    impl_->padding = padding;
}

float PlotText::padding() const {
    return impl_->padding;
}

void PlotText::setVisible(bool visible) {
    impl_->visible = visible;
}

bool PlotText::isVisible() const {
    return impl_->visible;
}

void PlotText::render(LineRenderer& lines,
                      TextRenderer& text,
                      const PlotArea& area,
                      int canvas_width, int canvas_height) const {
    if (!impl_->visible || impl_->text_content.empty()) {
        return;
    }

    // Convert data to pixel coordinates
    auto px = static_cast<float>(area.dataToPixelX(impl_->data_x));
    auto py = static_cast<float>(area.dataToPixelY(impl_->data_y));

    // Get plot area bounds
    auto left = static_cast<float>(area.left());
    auto right = static_cast<float>(area.right());
    auto top = static_cast<float>(area.top());
    auto bottom = static_cast<float>(area.bottom());

    // Check if anchor point is within plot area
    if (px < left || px > right || py < top || py > bottom) {
        return;
    }

    // Draw background box if enabled
    if (impl_->background_enabled) {
        // Measure text to compute box dimensions
        float text_width = text.textWidth(impl_->text_content.c_str(), impl_->font_size);
        float text_height = impl_->font_size;
        float pad = impl_->padding;

        // Compute box position based on alignment
        float box_x = px;
        float box_y = py;

        // Horizontal alignment
        switch (impl_->align) {
            case TextAlign::LEFT:
                // Text starts at anchor, box extends right
                break;
            case TextAlign::CENTER:
                box_x -= text_width / 2.0F;
                break;
            case TextAlign::RIGHT:
                box_x -= text_width;
                break;
        }

        // Vertical alignment
        switch (impl_->baseline) {
            case TextBaseline::TOP:
                // Text starts below anchor
                break;
            case TextBaseline::MIDDLE:
                box_y -= text_height / 2.0F;
                break;
            case TextBaseline::BOTTOM:
                box_y -= text_height;
                break;
        }

        // Box coordinates with padding
        float bx0 = box_x - pad;
        float by0 = box_y - pad;
        float bx1 = box_x + text_width + pad;
        float by1 = box_y + text_height + pad;

        // Pixel to NDC conversion
        auto px_to_ndc_x = [canvas_width](float p) {
            return (p / static_cast<float>(canvas_width)) * 2.0F - 1.0F;
        };
        auto px_to_ndc_y = [canvas_height](float p) {
            return 1.0F - (p / static_cast<float>(canvas_height)) * 2.0F;
        };

        // Draw filled rectangle as thick horizontal lines
        // This is a simple approximation - for perfect fill we'd need triangles
        const Color& bg = impl_->background_color;
        float center_y = (by0 + by1) / 2.0F;
        float height = by1 - by0;
        lines.addSegment(px_to_ndc_x(bx0), px_to_ndc_y(center_y),
                         px_to_ndc_x(bx1), px_to_ndc_y(center_y),
                         bg.r, bg.g, bg.b, bg.a, height);
    }

    // Draw text
    text.drawText(impl_->text_content.c_str(), px, py, impl_->font_size,
                  impl_->text_color.toUint32(), impl_->align, impl_->baseline);
}

}  // namespace splot
