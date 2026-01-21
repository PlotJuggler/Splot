/**
 * @file test_tick_label_formatter.cpp
 * @brief Unit tests for TickLabelFormatter classes
 *
 * Tests cover:
 * - Integer formatting (0, 10, 100, -50)
 * - Decimal formatting (0.5, 1.25, -0.75)
 * - No trailing zeros (1.5 not "1.50", 2 not "2.0")
 * - Scientific notation for very large/small values
 * - Near-zero values display as "0"
 * - Clone functionality
 */

// Required for M_PI on MSVC
#define _USE_MATH_DEFINES
#include <cmath>

#include <gtest/gtest.h>
#include <splot/tick_label_formatter.h>

using namespace splot;

// =============================================================================
// Integer Formatting Tests
// =============================================================================

TEST(NumericFormatter, IntegerZero) {
  NumericFormatter formatter;
  EXPECT_EQ(formatter.format(0.0), "0");
}

TEST(NumericFormatter, PositiveIntegers) {
  NumericFormatter formatter;
  EXPECT_EQ(formatter.format(10.0), "10");
  EXPECT_EQ(formatter.format(100.0), "100");
  EXPECT_EQ(formatter.format(1.0), "1");
  EXPECT_EQ(formatter.format(42.0), "42");
  EXPECT_EQ(formatter.format(1000.0), "1000");
}

TEST(NumericFormatter, NegativeIntegers) {
  NumericFormatter formatter;
  EXPECT_EQ(formatter.format(-50.0), "-50");
  EXPECT_EQ(formatter.format(-1.0), "-1");
  EXPECT_EQ(formatter.format(-100.0), "-100");
  EXPECT_EQ(formatter.format(-999.0), "-999");
}

// =============================================================================
// Decimal Formatting Tests
// =============================================================================

TEST(NumericFormatter, SimpleDecimals) {
  NumericFormatter formatter;
  EXPECT_EQ(formatter.format(0.5), "0.5");
  EXPECT_EQ(formatter.format(1.25), "1.25");
  EXPECT_EQ(formatter.format(3.14159), "3.14159");
}

TEST(NumericFormatter, NegativeDecimals) {
  NumericFormatter formatter;
  EXPECT_EQ(formatter.format(-0.75), "-0.75");
  EXPECT_EQ(formatter.format(-2.5), "-2.5");
  EXPECT_EQ(formatter.format(-0.125), "-0.125");
}

// =============================================================================
// No Trailing Zeros Tests
// =============================================================================

TEST(NumericFormatter, NoTrailingZerosAfterDecimal) {
  NumericFormatter formatter;

  // 1.5 should not be "1.50" or "1.500"
  std::string result = formatter.format(1.5);
  EXPECT_EQ(result, "1.5");
  EXPECT_TRUE(result.find("1.50") == std::string::npos);

  // 2.25 should not have trailing zeros
  result = formatter.format(2.25);
  EXPECT_EQ(result, "2.25");
}

TEST(NumericFormatter, IntegersNoDecimalPoint) {
  NumericFormatter formatter;

  // 2 should not be "2.0" or "2.00"
  std::string result = formatter.format(2.0);
  EXPECT_EQ(result, "2");
  EXPECT_TRUE(result.find('.') == std::string::npos);

  result = formatter.format(10.0);
  EXPECT_EQ(result, "10");
  EXPECT_TRUE(result.find('.') == std::string::npos);
}

// =============================================================================
// Scientific Notation Tests
// =============================================================================

TEST(NumericFormatter, VerySmallValuesUseScientific) {
  NumericFormatter formatter;

  // Values smaller than 0.001 should use scientific notation
  std::string result = formatter.format(0.0001);
  EXPECT_TRUE(result.find('e') != std::string::npos || result.find('E') != std::string::npos)
      << "Expected scientific notation for 0.0001, got: " << result;

  result = formatter.format(1e-6);
  EXPECT_TRUE(result.find('e') != std::string::npos || result.find('E') != std::string::npos)
      << "Expected scientific notation for 1e-6, got: " << result;

  result = formatter.format(-5e-8);
  EXPECT_TRUE(result.find('e') != std::string::npos || result.find('E') != std::string::npos)
      << "Expected scientific notation for -5e-8, got: " << result;
}

TEST(NumericFormatter, VeryLargeValuesUseScientific) {
  NumericFormatter formatter;

  // Values larger than 1e6 should use scientific notation
  std::string result = formatter.format(1e7);
  EXPECT_TRUE(result.find('e') != std::string::npos || result.find('E') != std::string::npos)
      << "Expected scientific notation for 1e7, got: " << result;

  result = formatter.format(1e10);
  EXPECT_TRUE(result.find('e') != std::string::npos || result.find('E') != std::string::npos)
      << "Expected scientific notation for 1e10, got: " << result;

  result = formatter.format(-2.5e9);
  EXPECT_TRUE(result.find('e') != std::string::npos || result.find('E') != std::string::npos)
      << "Expected scientific notation for -2.5e9, got: " << result;
}

