/**
 * @file html_report.cpp
 * @brief HTML report generator implementation
 */

#include "html_report.h"

#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace splot::test {

HtmlReport::HtmlReport() = default;

void HtmlReport::addResult(const TestResult& result) {
  results_.push_back(result);
}

int HtmlReport::passedCount() const {
  int count = 0;
  for (const auto& r : results_) {
    if (r.passed) {
      ++count;
    }
  }
  return count;
}

int HtmlReport::failedCount() const {
  int count = 0;
  for (const auto& r : results_) {
    if (!r.passed) {
      ++count;
    }
  }
  return count;
}

std::string HtmlReport::base64Encode(const std::vector<uint8_t>& data) {
  static const char* chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                             "abcdefghijklmnopqrstuvwxyz"
                             "0123456789+/";

  std::string result;
  result.reserve(((data.size() + 2) / 3) * 4);

  for (size_t i = 0; i < data.size(); i += 3) {
    const uint32_t b0 = data[i];
    const uint32_t b1 = (i + 1 < data.size()) ? data[i + 1] : 0;
    const uint32_t b2 = (i + 2 < data.size()) ? data[i + 2] : 0;

    const uint32_t triple = (b0 << 16) | (b1 << 8) | b2;

    result.push_back(chars[(triple >> 18) & 0x3F]);
    result.push_back(chars[(triple >> 12) & 0x3F]);
    result.push_back((i + 1 < data.size()) ? chars[(triple >> 6) & 0x3F] : '=');
    result.push_back((i + 2 < data.size()) ? chars[triple & 0x3F] : '=');
  }

  return result;
}

std::string HtmlReport::escapeHtml(const std::string& text) {
  std::string result;
  result.reserve(text.size());

  for (char c : text) {
    switch (c) {
      case '&':
        result += "&amp;";
        break;
      case '<':
        result += "&lt;";
        break;
      case '>':
        result += "&gt;";
        break;
      case '"':
        result += "&quot;";
        break;
      case '\'':
        result += "&#39;";
        break;
      default:
        result.push_back(c);
    }
  }

  return result;
}

std::string HtmlReport::getCurrentTimestamp() {
  auto now = std::chrono::system_clock::now();
  auto time_t_now = std::chrono::system_clock::to_time_t(now);

  std::tm tm_buf{};
#ifdef _WIN32
  localtime_s(&tm_buf, &time_t_now);
#else
  localtime_r(&time_t_now, &tm_buf);
#endif
  std::ostringstream oss;
  oss << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S");
  return oss.str();
}

