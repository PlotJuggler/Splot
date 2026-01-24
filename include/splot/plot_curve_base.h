/**
 * @file plot_curve_base.h
 * @brief Non-template base class for curve rendering
 *
 * PlotCurveBase holds all rendering logic (style, decimation, visual attributes)
 * behind PIMPL. The template PlotCurve<DataT> inherits from this and adds
 * typed data ownership.
 */

#pragma once

#include "splot/color.h"
#include "splot/curve_attributes.h"
#include "splot/curve_style.h"
#include "splot/point.h"
#include "splot/rect.h"

#include <memory>
#include <optional>

namespace splot {

// Forward declarations
class PlotSeriesData;
class PlotArea;
class LineRenderer;
class MarkerRenderer;

/**
 * @brief Non-template base for PlotCurve — owns rendering logic, not data
 *
 * This class provides the full curve rendering API (style, color, markers,
 * decimation, visibility) and is used by Plot to store heterogeneous curves.
 * Data is accessed through a non-owning PlotSeriesData pointer set by the
 * derived template class.
 */
class PlotCurveBase {
public:
  PlotCurveBase();
  virtual ~PlotCurveBase();

  // Non-copyable, movable
  PlotCurveBase(const PlotCurveBase&) = delete;
  PlotCurveBase& operator=(const PlotCurveBase&) = delete;
  PlotCurveBase(PlotCurveBase&&) noexcept;
  PlotCurveBase& operator=(PlotCurveBase&&) noexcept;

  // --- Style ---

  void setStyle(CurveStyleType type);
  [[nodiscard]] CurveStyleType style() const;

  // --- Color ---

  void setColor(const Color& color);
  void setColor(float r, float g, float b);
  void setColor(float r, float g, float b, float a);
  [[nodiscard]] Color color() const;

  // --- Line/Marker properties ---

  void setLineWidth(float width);
  void setMarkerSize(float size);
  void setMarkerShape(MarkerShape shape);

  // --- Visibility ---

  void setVisible(bool visible);
  [[nodiscard]] bool isVisible() const;

  // --- Decimation ---

  void setDecimationEnabled(bool enabled);
  [[nodiscard]] bool isDecimationEnabled() const;

  // --- Baseline (for Sticks style) ---

  void setBaseline(double baseline);

  // --- Data access (abstract, read-only for Plot) ---

  [[nodiscard]] const PlotSeriesData* seriesData() const;
  [[nodiscard]] bool hasData() const;

  /**
   * @brief Get data bounds (convenience for seriesData()->bounds())
   * @return Data bounds, or empty RectF if no data
   */
  [[nodiscard]] RectF bounds() const;

  /**
   * @brief Get interpolated Y value at a given X
   *
   * For X-monotonic data, uses binary search + linear interpolation.
   * For non-monotonic data, finds the closest X via linear scan.
   *
   * @param x X coordinate to query
   * @return Interpolated Y value, or nullopt if no data
   */
  [[nodiscard]] std::optional<double> valueAt(double x) const;

  /**
   * @brief Get the data point nearest to a given X
   *
   * Returns the actual data point (no interpolation) with the
   * smallest |sample.x - x| distance.
   *
   * @param x X coordinate to query
   * @return Nearest data point, or nullopt if no data
   */
  [[nodiscard]] std::optional<Point2D> nearestPoint(double x) const;

  // --- Rendering ---

  void render(const PlotArea& area, LineRenderer& line_renderer, MarkerRenderer& marker_renderer);

  /**
   * @brief Force cache rebuild
   *
   * Normally not needed — render() auto-detects data mutations via
   * PlotSeriesData::version(). Use only for custom PlotSeriesData
   * implementations that don't increment version on mutation.
   */
  void invalidate();

protected:
  /**
   * @brief Set the data source pointer (called by derived PlotCurve<DataT>)
   *
   * This is a non-owning pointer. The derived class owns the data.
   */
  void setDataSource(PlotSeriesData* src);

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace splot
