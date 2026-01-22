/**
 * @file visual_regression_runner.cpp
 * @brief Visual regression test runner
 *
 * Discovers and runs visual tests, compares outputs against reference images,
 * and generates an HTML report.
 *
 * Usage:
 *   ./visual_regression_tests                    # Run all tests
 *   ./visual_regression_tests --update-baseline  # Regenerate reference images
 *   ./visual_regression_tests --filter lines     # Run only tests matching "lines"
 *   ./visual_regression_tests --output-dir /tmp  # Custom report output directory
 */

#include "html_report.h"
#include "image_compare.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

struct TestConfig {
  std::string name;
  std::string description;
  std::string executable;
  std::string output_file;
  std::string reference_file;
  int width = 800;
  int height = 600;
  double ssim_threshold = 0.99;
  json parameters;
};

struct RunnerConfig {
  fs::path config_dir;
  fs::path reference_dir;
  fs::path output_dir;
  fs::path report_path;
  std::string filter;
  bool update_baseline = false;
  bool verbose = false;
};

RunnerConfig g_config;

void printUsage(const char* program) {
  std::printf("Usage: %s [options]\n", program);
  std::printf("\nOptions:\n");
  std::printf("  --update-baseline    Regenerate reference images from current output\n");
  std::printf("  --filter <pattern>   Only run tests whose name contains <pattern>\n");
  std::printf("  --output-dir <dir>   Directory for test outputs and report\n");
  std::printf("  --verbose            Print detailed output\n");
  std::printf("  --help               Show this help message\n");
}

bool parseArgs(int argc, char* argv[]) {
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];

    if (arg == "--help" || arg == "-h") {
      printUsage(argv[0]);
      std::exit(0);
    } else if (arg == "--update-baseline") {
      g_config.update_baseline = true;
    } else if (arg == "--verbose" || arg == "-v") {
      g_config.verbose = true;
    } else if (arg == "--filter" && i + 1 < argc) {
      g_config.filter = argv[++i];
    } else if (arg == "--output-dir" && i + 1 < argc) {
      g_config.output_dir = argv[++i];
    } else {
      std::fprintf(stderr, "Unknown argument: %s\n", arg.c_str());
      printUsage(argv[0]);
      return false;
    }
  }
  return true;
}

std::vector<TestConfig> discoverTests() {
  std::vector<TestConfig> tests;

  if (!fs::exists(g_config.config_dir)) {
    std::fprintf(stderr, "Config directory not found: %s\n", g_config.config_dir.string().c_str());
    return tests;
  }

  for (const auto& entry : fs::directory_iterator(g_config.config_dir)) {
    if (entry.path().extension() != ".json") {
      continue;
    }

    std::ifstream file(entry.path());
    if (!file) {
      std::fprintf(stderr, "Failed to open config: %s\n", entry.path().string().c_str());
      continue;
    }

    try {
      json j = json::parse(file);

      TestConfig test;
      test.name = j.value("name", entry.path().stem().string());
      test.description = j.value("description", "");
      test.executable = j.value("executable", "test_visual_" + test.name);
      test.output_file = j.value("output", test.name + ".png");
      test.reference_file = j.value("reference", test.name + ".png");
      test.ssim_threshold = j.value("ssim_threshold", 0.99);

      if (j.contains("resolution")) {
        test.width = j["resolution"].value("width", 800);
        test.height = j["resolution"].value("height", 600);
      }

      if (j.contains("parameters")) {
        test.parameters = j["parameters"];
      }

      tests.push_back(test);

    } catch (const json::exception& e) {
      std::fprintf(stderr, "Failed to parse config %s: %s\n", entry.path().string().c_str(),
                   e.what());
    }
  }

  // Sort by name for consistent ordering
  std::sort(tests.begin(), tests.end(),
            [](const TestConfig& a, const TestConfig& b) { return a.name < b.name; });

  return tests;
}

bool runTestExecutable(const TestConfig& test, const fs::path& output_path) {
  // Build command line
  // The test executable takes: --output <path> --width <w> --height <h> --config <json>
  fs::path exe_path = g_config.output_dir.parent_path() / test.executable;

  // Try common locations for the executable
  std::vector<fs::path> search_paths = {
    exe_path,
    g_config.output_dir / test.executable,
    g_config.output_dir / ".." / test.executable,
    fs::path(".") / test.executable,
  };

  fs::path found_exe;
  for (const auto& p : search_paths) {
    if (fs::exists(p)) {
      found_exe = p;
      break;
    }
  }

  if (found_exe.empty()) {
    std::fprintf(stderr, "  Executable not found: %s\n", test.executable.c_str());
    return false;
  }

  // Build command
  std::string cmd = found_exe.string();
  cmd += " --output \"" + output_path.string() + "\"";
  cmd += " --width " + std::to_string(test.width);
  cmd += " --height " + std::to_string(test.height);

  // Pass parameters as JSON string if present
  if (!test.parameters.empty()) {
    std::string params_str = test.parameters.dump();
    // Escape for shell
    for (size_t i = 0; i < params_str.size(); ++i) {
      if (params_str[i] == '"') {
        params_str.insert(i, "\\");
        ++i;
      }
    }
    cmd += " --params \"" + params_str + "\"";
  }

  if (g_config.verbose) {
    std::printf("  Running: %s\n", cmd.c_str());
  }

  int ret = std::system(cmd.c_str());
  return ret == 0;
}

