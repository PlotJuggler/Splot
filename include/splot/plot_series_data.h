/**
 * @file plot_series_data.h
 * @brief Abstract interface for plot data series
 *
 * PlotSeriesData provides a generic interface for accessing X/Y data
 * without dictating storage or ownership. This allows PlotCurve to work
 * with diverse data sources (owned vectors, external arrays, streaming
 * buffers, computed data, etc.).
 */

#pragma once

#include <cstddef>
#include <memory>
#include <vector>

namespace splot {

/**
 * @brief Abstract interface for accessing X/Y data series
 *
 * Implementations must provide indexed access to X and Y values,
 * as well as precomputed bounds for efficient auto-scaling.
 */
class PlotSeriesData {
public:
  virtual ~PlotSeriesData() = default;

  PlotSeriesData() = default;
  PlotSeriesData(const PlotSeriesData&) = delete;
  PlotSeriesData& operator=(const PlotSeriesData&) = delete;
  PlotSeriesData(PlotSeriesData&&) = default;
  PlotSeriesData& operator=(PlotSeriesData&&) = default;

  /**
   * @brief Get the number of data points
   */
  [[nodiscard]] virtual size_t size() const = 0;

  /**
   * @brief Get the X value at the given index
   * @param index Index in range [0, size())
   */
  [[nodiscard]] virtual double xAt(size_t index) const = 0;

  /**
   * @brief Get the Y value at the given index
   * @param index Index in range [0, size())
   */
  [[nodiscard]] virtual double yAt(size_t index) const = 0;

  /**
   * @brief Get the data bounds (min/max for X and Y)
   * @param x_min Minimum X value
   * @param x_max Maximum X value
   * @param y_min Minimum Y value
   * @param y_max Maximum Y value
   */
  virtual void bounds(double& x_min, double& x_max, double& y_min, double& y_max) const = 0;
};

/**
 * @brief Concrete implementation that owns X/Y data in vectors
 *
 * This is the simplest and most common implementation. It stores
 * data in std::vector<double> and computes bounds on demand.
 */
class VectorSeriesData : public PlotSeriesData {
public:
  /**
   * @brief Construct empty series
   */
  VectorSeriesData();

  /**
   * @brief Construct from existing data (moves ownership)
   * @param x X values
   * @param y Y values (must be same size as x)
   */
  VectorSeriesData(std::vector<double> x, std::vector<double> y);

  /**
   * @brief Set data (moves ownership)
   * @param x X values
   * @param y Y values (must be same size as x)
   */
  void setData(std::vector<double> x, std::vector<double> y);

  /**
   * @brief Append a single point
   * @param x X value
   * @param y Y value
   */
  void append(double x, double y);

  /**
   * @brief Clear all data
   */
  void clear();

  // PlotSeriesData interface
  [[nodiscard]] size_t size() const override;
  [[nodiscard]] double xAt(size_t index) const override;
  [[nodiscard]] double yAt(size_t index) const override;
  void bounds(double& x_min, double& x_max, double& y_min, double& y_max) const override;

private:
  std::vector<double> x_;
  std::vector<double> y_;

  // Cached bounds (recomputed when data changes)
  mutable bool bounds_dirty_ = true;
  mutable double x_min_ = 0.0;
  mutable double x_max_ = 0.0;
  mutable double y_min_ = 0.0;
  mutable double y_max_ = 0.0;

  void updateBounds() const;
};

}  // namespace splot
