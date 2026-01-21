/**
 * @file tick_label_formatter.cpp
 * @brief Implementation of TickLabelFormatter classes
 */

#include <splot/tick_label_formatter.h>

#include <cmath>
#include <cstdio>
#include <cstring>

namespace splot {

std::string NumericFormatter::format(double value) const {
  // Handle special cases
  if (std::isnan(value)) {
    return "NaN";
  }
  if (std::isinf(value)) {
    return value > 0 ? "Inf" : "-Inf";
  }

  // Treat near-zero values as zero (avoids "-0" and tiny noise)
  constexpr double kZeroThreshold = 1e-13;
  if (std::abs(value) <= kZeroThreshold) {
    return "0";
  }

  const double absValue = std::abs(value);

  // Buffer for formatting
  char buffer[64];

  // Use scientific notation for very large or very small values
  constexpr double kScientificLowerBound = 0.001;
  constexpr double kScientificUpperBound = 1e6;

  if (absValue < kScientificLowerBound || absValue >= kScientificUpperBound) {
    // Scientific notation - explicitly use %e format to ensure scientific notation
    std::snprintf(buffer, sizeof(buffer), "%.6e", value);
  } else {
    // Check if value is effectively an integer
    double intpart;
    if (std::modf(value, &intpart) == 0.0 && absValue < 1e15) {
      // Format as integer (no decimal point)
      std::snprintf(buffer, sizeof(buffer), "%.0f", value);
    } else {
      // Format with enough precision, then trim trailing zeros
      std::snprintf(buffer, sizeof(buffer), "%.10g", value);
    }
  }

  std::string result(buffer);

  // Remove trailing zeros after decimal point (if present)
  size_t dotPos = result.find('.');
  if (dotPos != std::string::npos) {
    // Check if there's no exponent (e or E)
    size_t expPos = result.find_first_of("eE");
    if (expPos == std::string::npos) {
      // No exponent: trim trailing zeros
      size_t lastNonZero = result.find_last_not_of('0');
      if (lastNonZero != std::string::npos && lastNonZero > dotPos) {
        result.erase(lastNonZero + 1);
      }
      // Remove decimal point if nothing after it
      if (result.back() == '.') {
        result.pop_back();
      }
    } else {
      // Has exponent: trim zeros between decimal and exponent
      size_t lastNonZero = result.find_last_not_of('0', expPos - 1);
      if (lastNonZero != std::string::npos && lastNonZero > dotPos) {
        std::string mantissa = result.substr(0, lastNonZero + 1);
        std::string exponent = result.substr(expPos);
        // Remove decimal point if nothing after it
        if (mantissa.back() == '.') {
          mantissa.pop_back();
        }
        result = mantissa + exponent;
      }
    }
  }

  return result;
}

std::unique_ptr<TickLabelFormatter> NumericFormatter::clone() const {
  return std::make_unique<NumericFormatter>();
}

}  // namespace splot