splot::test::TestResult runTest(const TestConfig& test) {
  splot::test::TestResult result;
  result.name = test.name;
  result.description = test.description;
  result.threshold = test.ssim_threshold;

  if (g_config.verbose) {
    std::printf("Running test: %s\n", test.name.c_str());
  }

  // Paths
  fs::path output_path = g_config.output_dir / test.output_file;
  fs::path reference_path = g_config.reference_dir / test.reference_file;

  // Run the test executable
  if (!runTestExecutable(test, output_path)) {
    result.error_message = "Failed to run test executable: " + test.executable;
    return result;
  }

  // Load actual image
  splot::test::Image actual = splot::test::Image::loadPNG(output_path.string());
  if (!actual.valid()) {
    result.error_message = "Failed to load output image: " + output_path.string();
    return result;
  }

  // Store actual image PNG for report
  std::ifstream actual_file(output_path, std::ios::binary);
  if (actual_file) {
    result.actual_png = std::vector<uint8_t>(std::istreambuf_iterator<char>(actual_file),
                                             std::istreambuf_iterator<char>());
  }

  // Update baseline mode
  if (g_config.update_baseline) {
    fs::create_directories(reference_path.parent_path());
    fs::copy_file(output_path, reference_path, fs::copy_options::overwrite_existing);
    std::printf("  Updated baseline: %s\n", reference_path.string().c_str());
    result.passed = true;
    result.ssim = 1.0;
    result.reference_png = result.actual_png;
    return result;
  }

  // Load reference image
  if (!fs::exists(reference_path)) {
    result.error_message = "Reference image not found: " + reference_path.string();
    result.error_message += "\nRun with --update-baseline to create it.";
    return result;
  }

  splot::test::Image reference = splot::test::Image::loadPNG(reference_path.string());
  if (!reference.valid()) {
    result.error_message = "Failed to load reference image: " + reference_path.string();
    return result;
  }

  // Store reference image PNG for report
  std::ifstream ref_file(reference_path, std::ios::binary);
  if (ref_file) {
    result.reference_png = std::vector<uint8_t>(std::istreambuf_iterator<char>(ref_file),
                                                std::istreambuf_iterator<char>());
  }

  // Compare images
  splot::test::CompareResult compare =
      splot::test::compareImages(actual, reference, test.ssim_threshold);

  result.passed = compare.passed;
  result.ssim = compare.ssim;
  result.diff_pixels = compare.diff_pixels;
  result.error_message = compare.error_message;
  result.diff_png = compare.diff_image_png;

  if (g_config.verbose) {
    std::printf("  SSIM: %.4f (threshold: %.4f) - %s\n", result.ssim, result.threshold,
                result.passed ? "PASSED" : "FAILED");
  }

  return result;
}

}  // namespace

int main(int argc, char* argv[]) {
  // Determine paths relative to executable
  fs::path exe_path = fs::canonical(argv[0]).parent_path();

  // Default paths - assumes build directory structure
  // tests/visual_regression_tests executable is in build/tests/visual/
  // Reference data is in source tree: tests/data/visual/
  g_config.output_dir = exe_path / "visual_output";
  g_config.report_path = g_config.output_dir / "report.html";

  // Find source directory by looking for tests/data/visual/config
  fs::path source_root = exe_path;
  for (int i = 0; i < 5; ++i) {  // Look up to 5 levels
    if (fs::exists(source_root / "tests" / "data" / "visual" / "config")) {
      break;
    }
    source_root = source_root.parent_path();
  }

  g_config.config_dir = source_root / "tests" / "data" / "visual" / "config";
  g_config.reference_dir = source_root / "tests" / "data" / "visual" / "reference";

  // Parse command line
  if (!parseArgs(argc, argv)) {
    return 2;
  }

  // Create output directory
  fs::create_directories(g_config.output_dir);

  std::printf("Visual Regression Test Runner\n");
  std::printf("=============================\n");
  std::printf("Config dir:    %s\n", g_config.config_dir.string().c_str());
  std::printf("Reference dir: %s\n", g_config.reference_dir.string().c_str());
  std::printf("Output dir:    %s\n", g_config.output_dir.string().c_str());

  if (g_config.update_baseline) {
    std::printf("Mode: UPDATE BASELINE\n");
  }
  if (!g_config.filter.empty()) {
    std::printf("Filter: %s\n", g_config.filter.c_str());
  }
  std::printf("\n");

  // Discover tests
  std::vector<TestConfig> tests = discoverTests();

  if (tests.empty()) {
    std::fprintf(stderr, "No tests found in %s\n", g_config.config_dir.string().c_str());
    return 2;
  }

  // Apply filter
  if (!g_config.filter.empty()) {
    tests.erase(std::remove_if(tests.begin(), tests.end(),
                               [](const TestConfig& t) {
                                 return t.name.find(g_config.filter) == std::string::npos;
                               }),
                tests.end());

    if (tests.empty()) {
      std::fprintf(stderr, "No tests match filter: %s\n", g_config.filter.c_str());
      return 2;
    }
  }

  std::printf("Running %zu test(s)...\n\n", tests.size());

  // Run tests and collect results
  splot::test::HtmlReport report;
  int passed = 0;
  int failed = 0;

  for (const auto& test : tests) {
    splot::test::TestResult result = runTest(test);
    report.addResult(result);

    if (result.passed) {
      std::printf("[PASS] %s (SSIM: %.4f)\n", test.name.c_str(), result.ssim);
      ++passed;
    } else {
      std::printf("[FAIL] %s - %s\n", test.name.c_str(), result.error_message.c_str());
      ++failed;
    }
  }

  // Generate report
  std::printf("\n");
  std::printf("Results: %d passed, %d failed, %zu total\n", passed, failed, tests.size());

  if (report.save(g_config.report_path.string())) {
    std::printf("Report: %s\n", g_config.report_path.string().c_str());
  } else {
    std::fprintf(stderr, "Failed to save report\n");
  }

  return (failed > 0) ? 1 : 0;
}
