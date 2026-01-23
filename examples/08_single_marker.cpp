/**
 * @file 08_single_marker.cpp
 * @brief Minimal test - single circle marker for debugging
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
#include <cstdio>
#include <string>

#define SOKOL_IMPL
#define SOKOL_NO_ENTRY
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
  std::string screenshot_filename;
  int frame_count = 0;
  int shape_index = 0;  // 0=Circle, 1=Square, 2=Diamond, 3=Triangle, 4=Cross, 5=Plus
  int width = 600;
  int height = 600;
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

  state.marker_renderer.beginBatch();

  // Get shape from state
  const splot::MarkerShape shapes[] = { splot::MarkerShape::Circle,  splot::MarkerShape::Square,
                                        splot::MarkerShape::Diamond, splot::MarkerShape::Triangle,
                                        splot::MarkerShape::Cross,   splot::MarkerShape::Plus };
  splot::MarkerShape shape = shapes[state.shape_index];

  // Single marker at center, 64px size
  state.marker_renderer.addMarker(splot::Point2F(0.0f, 0.0f),           // Center in NDC
                                  64.0f,                                // Size in pixels
                                  splot::Color::rgb(1.0f, 0.0f, 0.0f),  // Red
                                  shape);

  state.marker_renderer.draw(width, height);

  sg_end_pass();

  // Take screenshot if requested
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
    }
  }
}

int main(int argc, char* argv[]) {
  CLI::App app{ "Single Marker Debug Test" };

  app.add_option("--screenshot", state.screenshot_filename, "Take screenshot and exit");
  app.add_option("--shape", state.shape_index,
                 "Shape index: 0=Circle, 1=Square, 2=Diamond, 3=Triangle, 4=Cross, 5=Plus")
      ->default_val(0)
      ->check(CLI::Range(0, 5));
  app.add_option("--width", state.width, "Window width in pixels")->default_val(600);
  app.add_option("--height", state.height, "Window height in pixels")->default_val(600);

  try {
    app.parse(argc, argv);
  } catch (const CLI::ParseError& e) {
    return app.exit(e);
  }

  const char* shape_names[] = { "Circle", "Square", "Diamond", "Triangle", "Cross", "Plus" };
  printf("Testing shape: %s\n", shape_names[state.shape_index]);
  printf("Window size: %dx%d (aspect ratio: %.2f)\n", state.width, state.height,
         static_cast<double>(state.width) / static_cast<double>(state.height));

  if (!state.screenshot_filename.empty()) {
    state.screenshot_requested = true;
    printf("Screenshot mode enabled: %s\n", state.screenshot_filename.c_str());
  }

  sapp_desc desc = {};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = state.width;
  desc.height = state.height;
  desc.window_title = "Splot - Single Marker Debug";
  desc.logger.func = slog_func;

  sapp_run(desc);

  return 0;
}
