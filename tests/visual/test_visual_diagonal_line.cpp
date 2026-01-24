/**
 * @file test_visual_diagonal_line.cpp
 * @brief Analytical test for diagonal line rendering quality
 *
 * Renders a 45-degree diagonal line (2000 points) on a 600x600 canvas
 * using the high-level splot::Plot API, then analytically validates that
 * rendered pixels lie close to the ideal diagonal with no gaps.
 *
 * Two modes:
 * - Raw: All 2000 points rendered without decimation
 * - Decimated: M4 decimation enabled (~3.3 pts/pixel triggers it)
 *
 * Validation:
 * For each row, the test finds the darkest pixel within a search band
 * around the ideal diagonal position. It fails if:
 * - Any row has no dark pixel (gap detected)
 * - The maximum displacement from ideal exceeds the allowed threshold
 *
 * Usage:
 *   ./test_visual_diagonal_line --output /tmp/diag.png
 *   ./test_visual_diagonal_line --output /tmp/diag.png --raw
 *   ./test_visual_diagonal_line --output /tmp/diag.png --max-gap 0 --max-distance 2
 */

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#include <CLI11.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#define SOKOL_IMPL
#define SOKOL_NO_ENTRY
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

// Suppress warnings from stb header (C library)
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wold-style-cast"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wconversion"
#endif
#include "stb_image.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

#include "splot/color.h"
#include "splot/margins.h"
#include "splot/plot.h"
#include "splot/plot_axis.h"
#include "splot/plot_curve.h"
#include "splot/plot_exporter.h"
#include "splot/plot_grid.h"
#include "splot/plot_series_data.h"
#include "splot/range.h"
#include "splot/renderer.h"

namespace {

constexpr int kNumPoints = 2000;
constexpr int kDefaultSize = 600;

// Validation parameters
constexpr int kSearchRadius = 3;         // Pixels to search around ideal position
constexpr uint8_t kDarkThreshold = 200;  // Pixel must be darker than this to count as "line"

struct ValidationResult {
  int gap_count = 0;            // Rows with no dark pixel near the diagonal
  int max_distance = 0;         // Maximum displacement from ideal position
  int worst_gap_row = -1;       // First row with a gap
  int worst_distance_row = -1;  // Row with maximum displacement
};

struct TestState {
  splot::Renderer renderer;
  splot::Plot plot;
  splot::PlotExporter exporter;

  std::unique_ptr<splot::PlotCurve<>> curve;

