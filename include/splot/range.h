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

}  // namespace splot
