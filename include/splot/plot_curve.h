/**
 * @file plot_curve.h
 * @brief High-level API for rendering data curves
 *
 * PlotCurve is the main user-facing class for displaying data series.
 * It combines data (PlotSeriesData), on-the-fly M4 decimation,
 * and rendering (CurveStyle) into a simple API.
 */

#pragma once

#include "splot/color.h"
#include "splot/curve_attributes.h"
#include "splot/curve_style.h"

#include <memory>

namespace splot {

// Forward declarations
class PlotSeriesData;
class PlotArea;
class LineRenderer;
class MarkerRenderer;

/**
 * @brief High-level curve rendering class
 *
 * PlotCurve provides a simple Qt-like API for rendering data curves.
 * It handles:
 * - Data storage (via PlotSeriesData interface)
 * - On-the-fly M4 decimation (computes first/min/max/last per pixel column)
 * - Style-based rendering (Lines, Dots, Steps, etc.)
 * - Visual attributes (color, width, visibility)
 *
 * Example usage:
 * @code
 * auto data = std::make_unique<VectorSeriesData>(x_values, y_values);
 * PlotCurve curve(std::move(data));
 * curve.setStyle(CurveStyleType::Lines);
 * curve.setColor(0.2F, 0.6F, 1.0F);
 * curve.setLineWidth(2.0F);
 * curve.render(plotArea, lineRenderer, markerRenderer);
 * @endcode
 */
class PlotCurve {
public:
  /**
   * @brief Construct a curve from data
   * @param data Data series (ownership transferred)
   */
  explicit PlotCurve(std::unique_ptr<PlotSeriesData> data);

  ~PlotCurve();

  // Non-copyable, movable
  PlotCurve(const PlotCurve&) = delete;
  PlotCurve& operator=(const PlotCurve&) = delete;
  PlotCurve(PlotCurve&&) noexcept;
  PlotCurve& operator=(PlotCurve&&) noexcept;

  /**
   * @brief Set the curve rendering style
   * @param type Style type (Lines, Dots, Steps, etc.)
   */
  void setStyle(CurveStyleType type);

  /**
   * @brief Get the current curve style
   */
  [[nodiscard]] CurveStyleType style() const;

  /**
   * @brief Set the curve color
   * @param color Color value
   */
  void setColor(const Color& color);

  /**
   * @brief Set the curve color (RGB)
   */
  void setColor(float r, float g, float b);

  /**
   * @brief Set the curve color (RGBA)
   */
  void setColor(float r, float g, float b, float a);

  /**
   * @brief Get the curve color
   */
  [[nodiscard]] Color color() const;

  /**
   * @brief Set the line width in pixels
   * @param width Line width (typically 1-10)
   */
  void setLineWidth(float width);

  /**
   * @brief Set the marker size in pixels
   * @param size Marker size (typically 4-20)
   */
  void setMarkerSize(float size);

  /**
   * @brief Set the marker shape
   * @param shape Shape type
   */
  void setMarkerShape(MarkerShape shape);

  /**
   * @brief Set curve visibility
   * @param visible True to show, false to hide
   */
  void setVisible(bool visible);

  /**
   * @brief Get curve visibility
   */
  [[nodiscard]] bool isVisible() const;

  /**
   * @brief Enable or disable M4 decimation for large datasets
   *
   * When enabled (default), the curve automatically applies M4 decimation
   * if the data has more than 2x the pixel width in points. When disabled,
   * all points are rendered at full resolution regardless of count.
   *
   * @param enabled True to enable decimation, false to render raw
   */
  void setDecimationEnabled(bool enabled);

  /**
   * @brief Check if decimation is enabled
   */
  [[nodiscard]] bool isDecimationEnabled() const;

  /**
   * @brief Set the baseline for SticksStyle
   * @param baseline Y value for baseline (typically 0.0)
   */
  void setBaseline(double baseline);

  /**
   * @brief Get the underlying data series
   */
  [[nodiscard]] const PlotSeriesData& data() const;

  /**
   * @brief Render the curve
   *
   * This is the main rendering method. It:
   * 1. Caches float arrays from data if needed
   * 2. Computes M4 decimation on-the-fly if enabled and data is dense
   * 3. Delegates to the curve style for actual rendering
   *
   * @param area Coordinate transformation context
   * @param line_renderer Line renderer for segments/strips
   * @param marker_renderer Marker renderer for dots
   */
  void render(const PlotArea& area, LineRenderer& line_renderer, MarkerRenderer& marker_renderer);

  /**
   * @brief Mark data as changed (forces cache rebuild)
   *
   * Call this after modifying the underlying data series.
   */
  void invalidate();

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace splot