std::string HtmlReport::generate() const {
  std::ostringstream html;

  // HTML header with embedded CSS
  html << R"(<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Visual Regression Report - )"
       << getCurrentTimestamp() << R"(</title>
    <style>
        * { box-sizing: border-box; margin: 0; padding: 0; }
        body {
            font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif;
            line-height: 1.6;
            color: #333;
            background: #f5f5f5;
            padding: 20px;
        }
        .container { max-width: 1400px; margin: 0 auto; }
        h1 {
            font-size: 24px;
            margin-bottom: 20px;
            color: #222;
        }
        .summary {
            display: flex;
            gap: 20px;
            margin-bottom: 30px;
            padding: 20px;
            background: white;
            border-radius: 8px;
            box-shadow: 0 1px 3px rgba(0,0,0,0.1);
        }
        .summary-item {
            padding: 10px 20px;
            border-radius: 6px;
            font-weight: 600;
        }
        .summary-passed {
            background: #d4edda;
            color: #155724;
        }
        .summary-failed {
            background: #f8d7da;
            color: #721c24;
        }
        .summary-total {
            background: #e2e3e5;
            color: #383d41;
        }
        .test {
            margin-bottom: 20px;
            background: white;
            border-radius: 8px;
            box-shadow: 0 1px 3px rgba(0,0,0,0.1);
            overflow: hidden;
        }
        .test-header {
            padding: 15px 20px;
            display: flex;
            justify-content: space-between;
            align-items: center;
            border-bottom: 1px solid #eee;
        }
        .test-name {
            font-size: 18px;
            font-weight: 600;
        }
        .test-status {
            padding: 4px 12px;
            border-radius: 4px;
            font-size: 14px;
            font-weight: 600;
        }
        .status-passed {
            background: #d4edda;
            color: #155724;
        }
        .status-failed {
            background: #f8d7da;
            color: #721c24;
        }
        .test-body { padding: 20px; }
        .test-info {
            margin-bottom: 15px;
            font-size: 14px;
            color: #666;
        }
        .test-info span {
            margin-right: 20px;
        }
        .test-error {
            padding: 10px 15px;
            background: #fff3cd;
            border-left: 4px solid #ffc107;
            margin-bottom: 15px;
            font-size: 14px;
        }
        .images {
            display: grid;
            grid-template-columns: repeat(3, 1fr);
            gap: 15px;
        }
        .image-container {
            text-align: center;
        }
        .image-container h4 {
            margin-bottom: 10px;
            font-size: 14px;
            color: #666;
        }
        .image-container img {
            max-width: 100%;
            height: auto;
            border: 1px solid #ddd;
            border-radius: 4px;
        }
        details {
            margin-top: 30px;
        }
        summary {
            cursor: pointer;
            padding: 15px 20px;
            background: white;
            border-radius: 8px;
            box-shadow: 0 1px 3px rgba(0,0,0,0.1);
            font-weight: 600;
        }
        summary:hover {
            background: #f9f9f9;
        }
        .passed-tests {
            margin-top: 15px;
        }
        .passed-test-item {
            padding: 10px 20px;
            background: white;
            border-radius: 4px;
            margin-bottom: 5px;
            display: flex;
            justify-content: space-between;
            align-items: center;
        }
        .ssim-score {
            font-family: monospace;
            color: #666;
        }
    </style>
</head>
<body>
    <div class="container">
        <h1>Visual Regression Report</h1>
        <div class="summary">
            <div class="summary-item summary-passed">)"
       << passedCount() << R"( Passed</div>
            <div class="summary-item summary-failed">)"
       << failedCount() << R"( Failed</div>
            <div class="summary-item summary-total">)"
       << totalCount() << R"( Total</div>
        </div>
)";

  // Failed tests first (expanded)
  for (const auto& result : results_) {
    if (result.passed) {
      continue;
    }

    html << R"(        <div class="test">
            <div class="test-header">
                <span class="test-name">)"
         << escapeHtml(result.name) << R"(</span>
                <span class="test-status status-failed">FAILED</span>
            </div>
            <div class="test-body">
                <div class="test-info">
                    <span>SSIM: <strong>)"
         << std::fixed << std::setprecision(4) << result.ssim << R"(</strong></span>
                    <span>Threshold: )"
         << result.threshold << R"(</span>
                    <span>Diff pixels: )"
         << result.diff_pixels << R"(</span>
                </div>
)";

    if (!result.error_message.empty()) {
      html << R"(                <div class="test-error">)" << escapeHtml(result.error_message)
           << R"(</div>
)";
    }

    html << R"(                <div class="images">
                    <div class="image-container">
                        <h4>Reference</h4>
)";
    if (!result.reference_png.empty()) {
      html << R"(                        <img src="data:image/png;base64,)"
           << base64Encode(result.reference_png) << R"(" alt="Reference">
)";
    } else {
      html << R"(                        <p>No reference image</p>
)";
    }

    html << R"(                    </div>
                    <div class="image-container">
                        <h4>Actual</h4>
)";
    if (!result.actual_png.empty()) {
      html << R"(                        <img src="data:image/png;base64,)"
           << base64Encode(result.actual_png) << R"(" alt="Actual">
)";
    } else {
      html << R"(                        <p>No actual image</p>
)";
    }

    html << R"(                    </div>
                    <div class="image-container">
                        <h4>Diff</h4>
)";
    if (!result.diff_png.empty()) {
      html << R"(                        <img src="data:image/png;base64,)"
           << base64Encode(result.diff_png) << R"(" alt="Diff">
)";
    } else {
      html << R"(                        <p>No diff image</p>
)";
    }

    html << R"(                    </div>
                </div>
            </div>
        </div>
)";
  }

  // Passed tests in collapsible section
  if (passedCount() > 0) {
    html << R"(        <details>
            <summary>Passed Tests ()"
         << passedCount() << R"()</summary>
            <div class="passed-tests">
)";

    for (const auto& result : results_) {
      if (!result.passed) {
        continue;
      }

      html << R"(                <div class="passed-test-item">
                    <span>)"
           << escapeHtml(result.name) << R"(</span>
                    <span class="ssim-score">SSIM: )"
           << std::fixed << std::setprecision(4) << result.ssim << R"(</span>
                </div>
)";
    }

    html << R"(            </div>
        </details>
)";
  }

  // Close HTML
  html << R"(    </div>
</body>
</html>
)";

  return html.str();
}

bool HtmlReport::save(const std::string& path) const {
  std::ofstream file(path);
  if (!file) {
    return false;
  }

  file << generate();
  return file.good();
}

}  // namespace splot::test
