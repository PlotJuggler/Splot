// SPDX-License-Identifier: Apache-2.0
#pragma once

namespace splot {

/// Linear map between the scale interval [s1, s2] and the paint interval [p1, p2]. Either interval
/// may run downwards; a Y axis has p1 > p2. An empty scale interval maps with a slope of 1.
///
/// Not the class of the same name in "splot/scale_map.h" (the Sokol library): one program must not
/// use both.
class ScaleMap {
public:
  void setScaleInterval(double s1, double s2) {
    s1_ = s1;
    s2_ = s2;
    updateSlope();
  }

  void setPaintInterval(double p1, double p2) {
    p1_ = p1;
    p2_ = p2;
    updateSlope();
  }

  [[nodiscard]] double s1() const {
    return s1_;
  }
  [[nodiscard]] double s2() const {
    return s2_;
  }
  [[nodiscard]] double p1() const {
    return p1_;
  }
  [[nodiscard]] double p2() const {
    return p2_;
  }

  [[nodiscard]] double transform(double value) const {
    return p1_ + (value - s1_) * slope_;
  }

  /// Not finite when the paint interval is empty.
  [[nodiscard]] double invTransform(double pixel) const {
    return s1_ + (pixel - p1_) / slope_;
  }

private:
  void updateSlope() {
    slope_ = s1_ == s2_ ? 1.0 : (p2_ - p1_) / (s2_ - s1_);
  }

  double s1_ = 0.0;
  double s2_ = 1.0;
  double p1_ = 0.0;
  double p2_ = 1.0;
  double slope_ = 1.0;
};

}  // namespace splot
