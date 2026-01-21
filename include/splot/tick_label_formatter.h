/**
 * @file tick_label_formatter.h
 * @brief Abstract base and numeric implementation for tick label formatting
 */

#pragma once

#include <memory>
#include <string>

namespace splot {

/**
 * @brief Abstract base class for formatting tick values to text
 *
 * Derive from this class to implement custom formatting (e.g., date/time).
 */
class TickLabelFormatter {
public:
  TickLabelFormatter() = default;
  virtual ~TickLabelFormatter() = default;
  TickLabelFormatter(const TickLabelFormatter&) = default;
  TickLabelFormatter& operator=(const TickLabelFormatter&) = default;
  TickLabelFormatter(TickLabelFormatter&&) = default;
  TickLabelFormatter& operator=(TickLabelFormatter&&) = default;

  /**
   * @brief Format a tick value to a display string
   *
   * @param value The tick value in data coordinates
   * @return Formatted string for display
   */
  [[nodiscard]] virtual std::string format(double value) const = 0;

  /**
   * @brief Create a clone of this formatter
   */
  [[nodiscard]] virtual std::unique_ptr<TickLabelFormatter> clone() const = 0;
};

/**
 * @brief Default numeric formatter for tick labels
 *
 * Formats numbers with automatic precision:
 * - Integers displayed without decimal point
 * - Decimals with minimal trailing zeros
 * - Scientific notation for very large/small values
 */
class NumericFormatter : public TickLabelFormatter {
public:
  [[nodiscard]] std::string format(double value) const override;
  [[nodiscard]] std::unique_ptr<TickLabelFormatter> clone() const override;
};

}  // namespace splot