  std::string output_path;
  int export_width = kDefaultSize;
  int export_height = kDefaultSize;
  int max_allowed_gaps = 0;
  int max_allowed_distance = 2;
  int frame_count = 0;
  bool raw_mode = false;
  bool done = false;
  bool validation_passed = false;
};

TestState g_state;

void renderTestPattern(int canvas_width, int canvas_height) {
  g_state.plot.render(canvas_width, canvas_height);
}

ValidationResult validateDiagonal(const std::string& png_path, int width, int height) {
  ValidationResult result;

  int img_w = 0;
  int img_h = 0;
  int img_channels = 0;
  unsigned char* pixels = stbi_load(png_path.c_str(), &img_w, &img_h, &img_channels, 1);

  if (pixels == nullptr) {
    std::fprintf(stderr, "ERROR: Failed to load image: %s\n", png_path.c_str());
    result.gap_count = height;  // Treat as total failure
    return result;
  }

  if (img_w != width || img_h != height) {
    std::fprintf(stderr, "ERROR: Image size mismatch: expected %dx%d, got %dx%d\n", width, height,
                 img_w, img_h);
    stbi_image_free(pixels);
    result.gap_count = height;
    return result;
  }

  // For each row, check that the diagonal has dark pixels near the ideal position.
  // Ideal diagonal: data is y=x for x in [0,1999], canvas is width x height, margins=0.
  // dataToPixelX: x_data -> x_data / 1999.0 * (width - 1)
  // dataToPixelY: y_data -> (height - 1) - y_data / 1999.0 * (height - 1)
  // For pixel row r (0=top): ideal_col = (height - 1) - r
  // (since pixel_y = (h-1) - pixel_x, so pixel_x = (h-1) - pixel_y = (h-1) - r)

  for (int row = 0; row < height; ++row) {
    int ideal_col = (height - 1) - row;

    int search_min = std::max(0, ideal_col - kSearchRadius);
    int search_max = std::min(width - 1, ideal_col + kSearchRadius);

    uint8_t darkest = 255;
    int darkest_col = ideal_col;

    for (int col = search_min; col <= search_max; ++col) {
      uint8_t val = pixels[row * width + col];
      if (val < darkest) {
        darkest = val;
        darkest_col = col;
      }
    }

    if (darkest >= kDarkThreshold) {
      // Gap: no dark pixel found near the diagonal
      ++result.gap_count;
      if (result.worst_gap_row < 0) {
        result.worst_gap_row = row;
      }
    } else {
      int distance = std::abs(darkest_col - ideal_col);
      if (distance > result.max_distance) {
        result.max_distance = distance;
        result.worst_distance_row = row;
      }
    }
  }

  stbi_image_free(pixels);
  return result;
}

void init() {
  sg_desc desc = {};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  g_state.renderer.init();
  g_state.exporter.setBackgroundColor(splot::Color::white());

  // Generate diagonal data: y = x for x in [0, 1999]
  auto data = std::make_unique<splot::VectorSeriesData>();
  for (int i = 0; i < kNumPoints; ++i) {
    data->pushBack(static_cast<double>(i), static_cast<double>(i));
  }

  g_state.curve = std::make_unique<splot::PlotCurve<>>(std::move(data));
  g_state.curve->setColor(0.0F, 0.0F, 0.0F);
  g_state.curve->setLineWidth(2.0F);
  g_state.curve->setDecimationEnabled(!g_state.raw_mode);

  g_state.plot.init();
  g_state.plot.setMargins(splot::Margins{ 0, 0, 0, 0 });
  g_state.plot.setBackgroundColor(splot::Color::white());
  g_state.plot.setAutoScaleEnabled(false);
  g_state.plot.setXRange(splot::RangeD(0.0, 1999.0));
  g_state.plot.setYRange(splot::RangeD(0.0, 1999.0));
  g_state.plot.xAxis().setVisible(false);
  g_state.plot.yAxis().setVisible(false);
  g_state.plot.grid().setEnabled(false);
  g_state.plot.attachCurve(g_state.curve.get());
}

void frame() {
  g_state.renderer.setClearColor(splot::Color::white());
  g_state.renderer.beginFrame();
  renderTestPattern(sapp_width(), sapp_height());
  g_state.renderer.endFrame();

  ++g_state.frame_count;
  if (g_state.frame_count == 2 && !g_state.done) {
    g_state.done = true;

    bool exported = g_state.exporter.exportPNG(g_state.output_path, g_state.export_width,
                                               g_state.export_height, renderTestPattern);

    if (!exported) {
      std::fprintf(stderr, "FAIL: Failed to export PNG: %s\n", g_state.output_path.c_str());
      sapp_quit();
      return;
    }

    // Analytical validation
    ValidationResult vr =
        validateDiagonal(g_state.output_path, g_state.export_width, g_state.export_height);

    const char* mode = g_state.raw_mode ? "raw" : "decimated";
    std::printf("Diagonal line (%s): gaps=%d, max_distance=%d\n", mode, vr.gap_count,
                vr.max_distance);

    if (vr.gap_count > g_state.max_allowed_gaps) {
      std::fprintf(stderr, "FAIL: %d gaps detected (max allowed: %d). First gap at row %d\n",
                   vr.gap_count, g_state.max_allowed_gaps, vr.worst_gap_row);
      g_state.validation_passed = false;
    } else if (vr.max_distance > g_state.max_allowed_distance) {
      std::fprintf(stderr, "FAIL: max displacement %d px (max allowed: %d). Worst at row %d\n",
                   vr.max_distance, g_state.max_allowed_distance, vr.worst_distance_row);
      g_state.validation_passed = false;
    } else {
      std::printf("PASS\n");
      g_state.validation_passed = true;
    }

    sapp_quit();
  }
}

void cleanup() {
  g_state.plot.detachAllCurves();
  g_state.curve.reset();
  g_state.plot = splot::Plot();
  g_state.renderer.shutdown();
}

void event(const sapp_event* /*e*/) {
}

}  // namespace

int main(int argc, char* argv[]) {
  CLI::App app{ "Analytical test: Diagonal line continuity and accuracy" };

  app.add_option("-o,--output", g_state.output_path, "Output PNG path")->required();
  app.add_option("-w,--width", g_state.export_width, "Export width")->default_val(kDefaultSize);
  app.add_option("--height", g_state.export_height, "Export height")->default_val(kDefaultSize);
  app.add_flag("--raw", g_state.raw_mode, "Disable decimation (raw rendering)");
  app.add_option("--max-gap", g_state.max_allowed_gaps, "Maximum allowed gap rows (default: 0)")
      ->default_val(0);
  app.add_option("--max-distance", g_state.max_allowed_distance,
                 "Maximum allowed pixel displacement from ideal (default: 2)")
      ->default_val(2);

  try {
    app.parse(argc, argv);
  } catch (const CLI::ParseError& e) {
    return app.exit(e);
  }

  sapp_desc desc = {};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = kDefaultSize;
  desc.height = kDefaultSize;
  desc.window_title = "Test: Diagonal Line";
  desc.high_dpi = false;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return g_state.validation_passed ? 0 : 1;
}
