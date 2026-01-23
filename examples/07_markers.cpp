/**
 * @file 07_markers.cpp
 * @brief Debug example for marker rendering - tests all shapes and sizes
 */

// Include CLI11 BEFORE Sokol to avoid macro conflicts
// Suppress deprecation warning for std::wstring_convert used by CLI11
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#include <cli11/CLI11.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
#include <cmath>
#include <cstdio>
#include <string>

#define SOKOL_IMPL
#define SOKOL_NO_ENTRY  // We define our own main() to use CLI11
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/marker_renderer.h"
#include "splot/point.h"
#include "splot/screenshot.h"

struct AppState {
  splot::MarkerRenderer marker_renderer;
  bool screenshot_requested = false;
  std::string screenshot_filename = "markers_debug.png";
  int frame_count = 0;
};

static AppState state;

static void init() {
  sg_desc sg_config = {};
  sg_config.logger.func = slog_func;
  sg_config.environment = sglue_environment();
  sg_setup(sg_config);

  state.marker_renderer.init();
  printf("MarkerRenderer initialized\n");
}

static void frame() {
  state.frame_count++;

  const int width = sapp_width();
  const int height = sapp_height();

  // Begin rendering
  sg_pass_action pass_action = {};
  pass_action.colors[0].load_action = SG_LOADACTION_CLEAR;
  pass_action.colors[0].clear_value.r = 0.1f;
  pass_action.colors[0].clear_value.g = 0.1f;
  pass_action.colors[0].clear_value.b = 0.1f;
  pass_action.colors[0].clear_value.a = 1.0f;

  sg_pass pass = {};
  pass.action = pass_action;
  pass.swapchain = sglue_swapchain();
  sg_begin_pass(pass);

  // Test grid: 6 shapes × 3 sizes = 18 markers
  const splot::MarkerShape shapes[] = { splot::MarkerShape::Circle,  splot::MarkerShape::Square,
                                        splot::MarkerShape::Diamond, splot::MarkerShape::Triangle,
                                        splot::MarkerShape::Cross,   splot::MarkerShape::Plus };

  const float sizes[] = { 8.0f, 16.0f, 32.0f };
  const int num_shapes = 6;
  const int num_sizes = 3;

  // Grid layout: 3 columns (sizes), 6 rows (shapes)
  const float margin = 0.15f;
  const float grid_width = 2.0f - 2.0f * margin;
  const float grid_height = 2.0f - 2.0f * margin;
  const float col_spacing = grid_width / (num_sizes + 1);
  const float row_spacing = grid_height / (num_shapes + 1);

  state.marker_renderer.beginBatch();

  // Draw grid of markers
  for (int row = 0; row < num_shapes; ++row) {
    for (int col = 0; col < num_sizes; ++col) {
      // Position in NDC
      float x_ndc = -1.0f + margin + col_spacing * static_cast<float>(col + 1);
      float y_ndc = 1.0f - margin - row_spacing * static_cast<float>(row + 1);

      // Different color for each shape
      float hue = static_cast<float>(row) / static_cast<float>(num_shapes);
      float r = 0.5f + 0.5f * std::cos(hue * 6.28f);
      float g = 0.5f + 0.5f * std::cos((hue + 0.33f) * 6.28f);
      float b = 0.5f + 0.5f * std::cos((hue + 0.66f) * 6.28f);

      state.marker_renderer.addMarker(splot::Point2F(x_ndc, y_ndc), sizes[col],
                                      splot::Color::rgb(r, g, b), shapes[row]);
    }
  }

  state.marker_renderer.draw(width, height);

  sg_end_pass();

  // Take screenshot if requested (wait a few frames for rendering to stabilize)
  if (state.screenshot_requested && state.frame_count > 5) {
    printf("Capturing screenshot to %s...\n", state.screenshot_filename.c_str());
    if (splot::saveScreenshot(state.screenshot_filename, width, height)) {
      printf("Screenshot saved successfully\n");
    } else {
      printf("Failed to save screenshot\n");
    }
    sapp_request_quit();
  }

  sg_commit();
}

static void cleanup() {
  state.marker_renderer.shutdown();
  sg_shutdown();
}

static void event(const sapp_event* ev) {
  if (ev->type == SAPP_EVENTTYPE_KEY_DOWN) {
    if (ev->key_code == SAPP_KEYCODE_ESCAPE) {
      sapp_request_quit();
    } else if (ev->key_code == SAPP_KEYCODE_S) {
      // Manual screenshot trigger
      state.screenshot_requested = true;
      state.frame_count = 0;
    }
  }
}

int main(int argc, char* argv[]) {
  CLI::App app{ "Marker Debug Example - Tests all shapes and sizes" };

  app.add_option("--screenshot", state.screenshot_filename, "Take screenshot and exit")
      ->default_val("");

  try {
    app.parse(argc, argv);
  } catch (const CLI::ParseError& e) {
    return app.exit(e);
  }

  // If screenshot filename provided, enable screenshot mode
  if (!state.screenshot_filename.empty()) {
    state.screenshot_requested = true;
    printf("Screenshot mode enabled: %s\n", state.screenshot_filename.c_str());
  }

  sapp_desc desc = {};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 600;  // Square window for aspect = 1.0
  desc.height = 600;
  desc.window_title = "Splot - Marker Debug (Square Window)";
  desc.logger.func = slog_func;

  sapp_run(desc);

  return 0;
}
