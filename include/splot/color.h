/**
 * @file color.h
 * @brief RGBA color type for Splot
 *
 * Provides a unified color representation used throughout the library.
 */

#ifndef SPLOT_COLOR_H
#define SPLOT_COLOR_H

#include <cstdint>
#include <cstring>
#include <stdexcept>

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
    return { r, g, b, 1.0f };
  }

  /**
   * @brief Create RGBA color
   */
  static Color rgba(float r, float g, float b, float a) {
    return { r, g, b, a };
  }

  /**
   * @brief Convert to 32-bit RGBA (0xRRGGBBAA format)
   *
   * Used for TextRenderer compatibility.
   */
  uint32_t toUint32() const {
    auto clamp = [](float v) -> uint8_t {
      if (v <= 0.0f) {
        return 0;
      }
      if (v >= 1.0f) {
        return 255;
      }
      return static_cast<uint8_t>(v * 255.0f + 0.5f);
    };
    return (static_cast<uint32_t>(clamp(r)) << 24) | (static_cast<uint32_t>(clamp(g)) << 16) |
           (static_cast<uint32_t>(clamp(b)) << 8) | static_cast<uint32_t>(clamp(a));
  }

  /**
   * @brief Create Color from 32-bit RGBA (0xRRGGBBAA format)
   */
  static Color fromUint32(uint32_t rgba) {
    return { static_cast<float>((rgba >> 24) & 0xFF) / 255.0f,
             static_cast<float>((rgba >> 16) & 0xFF) / 255.0f,
             static_cast<float>((rgba >> 8) & 0xFF) / 255.0f,
             static_cast<float>(rgba & 0xFF) / 255.0f };
  }

  /**
   * @brief Create RGB color from 8-bit channels (0-255)
   */
  static Color rgb8(uint8_t r, uint8_t g, uint8_t b) {
    return { static_cast<float>(r) / 255.0f, static_cast<float>(g) / 255.0f,
             static_cast<float>(b) / 255.0f, 1.0f };
  }

  /**
   * @brief Create RGBA color from 8-bit channels (0-255)
   */
  static Color rgba8(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return { static_cast<float>(r) / 255.0f, static_cast<float>(g) / 255.0f,
             static_cast<float>(b) / 255.0f, static_cast<float>(a) / 255.0f };
  }

  /**
   * @brief Create Color from hexadecimal string
   *
   * Supports formats:
   * - "#RRGGBB" or "RRGGBB" (6 hex digits, alpha = 1.0)
   * - "#RGB" or "RGB" (3 hex digits, expanded to RRGGBB, alpha = 1.0)
   * - "#RRGGBBAA" or "RRGGBBAA" (8 hex digits, includes alpha)
   *
   * @param hex Hexadecimal color string
   * @return Color object
   * @throws std::invalid_argument if hex string is invalid
   *
   * Examples:
   * - fromHex("#ffffff") -> white
   * - fromHex("#fff") -> white
   * - fromHex("ff0000") -> red
   * - fromHex("#00ff00") -> green
   * - fromHex("#0000ff80") -> blue with 50% alpha
   */
  static Color fromHex(const char* hex) {
    if (!hex || !hex[0]) {
      throw std::invalid_argument("Empty hex string");
    }

    // Skip leading '#' if present
    if (hex[0] == '#') {
      hex++;
    }

    size_t len = std::strlen(hex);

    // Parse hex digit
    auto parseHexDigit = [](char c) -> int {
      if (c >= '0' && c <= '9') {
        return c - '0';
      }
      if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
      }
      if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
      }
      throw std::invalid_argument("Invalid hex character");
    };

    // Parse 2-digit hex byte
    auto parseHexByte = [&](const char* str) -> uint8_t {
      return static_cast<uint8_t>((parseHexDigit(str[0]) << 4) | parseHexDigit(str[1]));
    };

    if (len == 3) {
      // RGB shorthand: #abc -> #aabbcc
      uint8_t r = static_cast<uint8_t>(parseHexDigit(hex[0]));
      uint8_t g = static_cast<uint8_t>(parseHexDigit(hex[1]));
      uint8_t b = static_cast<uint8_t>(parseHexDigit(hex[2]));
      return rgb8(static_cast<uint8_t>(r | (r << 4)), static_cast<uint8_t>(g | (g << 4)),
                  static_cast<uint8_t>(b | (b << 4)));
    } else if (len == 6) {
      // RRGGBB
      uint8_t r = parseHexByte(hex + 0);
      uint8_t g = parseHexByte(hex + 2);
      uint8_t b = parseHexByte(hex + 4);
      return rgb8(r, g, b);
    } else if (len == 8) {
      // RRGGBBAA
      uint8_t r = parseHexByte(hex + 0);
      uint8_t g = parseHexByte(hex + 2);
      uint8_t b = parseHexByte(hex + 4);
      uint8_t a = parseHexByte(hex + 6);
      return rgba8(r, g, b, a);
    } else {
      throw std::invalid_argument("Hex string must be 3, 6, or 8 characters (excluding '#')");
    }
  }

  // Predefined colors
  static Color black() {
    return { 0.0f, 0.0f, 0.0f, 1.0f };
  }

  static Color white() {
    return { 1.0f, 1.0f, 1.0f, 1.0f };
  }

  static Color gray() {
    return { 0.5f, 0.5f, 0.5f, 1.0f };
  }

  static Color red() {
    return { 1.0f, 0.0f, 0.0f, 1.0f };
  }

  static Color green() {
    return { 0.0f, 1.0f, 0.0f, 1.0f };
  }

  static Color blue() {
    return { 0.0f, 0.0f, 1.0f, 1.0f };
  }

  static Color darkGray() {
    return { 0.15f, 0.15f, 0.18f, 1.0f };
  }
};

}  // namespace splot

#endif  // SPLOT_COLOR_H
