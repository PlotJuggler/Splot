/**
 * @file 12_line_width_test.cpp
 * @brief Simple line width test - debugging line thickness
 *
 * Renders horizontal lines at various widths to verify pixel-accurate rendering.
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/line_renderer.h"
#include "splot/point.h"
#include "splot/renderer.h"

#include <cstdio>

namespace {

splot::Renderer renderer;
splot::LineRenderer line_renderer;

int g_width = 800;
int g_height = 600;

// Convert pixel to NDC
float pxToNdcX(float px) {
  return (px / static_cast<float>(g_width)) * 2.0F - 1.0F;
}

float pxToNdcY(float py) {
  return 1.0F - (py / static_cast<float>(g_height)) * 2.0F;
}

}  // namespace

static void init() {
  sg_desc desc = {};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  renderer.init();
  line_renderer.init();

  printf("\n=== Line Width Test ===\n");
  printf("Testing line widths: 0.5, 1.0, 2.0, 3.0, 5.0 pixels\n");
  printf("Each line should be exactly that many pixels thick.\n");
  printf("\nPress Escape to quit.\n\n");
}

static void frame() {
  g_width = sapp_width();
  g_height = sapp_height();

  renderer.setClearColor(splot::Color::white());
  renderer.beginFrame();

  line_renderer.beginBatch();

  // Draw horizontal lines at different widths
  // Starting at y=50, spacing 50 pixels apart
  float widths[] = { 0.5F, 1.0F, 2.0F, 3.0F, 5.0F };
  int num_widths = 5;

  for (int i = 0; i < num_widths; ++i) {
    float y = 50.0F + static_cast<float>(i) * 80.0F;
    float width = widths[i];

    // Horizontal line from x=50 to x=400
    line_renderer.addSegment(splot::Point2F(pxToNdcX(50.0F), pxToNdcY(y)),
                             splot::Point2F(pxToNdcX(400.0F), pxToNdcY(y)), splot::Color::black(),
                             width);
  }

  // Also draw a vertical line at width 1.0 for comparison
  line_renderer.addSegment(splot::Point2F(pxToNdcX(450.0F), pxToNdcY(50.0F)),
                           splot::Point2F(pxToNdcX(450.0F), pxToNdcY(450.0F)),
                           splot::Color::black(), 1.0F);

  // Draw a diagonal line at width 1.0
  line_renderer.addSegment(splot::Point2F(pxToNdcX(500.0F), pxToNdcY(50.0F)),
                           splot::Point2F(pxToNdcX(700.0F), pxToNdcY(250.0F)),
                           splot::Color::black(), 1.0F);

  line_renderer.draw(g_width, g_height);

  renderer.endFrame();
}

static void event(const sapp_event* e) {
  if (e->type == SAPP_EVENTTYPE_KEY_DOWN && e->key_code == SAPP_KEYCODE_ESCAPE) {
    sapp_quit();
  }
}

static void cleanup() {
  line_renderer.shutdown();
  renderer.shutdown();
  sg_shutdown();
}

sapp_desc sokol_main(int /*argc*/, char* /*argv*/[]) {
  sapp_desc desc = {};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 800;
  desc.height = 600;
  desc.window_title = "Line Width Test";
  desc.high_dpi = true;
  desc.logger.func = slog_func;
  return desc;
}
