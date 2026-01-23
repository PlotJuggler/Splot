/**
 * @file curve_style.h
 * @brief Curve rendering style interface and implementations
 *
 * Defines the strategy pattern for different curve rendering styles
 * (Lines, Dots, Steps, etc.). Each style knows how to transform data
 * into the appropriate geometry and render it using LineRenderer
 * and/or MarkerRenderer.
 */

#pragma once

#include "splot/curve_attributes.h"
#include "splot/m4_decimation.h"

#include <memory>
#include <vector>

namespace splot {

// Forward declarations
class PlotSeriesData;
class PlotArea;
class LineRenderer;
class MarkerRenderer;

/**
 * @brief Curve style types
 */
enum class CurveStyleType {
  Lines,          ///< Connected line segments
  Dots,           ///< Markers only (no lines)
  LinesAndDots,   ///< Both lines and markers
  Steps,          ///< Horizontal then vertical (staircase)
  StepsInverted,  ///< Vertical then horizontal
  Sticks          ///< Vertical lines from baseline to data point
};

/**
 * @brief Abstract base class for curve rendering strategies
 *
 * Each curve style implements this interface to provide custom
 * rendering logic. The render() method receives all necessary
 * context (data, coordinate transform, renderers) and is responsible
 * for generating the appropriate geometry.
 */
class CurveStyle {
public:
  virtual ~CurveStyle() = default;

  CurveStyle() = default;
  CurveStyle(const CurveStyle&) = delete;
  CurveStyle& operator=(const CurveStyle&) = delete;
  CurveStyle(CurveStyle&&) = default;
  CurveStyle& operator=(CurveStyle&&) = default;

  /**
   * @brief Render the curve with this style
   *
   * @param data Raw data series
   * @param m4_lines Pre-computed M4 decimation (null = render raw)
   * @param plot_area Coordinate transformation context
   * @param line_renderer Line renderer for segments/strips
   * @param marker_renderer Marker renderer for dots
   * @param attrs Visual attributes (color, width, etc.)
   */
  virtual void render(const PlotSeriesData& data, const std::vector<M4Line>* m4_lines,
                      const PlotArea& plot_area, LineRenderer& line_renderer,
                      MarkerRenderer& marker_renderer, const CurveAttributes& attrs) = 0;
};

/**
 * @brief Factory function to create curve style instances
 * @param type The desired curve style type
 * @return Unique pointer to the curve style implementation
 */
std::unique_ptr<CurveStyle> createCurveStyle(CurveStyleType type);

}  // namespace splot
