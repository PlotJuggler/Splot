/**
 * @file margins.h
 * @brief Margins type for plot area layout
 */

#pragma once

namespace splot {

/**
 * @brief Represents margins around a plot area (in pixels)
 *
 * Used by PlotArea to define the spacing between the canvas edges
 * and the actual plot region.
 */
struct Margins {
  int left = 60;
  int right = 20;
  int top = 20;
  int bottom = 40;

  constexpr Margins() = default;

  constexpr Margins(int l, int r, int t, int b) : left(l), right(r), top(t), bottom(b) {
  }

  [[nodiscard]] constexpr bool operator==(const Margins& other) const {
    return left == other.left && right == other.right && top == other.top && bottom == other.bottom;
  }

  [[nodiscard]] constexpr bool operator!=(const Margins& other) const {
    return !(*this == other);
  }

  /// Total horizontal margin (left + right)
  [[nodiscard]] constexpr int horizontal() const {
    return left + right;
  }

  /// Total vertical margin (top + bottom)
  [[nodiscard]] constexpr int vertical() const {
    return top + bottom;
  }
};

}  // namespace splot
