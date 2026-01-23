/**
 * @file scale_map.h
 * @brief ScaleMap class for data-to-pixel coordinate transformation
 *
 * ScaleMap provides linear transformation between data coordinates and
 * pixel coordinates, supporting both normal and inverted axes.
 */

#pragma once

#include "splot/range.h"

namespace splot {

/**
 * @brief Linear transformation between data and pixel coordinates
 *
 * Used by PlotArea to map data values to screen positions and vice versa.
 * Supports:
 * - Linear scaling between arbitrary ranges
 * - Inverted axes (e.g., Y-axis with 0 at bottom in screen coordinates)
 * - Extreme value ranges (1e-15 to 1e15)
 */
class ScaleMap {
public:
  ScaleMap();

  /// Set the data coordinate range
  void setDataRange(RangeD range);

  /// Set the pixel coordinate range
  void setPixelRange(RangeD range);

  /// Set both ranges at once
  void setRanges(RangeD data_range, RangeD pixel_range);

  /// Enable/disable axis inversion
  void setInverted(bool inverted);

  /// Transform data coordinate to pixel coordinate
  [[nodiscard]] double transform(double data) const;

  /// Transform pixel coordinate to data coordinate
  [[nodiscard]] double invTransform(double pixel) const;

  /// Get the data coordinate range
  [[nodiscard]] RangeD dataRange() const {
    return { data_min_, data_max_ };
  }

  /// Get the pixel coordinate range
  [[nodiscard]] RangeD pixelRange() const {
    return { pixel_min_, pixel_max_ };
  }

  /// Get the scale factor (pixels per data unit)
  [[nodiscard]] double scale() const;

  /// Check if axis is inverted
  [[nodiscard]] bool isInverted() const {
    return inverted_;
  }

private:
  double data_min_ = 0.0;
  double data_max_ = 1.0;
  double pixel_min_ = 0.0;
  double pixel_max_ = 1.0;
  bool inverted_ = false;
};

}  // namespace splot
