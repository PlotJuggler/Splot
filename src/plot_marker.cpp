/**
 * @file plot_marker.cpp
 * @brief PlotMarker implementation
 */

#include "splot/plot_marker.h"

#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"

#include <algorithm>
#include <cmath>

namespace splot {

struct PlotMarker::Impl {
    MarkerType type = MarkerType::POINT;
    double data_x = 0.0;
    double data_y = 0.0;

    // Point properties
    MarkerShape shape = MarkerShape::Circle;
    float marker_size = 8.0F;

    // Line properties
    LineStyle line_style = LineStyle::SOLID;
    float line_width = 1.0F;

    // Common properties
    Color color = Color::red();
    bool visible = true;
    std::string label;

    // Dash pattern constants (same as PlotGrid)
    static constexpr float DASH_LENGTH = 6.0F;
    static constexpr float DASH_GAP = 4.0F;
    static constexpr float DOT_LENGTH = 2.0F;
    static constexpr float DOT_GAP = 3.0F;

    // Work in pixel space for dashed lines, then convert to NDC
    // px0,py0,px1,py1 are pixel coordinates, canvas_width/height for NDC conversion
    void addDashedLinePixels(LineRenderer& lr, float px0, float py0, float px1, float py1,
                             float dash_len, float gap_len,
                             int canvas_width, int canvas_height) const {
        float dx = px1 - px0;
        float dy = py1 - py0;
        float length = std::sqrt(dx * dx + dy * dy);

        if (length < 1e-6F) {
            return;
        }

        float nx = dx / length;
        float ny = dy / length;

        float pattern_len = dash_len + gap_len;
        float pos = 0.0F;

        // Pixel to NDC conversion lambdas
        auto px_to_ndc_x = [canvas_width](float px) {
            return (px / static_cast<float>(canvas_width)) * 2.0F - 1.0F;
        };
        auto px_to_ndc_y = [canvas_height](float py) {
            return 1.0F - (py / static_cast<float>(canvas_height)) * 2.0F;
        };

        while (pos < length) {
            float dash_start = pos;
            float dash_end = std::min(pos + dash_len, length);

            float sx = px0 + nx * dash_start;
            float sy = py0 + ny * dash_start;
            float ex = px0 + nx * dash_end;
            float ey = py0 + ny * dash_end;

            // Convert pixel coords to NDC for the line renderer
            lr.addSegment(px_to_ndc_x(sx), px_to_ndc_y(sy),
                          px_to_ndc_x(ex), px_to_ndc_y(ey),
                          color.r, color.g, color.b, color.a, line_width);
            pos += pattern_len;
        }
    }

