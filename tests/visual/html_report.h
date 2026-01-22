/**
 * @file html_report.h
 * @brief HTML report generator for visual regression tests
 *
 * Generates a single HTML file with embedded images (base64) showing
 * test results with side-by-side comparison for failures.
 */

#ifndef SPLOT_TEST_HTML_REPORT_H
#define SPLOT_TEST_HTML_REPORT_H

#include "image_compare.h"

#include <string>
#include <vector>

namespace splot::test {

/**
 * @brief Result of a single visual test
 */
struct TestResult {
  std::string name;           ///< Test name
  std::string description;    ///< Test description
  bool passed = false;        ///< Whether the test passed
  double ssim = 0.0;          ///< SSIM score
  double threshold = 0.99;    ///< SSIM threshold used
  int diff_pixels = 0;        ///< Number of different pixels
  std::string error_message;  ///< Error message if failed

  /// Reference image PNG data (for embedding in HTML)
  std::vector<uint8_t> reference_png;

  /// Actual image PNG data
  std::vector<uint8_t> actual_png;

  /// Diff image PNG data
  std::vector<uint8_t> diff_png;
};

/**
 * @brief HTML report generator
 */
class HtmlReport {
public:
  HtmlReport();

  /**
   * @brief Add a test result to the report
   */
  void addResult(const TestResult& result);

  /**
   * @brief Generate HTML report and save to file
   *
   * @param path Output file path
   * @return true if successfully written
   */
  [[nodiscard]] bool save(const std::string& path) const;

  /**
   * @brief Generate HTML report as string
   */
  [[nodiscard]] std::string generate() const;

  /**
   * @brief Get number of passed tests
   */
  [[nodiscard]] int passedCount() const;

  /**
   * @brief Get number of failed tests
   */
  [[nodiscard]] int failedCount() const;

  /**
   * @brief Get total number of tests
   */
  [[nodiscard]] int totalCount() const {
    return static_cast<int>(results_.size());
  }

private:
  std::vector<TestResult> results_;

  static std::string base64Encode(const std::vector<uint8_t>& data);
  static std::string escapeHtml(const std::string& text);
  static std::string getCurrentTimestamp();
};

}  // namespace splot::test

#endif  // SPLOT_TEST_HTML_REPORT_H
