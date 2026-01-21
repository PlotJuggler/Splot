/**
 * @file curve_attributes.h
 * @brief Visual attributes for curve rendering
 */

#pragma once

namespace splot {

/**
 * @brief Marker shape types for dots and markers
 */
enum class MarkerShape { Circle = 0, Square = 1, Diamond = 2, Triangle = 3, Cross = 4, Plus = 5 };

/**
 * @brief Visual attributes for a curve
 *
 * This struct holds all the visual properties that affect
 * how a curve is rendered (color, width, style, etc.).
 */
struct CurveAttributes {
  // Color (RGB, each component in [0, 1])
  float r = 1.0F;
  float g = 1.0F;
  float b = 1.0F;
  float alpha = 1.0F;

  // Line properties
  float line_width = 1.5F;

  // Marker properties
  float marker_size = 6.0F;
  MarkerShape marker_shape = MarkerShape::Circle;

  // Visibility
  bool visible = true;

  // Baseline for SticksStyle (usually 0.0)
  double baseline = 0.0;
};

}  // namespace splot
