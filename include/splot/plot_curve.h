/**
 * @file plot_curve.h
 * @brief Template PlotCurve with typed data ownership
 *
 * PlotCurve<DataT> inherits from PlotCurveBase and adds typed ownership
 * of the data source. The default template parameter is VectorSeriesData,
 * so most users just write `PlotCurve<>` or `PlotCurve curve;`.
 */

#pragma once

#include "splot/plot_curve_base.h"
#include "splot/plot_series_data.h"

#include <cassert>
#include <memory>

namespace splot {

/**
 * @brief High-level curve class with typed data access
 *
 * @tparam DataT Concrete PlotSeriesData type (default: VectorSeriesData)
 *
 * Example usage:
 * @code
 * PlotCurve curve;  // uses VectorSeriesData by default
 * curve.data().pushBack(1.0, 2.0);
 * curve.setColor(Color::rgb(0.2F, 0.6F, 1.0F));
 * plot.attachCurve(&curve);
 * @endcode
 */
template <typename DataT = VectorSeriesData>
class PlotCurve : public PlotCurveBase {
public:
  /**
   * @brief Default constructor — creates an empty DataT
   */
  PlotCurve() : data_(std::make_unique<DataT>()) {
    setDataSource(data_.get());
  }

  /**
   * @brief Construct with existing data (takes ownership)
   * @param data Data source (must not be null)
   */
  explicit PlotCurve(std::unique_ptr<DataT> data) : data_(std::move(data)) {
    assert(data_ != nullptr && "Data cannot be null");
    setDataSource(data_.get());
  }

  /**
   * @brief Typed mutable access to the data source
   */
  [[nodiscard]] DataT& data() {
    return *data_;
  }

  /**
   * @brief Typed const access to the data source
   */
  [[nodiscard]] const DataT& data() const {
    return *data_;
  }

  /**
   * @brief Replace the data source
   * @param new_data New data (takes ownership, must not be null)
   */
  void setData(std::unique_ptr<DataT> new_data) {
    assert(new_data != nullptr && "Data cannot be null");
    data_ = std::move(new_data);
    setDataSource(data_.get());
  }

private:
  std::unique_ptr<DataT> data_;
};

// Deduction guide: PlotCurve(std::unique_ptr<T>) deduces PlotCurve<T>
template <typename DataT>
PlotCurve(std::unique_ptr<DataT>) -> PlotCurve<DataT>;

}  // namespace splot
