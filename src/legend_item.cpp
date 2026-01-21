/**
 * @file legend_item.cpp
 * @brief LegendItem implementation
 */

#include "splot/legend_item.h"

namespace splot {

struct LegendItem::Impl {
    std::string name;
    Color color;
    Color text_color = Color::black();
    bool visible = true;
    std::function<void()> on_clicked;
};

LegendItem::LegendItem(const std::string& name, const Color& color)
    : impl_(std::make_unique<Impl>()) {
    impl_->name = name;
    impl_->color = color;
}

LegendItem::~LegendItem() = default;

LegendItem::LegendItem(LegendItem&&) noexcept = default;
LegendItem& LegendItem::operator=(LegendItem&&) noexcept = default;

void LegendItem::setName(const std::string& name) {
    impl_->name = name;
}

std::string LegendItem::name() const {
    return impl_->name;
}

void LegendItem::setColor(const Color& color) {
    impl_->color = color;
}

Color LegendItem::color() const {
    return impl_->color;
}

void LegendItem::setTextColor(const Color& color) {
    impl_->text_color = color;
}

Color LegendItem::textColor() const {
    return impl_->text_color;
}

void LegendItem::setVisible(bool visible) {
    impl_->visible = visible;
}

bool LegendItem::isVisible() const {
    return impl_->visible;
}

void LegendItem::setOnClicked(std::function<void()> callback) {
    impl_->on_clicked = std::move(callback);
}

void LegendItem::invokeClicked() {
    if (impl_->on_clicked) {
        impl_->on_clicked();
    }
}

}  // namespace splot
