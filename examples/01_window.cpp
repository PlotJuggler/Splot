/**
 * @file 01_window.cpp
 * @brief Basic Sokol window example - Milestone M1.1
 *
 * Demonstrates:
 * - Sokol application setup
 * - Basic rendering loop with clear color
 * - Clean window initialization and shutdown
 */

// Sokol implementation - must be in exactly one .cpp file
// Backend defines (SOKOL_GLCORE, SOKOL_METAL, SOKOL_D3D11) set by CMake
#define SOKOL_IMPL

#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

namespace {

// Pass action for clearing the framebuffer
sg_pass_action pass_action{};

void init() {
  // Initialize Sokol GFX with default values from Sokol App
  sg_desc desc{};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  // Set clear color to dark blue-gray (PlotJuggler-style background)
  pass_action.colors[0].load_action = SG_LOADACTION_CLEAR;
  pass_action.colors[0].clear_value = { 0.15f, 0.15f, 0.18f, 1.0f };
}

void frame() {
  // Begin default render pass
  sg_pass pass{};
  pass.action = pass_action;
  pass.swapchain = sglue_swapchain();
  sg_begin_pass(pass);

  // TODO: Rendering will go here in later milestones

  // End pass and commit
  sg_end_pass();
  sg_commit();
}

void cleanup() {
  sg_shutdown();
}

void event(const sapp_event* ev) {
  // Handle escape key to close window
  if (ev->type == SAPP_EVENTTYPE_KEY_DOWN) {
    if (ev->key_code == SAPP_KEYCODE_ESCAPE) {
      sapp_request_quit();
    }
  }
}

}  // anonymous namespace

sapp_desc sokol_main([[maybe_unused]] int argc, [[maybe_unused]] char* argv[]) {
  sapp_desc desc{};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot - Window Example";
  desc.icon.sokol_default = true;
  desc.logger.func = slog_func;
  desc.high_dpi = true;
  return desc;
}