    void addLinePixels(LineRenderer& lr, float px0, float py0, float px1, float py1,
                       int canvas_width, int canvas_height) const {
        // Pixel to NDC conversion lambdas
        auto px_to_ndc_x = [canvas_width](float px) {
            return (px / static_cast<float>(canvas_width)) * 2.0F - 1.0F;
        };
        auto px_to_ndc_y = [canvas_height](float py) {
            return 1.0F - (py / static_cast<float>(canvas_height)) * 2.0F;
        };

        switch (line_style) {
            case LineStyle::SOLID:
                lr.addSegment(px_to_ndc_x(px0), px_to_ndc_y(py0),
                              px_to_ndc_x(px1), px_to_ndc_y(py1),
                              color.r, color.g, color.b, color.a, line_width);
                break;
            case LineStyle::DASHED:
                addDashedLinePixels(lr, px0, py0, px1, py1, DASH_LENGTH, DASH_GAP,
                                    canvas_width, canvas_height);
                break;
            case LineStyle::DOTTED:
                addDashedLinePixels(lr, px0, py0, px1, py1, DOT_LENGTH, DOT_GAP,
                                    canvas_width, canvas_height);
                break;
        }
    }
};

PlotMarker::PlotMarker(MarkerType type, double x, double y)
    : impl_(std::make_unique<Impl>()) {
    impl_->type = type;
    impl_->data_x = x;
    impl_->data_y = y;
}

PlotMarker::~PlotMarker() = default;

PlotMarker::PlotMarker(PlotMarker&&) noexcept = default;
PlotMarker& PlotMarker::operator=(PlotMarker&&) noexcept = default;

MarkerType PlotMarker::type() const {
    return impl_->type;
}

void PlotMarker::setPosition(double x, double y) {
    impl_->data_x = x;
    impl_->data_y = y;
}

double PlotMarker::x() const {
    return impl_->data_x;
}

double PlotMarker::y() const {
    return impl_->data_y;
}

void PlotMarker::setShape(MarkerShape shape) {
    impl_->shape = shape;
}

MarkerShape PlotMarker::shape() const {
    return impl_->shape;
}

void PlotMarker::setSize(float size) {
    impl_->marker_size = size;
}

float PlotMarker::size() const {
    return impl_->marker_size;
}

void PlotMarker::setLineStyle(LineStyle style) {
    impl_->line_style = style;
}

LineStyle PlotMarker::lineStyle() const {
    return impl_->line_style;
}

void PlotMarker::setLineWidth(float width) {
    impl_->line_width = width;
}

float PlotMarker::lineWidth() const {
    return impl_->line_width;
}

void PlotMarker::setColor(const Color& color) {
    impl_->color = color;
}

Color PlotMarker::color() const {
    return impl_->color;
}

void PlotMarker::setVisible(bool visible) {
    impl_->visible = visible;
}

bool PlotMarker::isVisible() const {
    return impl_->visible;
}

void PlotMarker::setLabel(const std::string& label) {
    impl_->label = label;
}

const std::string& PlotMarker::label() const {
    return impl_->label;
}

void PlotMarker::render(LineRenderer& lines,
                        MarkerRenderer& markers,
                        const PlotArea& area,
                        int canvas_width, int canvas_height) const {
    if (!impl_->visible) {
        return;
    }

    // Pixel to NDC conversion
    auto px_to_ndc_x = [canvas_width](float px) {
        return (px / static_cast<float>(canvas_width)) * 2.0F - 1.0F;
    };
    auto px_to_ndc_y = [canvas_height](float py) {
        return 1.0F - (py / static_cast<float>(canvas_height)) * 2.0F;
    };

    // Get plot area bounds in pixels
    auto left = static_cast<float>(area.left());
    auto right = static_cast<float>(area.right());
    auto top = static_cast<float>(area.top());
    auto bottom = static_cast<float>(area.bottom());

    switch (impl_->type) {
        case MarkerType::POINT: {
            // Convert data to pixel coordinates
            auto px = static_cast<float>(area.dataToPixelX(impl_->data_x));
            auto py = static_cast<float>(area.dataToPixelY(impl_->data_y));

            // Check if within plot area
            if (px < left || px > right || py < top || py > bottom) {
                return;
            }

            // Convert to NDC and add marker
            float ndc_x = px_to_ndc_x(px);
            float ndc_y = px_to_ndc_y(py);
            markers.addMarker(ndc_x, ndc_y, impl_->marker_size,
                              impl_->color, impl_->shape);
            break;
        }

        case MarkerType::HLINE: {
            // Convert Y data to pixel
            auto py = static_cast<float>(area.dataToPixelY(impl_->data_y));

            // Check if within vertical bounds
            if (py < top || py > bottom) {
                return;
            }

            // Draw horizontal line spanning full width (in pixel space for correct dash pattern)
            impl_->addLinePixels(lines, left, py, right, py, canvas_width, canvas_height);
            break;
        }

        case MarkerType::VLINE: {
            // Convert X data to pixel
            auto px = static_cast<float>(area.dataToPixelX(impl_->data_x));

            // Check if within horizontal bounds
            if (px < left || px > right) {
                return;
            }

            // Draw vertical line spanning full height (in pixel space for correct dash pattern)
            impl_->addLinePixels(lines, px, top, px, bottom, canvas_width, canvas_height);
            break;
        }
    }
}

}  // namespace splot
