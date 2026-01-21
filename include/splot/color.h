/**
 * @file color.h
 * @brief RGBA color type for Splot
 *
 * Provides a unified color representation used throughout the library.
 */

#ifndef SPLOT_COLOR_H
#define SPLOT_COLOR_H

#include <cstdint>

namespace splot {

/**
 * @brief RGBA color with float components [0.0, 1.0]
 */
struct Color {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;

    /**
     * @brief Create RGB color with alpha = 1.0
     */
    static Color rgb(float r, float g, float b) {
        return {r, g, b, 1.0f};
    }

    /**
     * @brief Create RGBA color
     */
    static Color rgba(float r, float g, float b, float a) {
        return {r, g, b, a};
    }

    /**
     * @brief Convert to 32-bit RGBA (0xRRGGBBAA format)
     *
     * Used for TextRenderer compatibility.
     */
    uint32_t toUint32() const {
        auto clamp = [](float v) -> uint8_t {
            if (v <= 0.0f) return 0;
            if (v >= 1.0f) return 255;
            return static_cast<uint8_t>(v * 255.0f + 0.5f);
        };
        return (static_cast<uint32_t>(clamp(r)) << 24) |
               (static_cast<uint32_t>(clamp(g)) << 16) |
               (static_cast<uint32_t>(clamp(b)) << 8) |
               static_cast<uint32_t>(clamp(a));
    }

    /**
     * @brief Create Color from 32-bit RGBA (0xRRGGBBAA format)
     */
    static Color fromUint32(uint32_t rgba) {
        return {
            static_cast<float>((rgba >> 24) & 0xFF) / 255.0f,
            static_cast<float>((rgba >> 16) & 0xFF) / 255.0f,
            static_cast<float>((rgba >> 8) & 0xFF) / 255.0f,
            static_cast<float>(rgba & 0xFF) / 255.0f
        };
    }

    // Predefined colors
    static Color black() {
        return {0.0f, 0.0f, 0.0f, 1.0f};
    }

    static Color white() {
        return {1.0f, 1.0f, 1.0f, 1.0f};
    }

    static Color gray() {
        return {0.5f, 0.5f, 0.5f, 1.0f};
    }

    static Color red() {
        return {1.0f, 0.0f, 0.0f, 1.0f};
    }

    static Color green() {
        return {0.0f, 1.0f, 0.0f, 1.0f};
    }

    static Color blue() {
        return {0.0f, 0.0f, 1.0f, 1.0f};
    }

    static Color darkGray() {
        return {0.15f, 0.15f, 0.18f, 1.0f};
    }
};

}  // namespace splot

#endif  // SPLOT_COLOR_H
