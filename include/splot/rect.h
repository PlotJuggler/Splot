/**
 * @file rect.h
 * @brief Rectangle classes for geometry operations
 */

#pragma once

#include <algorithm>
#include <cmath>

namespace splot {

/**
 * @brief Floating-point rectangle (similar to QRectF)
 *
 * Represents a rectangle using double precision coordinates.
 * Used for data coordinate bounds, zoom bases, etc.
 *
 * The rectangle is defined by top-left corner (x, y) and size (width, height).
 * Alternatively, it can be constructed from min/max coordinates.
 */
class RectF {
public:
  /// Construct a null (invalid) rectangle
  constexpr RectF() = default;

  /// Construct from top-left corner and size
  constexpr RectF(double x, double y, double width, double height)
    : x_(x), y_(y), width_(width), height_(height) {
  }

  /// Construct from two corners (min/max coordinates)
  static constexpr RectF fromCoords(double x1, double y1, double x2, double y2) {
    return RectF(std::min(x1, x2), std::min(y1, y2), std::abs(x2 - x1), std::abs(y2 - y1));
  }

  /// Check if rectangle is valid (has positive width and height)
  [[nodiscard]] constexpr bool isValid() const {
    return width_ > 0.0 && height_ > 0.0;
  }

  /// Check if rectangle is null (zero size)
  [[nodiscard]] constexpr bool isNull() const {
    return width_ == 0.0 && height_ == 0.0;
  }

  // Position and size getters
  [[nodiscard]] constexpr double x() const {
    return x_;
  }
  [[nodiscard]] constexpr double y() const {
    return y_;
  }
  [[nodiscard]] constexpr double width() const {
    return width_;
  }
  [[nodiscard]] constexpr double height() const {
    return height_;
  }

  // Boundary getters
  [[nodiscard]] constexpr double left() const {
    return x_;
  }
  [[nodiscard]] constexpr double top() const {
    return y_;
  }
  [[nodiscard]] constexpr double right() const {
    return x_ + width_;
  }
  [[nodiscard]] constexpr double bottom() const {
    return y_ + height_;
  }

  // Aliases for data coordinate usage
  [[nodiscard]] constexpr double xMin() const {
    return x_;
  }
  [[nodiscard]] constexpr double xMax() const {
    return x_ + width_;
  }
  [[nodiscard]] constexpr double yMin() const {
    return y_;
  }
  [[nodiscard]] constexpr double yMax() const {
    return y_ + height_;
  }

  // Setters
  constexpr void setX(double x) {
    x_ = x;
  }
  constexpr void setY(double y) {
    y_ = y;
  }
  constexpr void setWidth(double w) {
    width_ = w;
  }
  constexpr void setHeight(double h) {
    height_ = h;
  }

  constexpr void setLeft(double left) {
    double r = right();
    x_ = left;
    width_ = r - left;
  }

  constexpr void setRight(double right) {
    width_ = right - x_;
  }

  constexpr void setTop(double top) {
    double b = bottom();
    y_ = top;
    height_ = b - top;
  }

  constexpr void setBottom(double bottom) {
    height_ = bottom - y_;
  }

  /// Set from min/max coordinates
  constexpr void setCoords(double x1, double y1, double x2, double y2) {
    x_ = std::min(x1, x2);
    y_ = std::min(y1, y2);
    width_ = std::abs(x2 - x1);
    height_ = std::abs(y2 - y1);
  }

  /// Check if point is inside rectangle
  [[nodiscard]] constexpr bool contains(double px, double py) const {
    return px >= x_ && px <= right() && py >= y_ && py <= bottom();
  }

  /// Check if another rectangle is fully contained
  [[nodiscard]] constexpr bool contains(const RectF& other) const {
    return other.x_ >= x_ && other.right() <= right() && other.y_ >= y_ &&
           other.bottom() <= bottom();
  }

  /// Check if rectangles intersect
  [[nodiscard]] constexpr bool intersects(const RectF& other) const {
    return x_ < other.right() && right() > other.x_ && y_ < other.bottom() && bottom() > other.y_;
  }

  /// Return intersection of two rectangles
  [[nodiscard]] constexpr RectF intersected(const RectF& other) const {
    double l = std::max(x_, other.x_);
    double t = std::max(y_, other.y_);
    double r = std::min(right(), other.right());
    double b = std::min(bottom(), other.bottom());

    if (l < r && t < b) {
      return RectF(l, t, r - l, b - t);
    }
    return RectF();  // No intersection
  }

  /// Return bounding rectangle of two rectangles
  [[nodiscard]] constexpr RectF united(const RectF& other) const {
    if (!isValid()) {
      return other;
    }
    if (!other.isValid()) {
      return *this;
    }

    double l = std::min(x_, other.x_);
    double t = std::min(y_, other.y_);
    double r = std::max(right(), other.right());
    double b = std::max(bottom(), other.bottom());

    return RectF(l, t, r - l, b - t);
  }

  /// Translate rectangle by offset
  constexpr void translate(double dx, double dy) {
    x_ += dx;
    y_ += dy;
  }

  /// Return translated copy
  [[nodiscard]] constexpr RectF translated(double dx, double dy) const {
    return RectF(x_ + dx, y_ + dy, width_, height_);
  }

  /// Adjust rectangle by margins (positive = shrink, negative = expand)
  constexpr void adjust(double dx1, double dy1, double dx2, double dy2) {
    x_ += dx1;
    y_ += dy1;
    width_ -= dx1 + dx2;
    height_ -= dy1 + dy2;
  }

  /// Return adjusted copy
  [[nodiscard]] constexpr RectF adjusted(double dx1, double dy1, double dx2, double dy2) const {
    return RectF(x_ + dx1, y_ + dy1, width_ - dx1 - dx2, height_ - dy1 - dy2);
  }

  /// Normalize rectangle (ensure positive width/height)
  constexpr void normalize() {
    if (width_ < 0) {
      x_ += width_;
      width_ = -width_;
    }
    if (height_ < 0) {
      y_ += height_;
      height_ = -height_;
    }
  }

  /// Return normalized copy
  [[nodiscard]] constexpr RectF normalized() const {
    RectF result = *this;
    result.normalize();
    return result;
  }

  // Comparison operators
  [[nodiscard]] constexpr bool operator==(const RectF& other) const {
    return x_ == other.x_ && y_ == other.y_ && width_ == other.width_ && height_ == other.height_;
  }

  [[nodiscard]] constexpr bool operator!=(const RectF& other) const {
    return !(*this == other);
  }

private:
  double x_ = 0.0;
  double y_ = 0.0;
  double width_ = 0.0;
  double height_ = 0.0;
};

}  // namespace splot
