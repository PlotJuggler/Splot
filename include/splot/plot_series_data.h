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
#include <cstdint>
#include <memory>
#include <deque>
#include <vector>
#include "splot/point.h"
#include "splot/rect.h"

namespace splot {

/**
 * @brief Abstract interface for accessing X/Y data series
 *
 * Implementations must provide indexed access to X and Y values,
 * as well as precomputed bounds for efficient auto-scaling.
 *
 * @par Thread Safety
 * Not thread-safe. All access (reads and writes) must be externally
 * synchronized if the data source is shared between threads.
 * In particular, calling mutation methods (pushBack, setData, etc.)
 * concurrently with render() or sample() is undefined behavior.
 * Typical pattern: mutex-guard data updates, or update data only
 * from the render thread (e.g., in the frame callback).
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
   * @brief Get the X/Y values at the given index
   * @param index Index in range [0, size())
   */
  [[nodiscard]] virtual Point2D sample(size_t index) const = 0;

  /**
   * @brief Get the data bounds
   */
  [[nodiscard]] virtual RectF bounds() const = 0;

  [[nodiscard]] virtual bool isXMonotonic() const = 0;

  /**
   * @brief Mutation version counter
   *
   * Incremented on every data modification. Used by PlotCurve to detect
   * when its float cache needs rebuilding, even when size and first/last
   * X values happen to remain the same.
   */
  [[nodiscard]] virtual uint64_t version() const = 0;
};

/**
 * @brief Concrete implementation that owns X/Y data in deques
 *
 * This is the simplest and most common implementation. It stores
 * data in std::deque<double> and maintains incremental bounds.
 *
 * @par Thread Safety
 * Not thread-safe. If feeding data from a background thread
 * (e.g., network/sensor input), guard all mutations with a mutex
 * or queue updates to the render thread. The version() counter
 * is not atomic — concurrent reads/writes are undefined behavior.
 */
class VectorSeriesData : public PlotSeriesData {
public:
  /**
   * @brief Construct empty series
   */
  VectorSeriesData();

  /**
   * @brief Construct with data from vectors
   * @param x X values
   * @param y Y values (must be same size as x)
   */
  VectorSeriesData(const std::vector<double>& x, const std::vector<double>& y);

  /**
   * @brief Set data (moves ownership of deques)
   * @param x X values
   * @param y Y values (must be same size as x)
   */
  void setData(std::deque<double>&& x, std::deque<double>&& y);

  /**
   * @brief Set data from vectors (copies into internal storage)
   * @param x X values
   * @param y Y values (must be same size as x)
   */
  void setData(const std::vector<double>& x, const std::vector<double>& y);

  /**
   * @brief Append a single point
   * @param x X value
   * @param y Y value
   */
  void pushBack(double x, double y);

  void pushBack(Point2D point) {
    pushBack(point.x, point.y);
  }

  // more efficient batch append
  void pushBatch(const std::vector<Point2D>& points);

  // pop from the front of the queue
  void popFront(size_t count = 1);

  [[nodiscard]] bool isXMonotonic() const override;

  /**
   * @brief Clear all data
   */
  void clear();

  // PlotSeriesData interface
  [[nodiscard]] size_t size() const override;
  [[nodiscard]] Point2D sample(size_t index) const override;
  [[nodiscard]] RectF bounds() const override;
  [[nodiscard]] uint64_t version() const override {
    return version_;
  }

private:
  std::deque<double> x_;
  std::deque<double> y_;

  // Cached bounds (recomputed when data changes)
  mutable bool bounds_dirty_ = true;
  mutable RectF cached_bounds_;

  // Monotonicity tracking: count of positions where x[i] < x[i-1]
  size_t monotonic_violations_ = 0;

  // Mutation version counter: incremented on every data change
  uint64_t version_ = 0;

  void updateBounds() const;
  void recomputeMonotonicity();
};

}  // namespace splot
