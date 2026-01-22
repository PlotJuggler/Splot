/**
 * @file range.h
 * @brief Range struct for representing min/max intervals
 */

#pragma once

#include <algorithm>
#include <cmath>

namespace splot {

/**
 * @brief Represents a one-dimensional range [min, max]
 *
 * Used throughout Splot for X/Y axis ranges, view ranges, and data bounds.
 * Provides helper methods for common range operations like clamping, overlapping,
 * and span calculations.
 *
 * @tparam T Numeric type (typically float or double)
 */
template <typename T>
struct Range {
  T min;  ///< Minimum value (inclusive)
  T max;  ///< Maximum value (inclusive)

  /// Default constructor: creates invalid range [infinity, -infinity]
  constexpr Range()
    : min(std::numeric_limits<T>::infinity()), max(-std::numeric_limits<T>::infinity()) {
  }

  /// Construct from min and max values
  constexpr Range(T min_val, T max_val) : min(min_val), max(max_val) {
  }

  /// Returns the span (width) of the range
  [[nodiscard]] constexpr T span() const {
    return max - min;
  }

  /// Returns the center point of the range
  [[nodiscard]] constexpr T center() const {
    return (min + max) / T(2);
  }

  /// Checks if the range is valid (min <= max)
  [[nodiscard]] constexpr bool isValid() const {
    return min <= max;
  }

  /// Checks if the range is empty (min == max)
  [[nodiscard]] constexpr bool isEmpty() const {
    return min == max;
  }

  /// Checks if a value is within the range [min, max]
  [[nodiscard]] constexpr bool contains(T value) const {
    return value >= min && value <= max;
  }

  /// Clamps a value to the range [min, max]
  [[nodiscard]] constexpr T clamp(T value) const {
    return std::clamp(value, min, max);
  }

  /// Checks if this range overlaps with another range
  [[nodiscard]] constexpr bool overlaps(const Range& other) const {
    return min <= other.max && max >= other.min;
  }

  /// Returns the intersection of this range with another range
  [[nodiscard]] constexpr Range intersection(const Range& other) const {
    return Range(std::max(min, other.min), std::min(max, other.max));
  }

  /// Expands the range to include a value
  constexpr void expand(T value) {
    min = std::min(min, value);
    max = std::max(max, value);
  }

  /// Expands the range to include another range
  constexpr void expand(const Range& other) {
    min = std::min(min, other.min);
    max = std::max(max, other.max);
  }

  /// Adds padding to both sides of the range (e.g., 0.1 = 10% padding each side)
  [[nodiscard]] constexpr Range withPadding(T padding) const {
    T pad_amount = span() * padding;
    return Range(min - pad_amount, max + pad_amount);
  }

  /// Equality comparison
  constexpr bool operator==(const Range& other) const {
    return min == other.min && max == other.max;
  }

  /// Inequality comparison
  constexpr bool operator!=(const Range& other) const {
    return !(*this == other);
  }
};

// Common type aliases
using RangeF = Range<float>;   ///< Float range
using RangeD = Range<double>;  ///< Double range

/**
 * @brief Represents a 2D rectangular range (X and Y ranges combined)
 *
 * Useful for representing plot areas, data bounds, and view rectangles.
 */
template <typename T>
struct RangeRect {
  Range<T> x;  ///< X-axis range
  Range<T> y;  ///< Y-axis range

  /// Default constructor: creates invalid rectangle
  constexpr RangeRect() = default;

  /// Construct from X and Y ranges
  constexpr RangeRect(Range<T> x_range, Range<T> y_range) : x(x_range), y(y_range) {
  }

  /// Construct from individual min/max values
  constexpr RangeRect(T x_min, T x_max, T y_min, T y_max) : x(x_min, x_max), y(y_min, y_max) {
  }

  /// Checks if both X and Y ranges are valid
  [[nodiscard]] constexpr bool isValid() const {
    return x.isValid() && y.isValid();
  }

  /// Checks if a point (px, py) is within the rectangle
  [[nodiscard]] constexpr bool contains(T px, T py) const {
    return x.contains(px) && y.contains(py);
  }

  /// Checks if this rectangle overlaps with another
  [[nodiscard]] constexpr bool overlaps(const RangeRect& other) const {
    return x.overlaps(other.x) && y.overlaps(other.y);
  }

  /// Returns the intersection of this rectangle with another
  [[nodiscard]] constexpr RangeRect intersection(const RangeRect& other) const {
    return RangeRect(x.intersection(other.x), y.intersection(other.y));
  }

  /// Adds padding to both X and Y ranges
  [[nodiscard]] constexpr RangeRect withPadding(T padding) const {
    return RangeRect(x.withPadding(padding), y.withPadding(padding));
  }

  /// Equality comparison
  constexpr bool operator==(const RangeRect& other) const {
    return x == other.x && y == other.y;
  }

  /// Inequality comparison
  constexpr bool operator!=(const RangeRect& other) const {
    return !(*this == other);
  }
};

// Common type aliases
using RangeRectF = RangeRect<float>;   ///< Float rectangle
using RangeRectD = RangeRect<double>;  ///< Double rectangle

}  // namespace splot
