/**
 * @file plot.h
 * @brief High-level Plot class - composable scene for 2D plotting
 *
 * Plot wraps all rendering infrastructure (axes, grid, renderers, interaction)
 * into a single object. Attach curves, call render(), done.
 */

#pragma once

#include "splot/color.h"
#include "splot/input_handler.h"
#include "splot/margins.h"
#include "splot/range.h"

#include <memory>

namespace splot {

// Forward declarations
class PlotArea;
class PlotAxis;
class PlotGrid;
class PlotCurveBase;
class PlotMagnifier;
class PlotPanner;
class PlotZoomer;

/**
 * @brief High-level composable plot scene
 *
 * Owns all rendering infrastructure and interaction handlers.
 * Attach externally-owned PlotCurves, then call render() from
 * any GL context (Sokol frame callback, Qt paintGL, offscreen).
 *
 * Example:
 * @code
 * splot::Plot plot;
 * plot.init();  // After GL context is ready
 *
 * splot::PlotCurve curve;  // uses VectorSeriesData by default
 * plot.attachCurve(&curve);
 * plot.render(width, height);  // Renders everything
 * @endcode
 */
class Plot : public InputHandler {
public:
  Plot();
  ~Plot() override;

  // Non-copyable, movable
  Plot(const Plot&) = delete;
  Plot& operator=(const Plot&) = delete;
  Plot(Plot&&) noexcept;
  Plot& operator=(Plot&&) noexcept;

  /**
   * @brief Initialize GPU resources (renderers, shaders)
   *
   * Must be called after the GL/Metal/D3D context is ready.
   * Typically called from sokol init callback or Qt initializeGL().
   */
  void init();

  /**
   * @brief Render the complete plot
   *
   * Renders in order: axes (unclipped) -> grid (clipped) -> curves (clipped) -> text.
   * If auto-scale is enabled and data has changed, recomputes axis ranges first.
   *
   * @param canvas_width Canvas width in pixels
   * @param canvas_height Canvas height in pixels
   */
  void render(int canvas_width, int canvas_height);

  // --- Curve Management ---

  /**
   * @brief Attach a curve to this plot (non-owning)
   * @param curve Pointer to externally-owned curve (must outlive attachment)
   */
  void attachCurve(PlotCurveBase* curve);

  /**
   * @brief Detach a curve from this plot
   * @param curve Pointer to previously attached curve
   */
  void detachCurve(PlotCurveBase* curve);

  /**
   * @brief Detach all curves
   */
  void detachAllCurves();

  /**
   * @brief Get number of attached curves
   */
  [[nodiscard]] size_t curveCount() const;

  // --- Auto-Scaling ---

  /**
   * @brief Enable/disable automatic axis scaling to fit data
   * @param enabled True to auto-scale (default: true)
   */
  void setAutoScaleEnabled(bool enabled);

  [[nodiscard]] bool isAutoScaleEnabled() const;

  /**
   * @brief Recompute axis ranges from attached curve data
   *
   * Called automatically during render() when auto-scale is enabled.
   * Call manually after data changes if you need immediate range updates.
   *
   * @param padding Fractional padding around data bounds (0.05 = 5%)
   */
  void autoScale(double padding = 0.05);

  // --- Configuration ---

  /**
   * @brief Set plot margins
   * @param margins Margins around the plot area
   */
  void setMargins(const Margins& margins);

  /**
   * @brief Set explicit X axis range (disables auto-scale for X)
   */
  void setXRange(RangeD range);

  /**
   * @brief Set explicit Y axis range (disables auto-scale for Y)
   */
  void setYRange(RangeD range);

  /**
   * @brief Set background clear color
   */
  void setBackgroundColor(const Color& color);

  // --- Component Access ---

  [[nodiscard]] PlotArea& plotArea();
  [[nodiscard]] const PlotArea& plotArea() const;

  [[nodiscard]] PlotAxis& xAxis();
  [[nodiscard]] const PlotAxis& xAxis() const;

  [[nodiscard]] PlotAxis& yAxis();
  [[nodiscard]] const PlotAxis& yAxis() const;

  [[nodiscard]] PlotGrid& grid();
  [[nodiscard]] const PlotGrid& grid() const;

  [[nodiscard]] PlotMagnifier& magnifier();
  [[nodiscard]] PlotPanner& panner();
  [[nodiscard]] PlotZoomer& zoomer();

  // --- Interaction (InputHandler interface) ---

  bool onScroll(const ScrollEvent& event) override;
  bool onMouseButton(const MouseButtonEvent& event) override;
  bool onMouseMove(const MouseMoveEvent& event) override;
  bool onKey(const KeyEvent& event) override;

  // --- Interaction Enable/Disable ---

  void setZoomEnabled(bool enabled);
  [[nodiscard]] bool isZoomEnabled() const;

  void setPanEnabled(bool enabled);
  [[nodiscard]] bool isPanEnabled() const;

  void setRectZoomEnabled(bool enabled);
  [[nodiscard]] bool isRectZoomEnabled() const;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace splot
