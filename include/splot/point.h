/**
 * @file point.h
 * @brief 2D point type for Splot
 *
 * Provides a generic 2D point representation used throughout the library
 * for coordinates in different spaces (pixel, data, NDC).
 */

#ifndef SPLOT_POINT_H
#define SPLOT_POINT_H

#include <cmath>

namespace splot {

/**
 * @brief Generic 2D point with x, y coordinates
 *
 * Template parameter T can be:
 * - int: for pixel/screen coordinates
 * - float: for GPU/NDC coordinates
 * - double: for data/plot coordinates
 */
template <typename T>
struct Point {
  T x = T(0);  ///< X coordinate
  T y = T(0);  ///< Y coordinate

  /** @brief Default constructor - initializes to (0, 0) */
  constexpr Point() = default;

  /** @brief Construct from coordinates */
  constexpr Point(T x_val, T y_val) : x(x_val), y(y_val) {
  }

  // ==== Arithmetic Operators ====

  /** @brief Add two points (vector addition) */
  [[nodiscard]] constexpr Point operator+(const Point& other) const {
    return Point(x + other.x, y + other.y);
  }

  /** @brief Subtract two points (vector subtraction) */
  [[nodiscard]] constexpr Point operator-(const Point& other) const {
    return Point(x - other.x, y - other.y);
  }

  /** @brief Negate point (flip direction) */
  [[nodiscard]] constexpr Point operator-() const {
    return Point(-x, -y);
  }

  /** @brief Scale point by scalar */
  [[nodiscard]] constexpr Point operator*(T scalar) const {
    return Point(x * scalar, y * scalar);
  }

  /** @brief Divide point by scalar */
  [[nodiscard]] constexpr Point operator/(T scalar) const {
    return Point(x / scalar, y / scalar);
  }

  // ==== Compound Assignment Operators ====

  /** @brief Add and assign */
  constexpr Point& operator+=(const Point& other) {
    x += other.x;
    y += other.y;
    return *this;
  }

  /** @brief Subtract and assign */
  constexpr Point& operator-=(const Point& other) {
    x -= other.x;
    y -= other.y;
    return *this;
  }

  /** @brief Scale and assign */
  constexpr Point& operator*=(T scalar) {
    x *= scalar;
    y *= scalar;
    return *this;
  }

  /** @brief Divide and assign */
  constexpr Point& operator/=(T scalar) {
    x /= scalar;
    y /= scalar;
    return *this;
  }

  // ==== Comparison Operators ====

  /** @brief Exact equality comparison */
  [[nodiscard]] constexpr bool operator==(const Point& other) const {
    return x == other.x && y == other.y;
  }

  /** @brief Inequality comparison */
  [[nodiscard]] constexpr bool operator!=(const Point& other) const {
    return !(*this == other);
  }

  // ==== Geometric Operations ====

  /** @brief Compute Euclidean distance to another point */
  [[nodiscard]] T distanceTo(const Point& other) const {
    T dx = x - other.x;
    T dy = y - other.y;
    return std::sqrt(dx * dx + dy * dy);
  }

  /** @brief Compute squared distance (faster, avoids sqrt) */
  [[nodiscard]] constexpr T distanceSquaredTo(const Point& other) const {
    T dx = x - other.x;
    T dy = y - other.y;
    return dx * dx + dy * dy;
  }

  /** @brief Compute length of vector from origin */
  [[nodiscard]] T length() const {
    return std::sqrt(x * x + y * y);
  }

  /** @brief Compute squared length (faster, avoids sqrt) */
  [[nodiscard]] constexpr T lengthSquared() const {
    return x * x + y * y;
  }

  /** @brief Return normalized vector (unit length) */
  [[nodiscard]] Point normalized() const {
    T len = length();
    if (len > T(0)) {
      return Point(x / len, y / len);
    }
    return Point(T(0), T(0));
  }

  /** @brief Dot product with another point/vector */
  [[nodiscard]] constexpr T dot(const Point& other) const {
    return x * other.x + y * other.y;
  }

  /** @brief Check if point is null (0, 0) */
  [[nodiscard]] constexpr bool isNull() const {
    return x == T(0) && y == T(0);
  }
};

// ==== Type Aliases ====

using Point2D = Point<double>;  ///< Point with double precision (data coordinates)
using Point2F = Point<float>;   ///< Point with float precision (NDC/GPU coordinates)
using Point2I = Point<int>;     ///< Point with integer precision (pixel coordinates)

// ==== Free Functions for Scalar * Point ====

/** @brief Scale point by scalar (scalar on left side) */
template <typename T>
[[nodiscard]] constexpr Point<T> operator*(T scalar, const Point<T>& point) {
  return point * scalar;
}

}  // namespace splot

#endif  // SPLOT_POINT_H