TEST(NumericFormatter, BorderlineValuesNoScientific) {
  NumericFormatter formatter;

  // Values in the normal range should NOT use scientific notation
  std::string result = formatter.format(0.001);
  EXPECT_TRUE(result.find('e') == std::string::npos && result.find('E') == std::string::npos)
      << "Did not expect scientific notation for 0.001, got: " << result;

  result = formatter.format(999999.0);
  EXPECT_TRUE(result.find('e') == std::string::npos && result.find('E') == std::string::npos)
      << "Did not expect scientific notation for 999999, got: " << result;
}

// =============================================================================
// Near-Zero Values Tests
// =============================================================================

TEST(NumericFormatter, NearZeroDisplaysAsZero) {
  NumericFormatter formatter;

  // Very small values close to zero should display as "0"
  EXPECT_EQ(formatter.format(1e-15), "0");
  EXPECT_EQ(formatter.format(-1e-15), "0");
  EXPECT_EQ(formatter.format(1e-14), "0");
  EXPECT_EQ(formatter.format(-5e-16), "0");
}

TEST(NumericFormatter, SmallButSignificantNotZero) {
  NumericFormatter formatter;

  // Values that are small but significant should NOT be "0"
  std::string result = formatter.format(1e-10);
  EXPECT_NE(result, "0") << "1e-10 should not display as zero";

  result = formatter.format(1e-6);
  EXPECT_NE(result, "0") << "1e-6 should not display as zero";
}

// =============================================================================
// Clone Functionality Tests
// =============================================================================

TEST(NumericFormatter, CloneReturnsEquivalentFormatter) {
  NumericFormatter formatter;
  auto cloned = formatter.clone();

  ASSERT_NE(cloned, nullptr);

  // Cloned formatter should produce same results
  EXPECT_EQ(cloned->format(0.0), formatter.format(0.0));
  EXPECT_EQ(cloned->format(42.5), formatter.format(42.5));
  EXPECT_EQ(cloned->format(-100.0), formatter.format(-100.0));
  EXPECT_EQ(cloned->format(1e-6), formatter.format(1e-6));
  EXPECT_EQ(cloned->format(1e10), formatter.format(1e10));
}

TEST(NumericFormatter, CloneIsIndependent) {
  NumericFormatter formatter;
  auto cloned = formatter.clone();

  // Cloned formatter is a different object
  EXPECT_NE(cloned.get(), &formatter);
}

// =============================================================================
// Edge Cases Tests
// =============================================================================

TEST(NumericFormatter, SpecialValues) {
  NumericFormatter formatter;

  // Test handling of special floating point values
  // These should produce some reasonable string (not crash)
  std::string result = formatter.format(std::numeric_limits<double>::infinity());
  EXPECT_FALSE(result.empty());

  result = formatter.format(-std::numeric_limits<double>::infinity());
  EXPECT_FALSE(result.empty());

  result = formatter.format(std::numeric_limits<double>::quiet_NaN());
  EXPECT_FALSE(result.empty());
}

TEST(NumericFormatter, MaxAndMinDouble) {
  NumericFormatter formatter;

  // Very large values should use scientific notation
  std::string result = formatter.format(std::numeric_limits<double>::max());
  EXPECT_FALSE(result.empty());
  EXPECT_TRUE(result.find('e') != std::string::npos || result.find('E') != std::string::npos);

  result = formatter.format(std::numeric_limits<double>::min());
  EXPECT_FALSE(result.empty());
}

// =============================================================================
// Precision Tests
// =============================================================================

TEST(NumericFormatter, ReasonablePrecision) {
  NumericFormatter formatter;

  // Should not produce excessively long strings for normal values
  std::string result = formatter.format(1.0 / 3.0);
  EXPECT_LE(result.length(), 15u) << "Too many digits for 1/3: " << result;

  result = formatter.format(M_PI);
  EXPECT_LE(result.length(), 15u) << "Too many digits for pi: " << result;
}

TEST(NumericFormatter, ExactRepresentableDecimals) {
  NumericFormatter formatter;

  // Values that can be exactly represented should format cleanly
  EXPECT_EQ(formatter.format(0.25), "0.25");
  EXPECT_EQ(formatter.format(0.125), "0.125");
  EXPECT_EQ(formatter.format(0.0625), "0.0625");
}
