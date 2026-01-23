/**
 * @file rect.h
 * @brief Rectangle classes for geometry operations
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace splot {

/**
 * @brief Generic rectangle template
 *
 * Represents a rectangle using coordinates of type T.
 * Used for data coordinate bounds (double), pixel regions (int), etc.
 *
 * The rectangle is defined by top-left corner (x, y) and size (width, height).
 * Alternatively, it can be constructed from min/max coordinates.
 */
template <typename T>
class Rect {
public:
  /// Construct a null (invalid) rectangle
  constexpr Rect() = default;

  /// Construct from top-left corner (x, y) and size (width, height)
  constexpr Rect(T x, T y, T width, T height) : x_(x), y_(y), width_(width), height_(height) {
  }

  /// Construct from two corners (min/max coordinates)
  static constexpr Rect fromCoords(T x1, T y1, T x2, T y2) {
    T xmin = std::min(x1, x2);
    T ymin = std::min(y1, y2);
    T w = x2 > x1 ? x2 - x1 : x1 - x2;
    T h = y2 > y1 ? y2 - y1 : y1 - y2;
    return Rect(xmin, ymin, w, h);
  }

  /// Check if rectangle is valid (has positive width and height)
  [[nodiscard]] constexpr bool isValid() const {
    return width_ > T{} && height_ > T{};
  }

  /// Check if rectangle is null (zero size)
  [[nodiscard]] constexpr bool isNull() const {
    return width_ == T{} && height_ == T{};
  }

  // Position and size getters
  [[nodiscard]] constexpr T x() const {
    return x_;
  }
  [[nodiscard]] constexpr T y() const {
    return y_;
  }
  [[nodiscard]] constexpr T width() const {
    return width_;
  }
  [[nodiscard]] constexpr T height() const {
    return height_;
  }

  // Boundary getters
  [[nodiscard]] constexpr T left() const {
    return x_;
  }
  [[nodiscard]] constexpr T top() const {
    return y_;
  }
  [[nodiscard]] constexpr T right() const {
    return x_ + width_;
  }
  [[nodiscard]] constexpr T bottom() const {
    return y_ + height_;
  }

  // Aliases for data coordinate usage
  [[nodiscard]] constexpr T xMin() const {
    return x_;
  }
  [[nodiscard]] constexpr T xMax() const {
    return x_ + width_;
  }
  [[nodiscard]] constexpr T yMin() const {
    return y_;
  }
  [[nodiscard]] constexpr T yMax() const {
    return y_ + height_;
  }

  // Setters
  constexpr void setX(T x) {
    x_ = x;
  }
  constexpr void setY(T y) {
    y_ = y;
  }
  constexpr void setWidth(T w) {
    width_ = w;
  }
  constexpr void setHeight(T h) {
    height_ = h;
  }

  constexpr void setLeft(T left) {
    T r = right();
    x_ = left;
    width_ = r - left;
  }

  constexpr void setRight(T right) {
    width_ = right - x_;
  }

  constexpr void setTop(T top) {
    T b = bottom();
    y_ = top;
    height_ = b - top;
  }

  constexpr void setBottom(T bottom) {
    height_ = bottom - y_;
  }

  /// Set from min/max coordinates
  constexpr void setCoords(T x1, T y1, T x2, T y2) {
    x_ = std::min(x1, x2);
    y_ = std::min(y1, y2);
    width_ = x2 > x1 ? x2 - x1 : x1 - x2;
    height_ = y2 > y1 ? y2 - y1 : y1 - y2;
  }

  /// Check if point is inside rectangle
  [[nodiscard]] constexpr bool contains(T px, T py) const {
    return px >= x_ && px <= right() && py >= y_ && py <= bottom();
  }

  /// Check if another rectangle is fully contained
  [[nodiscard]] constexpr bool contains(const Rect& other) const {
    return other.x_ >= x_ && other.right() <= right() && other.y_ >= y_ &&
           other.bottom() <= bottom();
  }

  /// Check if rectangles intersect
  [[nodiscard]] constexpr bool intersects(const Rect& other) const {
    return x_ < other.right() && right() > other.x_ && y_ < other.bottom() && bottom() > other.y_;
  }

  /// Return intersection of two rectangles
  [[nodiscard]] constexpr Rect intersected(const Rect& other) const {
    T l = std::max(x_, other.x_);
    T t = std::max(y_, other.y_);
    T r = std::min(right(), other.right());
    T b = std::min(bottom(), other.bottom());

    if (l < r && t < b) {
      return Rect(l, t, r - l, b - t);
    }
    return Rect();  // No intersection
  }

  /// Return bounding rectangle of two rectangles
  [[nodiscard]] constexpr Rect united(const Rect& other) const {
    if (!isValid()) {
      return other;
    }
    if (!other.isValid()) {
      return *this;
    }

    T l = std::min(x_, other.x_);
    T t = std::min(y_, other.y_);
    T r = std::max(right(), other.right());
    T b = std::max(bottom(), other.bottom());

    return Rect(l, t, r - l, b - t);
  }

  /// Translate rectangle by offset
  constexpr void translate(T dx, T dy) {
    x_ += dx;
    y_ += dy;
  }

  /// Return translated copy
  [[nodiscard]] constexpr Rect translated(T dx, T dy) const {
    return Rect(x_ + dx, y_ + dy, width_, height_);
  }

  /// Adjust rectangle by margins (positive = shrink, negative = expand)
  constexpr void adjust(T dx1, T dy1, T dx2, T dy2) {
    x_ += dx1;
    y_ += dy1;
    width_ -= dx1 + dx2;
    height_ -= dy1 + dy2;
  }

  /// Return adjusted copy
  [[nodiscard]] constexpr Rect adjusted(T dx1, T dy1, T dx2, T dy2) const {
    return Rect(x_ + dx1, y_ + dy1, width_ - dx1 - dx2, height_ - dy1 - dy2);
  }

  /// Normalize rectangle (ensure positive width/height)
  constexpr void normalize() {
    if (width_ < T{}) {
      x_ += width_;
      width_ = -width_;
    }
    if (height_ < T{}) {
      y_ += height_;
      height_ = -height_;
    }
  }

  /// Return normalized copy
  [[nodiscard]] constexpr Rect normalized() const {
    Rect result = *this;
    result.normalize();
    return result;
  }

  // Comparison operators
  [[nodiscard]] constexpr bool operator==(const Rect& other) const {
    return x_ == other.x_ && y_ == other.y_ && width_ == other.width_ && height_ == other.height_;
  }

  [[nodiscard]] constexpr bool operator!=(const Rect& other) const {
    return !(*this == other);
  }

private:
  T x_ = {};
  T y_ = {};
  T width_ = {};
  T height_ = {};
};

/// Double-precision rectangle for data coordinates
using RectF = Rect<double>;

/// Integer rectangle for pixel coordinates
using RectI = Rect<int>;

}  // namespace splot
