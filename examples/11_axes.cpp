/**
 * @file 11_axes.cpp
 * @brief Axis rendering example - Milestone M2.3
 *
 * Demonstrates:
 * - Left and bottom axes with tick marks and labels
 * - "Nice numbers" tick calculation (ScaleEngine)
 * - Numeric label formatting (NumericFormatter)
 * - Text rendering (TextRenderer using sokol_fontstash)
 *
 * Controls:
 * - Escape: Quit
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/plot_axis.h"
#include "splot/line_renderer.h"
#include "splot/point.h"
#include "splot/plot_area.h"
#include "splot/renderer.h"
#include "splot/text_renderer.h"

#include <cmath>
#include <cstdio>
#include <memory>

namespace {

splot::Renderer renderer;
splot::LineRenderer line_renderer;
splot::TextRenderer text_renderer;
splot::PlotArea plot_area;

std::unique_ptr<splot::PlotAxis> left_axis;
std::unique_ptr<splot::PlotAxis> bottom_axis;

// Cached framebuffer dimensions
int g_fb_width = 800;
int g_fb_height = 600;

// Convert pixel coordinates to NDC
float pixelToNdcX(float px) {
  return (px / static_cast<float>(g_fb_width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py) {
  return 1.0F - (py / static_cast<float>(g_fb_height)) * 2.0F;
}

}  // namespace

static void init() {
  sg_desc desc = {};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  renderer.init();
  line_renderer.init();
  text_renderer.init();

  // Setup plot area with margins
  plot_area.setCanvasSize(800, 600);
  plot_area.setMargins(splot::Margins{ 60, 20, 20, 40 });  // left, right, top, bottom

  // Set data range
  plot_area.setXRange(splot::RangeD(0.0, 10.0));
  plot_area.setYRange(splot::RangeD(-1.5, 1.5));

  // Create axes
  left_axis = std::make_unique<splot::PlotAxis>(splot::AxisPosition::LEFT, &plot_area.yScaleMap());
  bottom_axis =
      std::make_unique<splot::PlotAxis>(splot::AxisPosition::BOTTOM, &plot_area.xScaleMap());

  printf("\n=== Axis Rendering Demo (M2.3) ===\n");
  printf("Displaying sine wave with left and bottom axes\n");
  printf("\nControls:\n");
  printf("  Escape: Quit\n\n");
}

static void frame() {
  g_fb_width = sapp_width();
  g_fb_height = sapp_height();

  // Update plot area on resize
  plot_area.setCanvasSize(g_fb_width, g_fb_height);

  // White background as requested by user
  renderer.setClearColor(splot::Color::white());
  renderer.beginFrame();

  line_renderer.beginBatch();

  // Set up text rendering projection - must be called before any drawText
  text_renderer.beginFrame(g_fb_width, g_fb_height);

  // Render axes
  left_axis->render(line_renderer, text_renderer, plot_area, g_fb_width, g_fb_height);
  bottom_axis->render(line_renderer, text_renderer, plot_area, g_fb_width, g_fb_height);

  // Draw sine curve
  constexpr int NUM_POINTS = 500;
  for (int i = 0; i < NUM_POINTS - 1; ++i) {
    double x0 = static_cast<double>(i) / static_cast<double>(NUM_POINTS - 1) * 10.0;
    double x1 = static_cast<double>(i + 1) / static_cast<double>(NUM_POINTS - 1) * 10.0;
    double y0 = std::sin(x0);
    double y1 = std::sin(x1);

    auto px0 = static_cast<float>(plot_area.dataToPixelX(x0));
    auto py0 = static_cast<float>(plot_area.dataToPixelY(y0));
    auto px1 = static_cast<float>(plot_area.dataToPixelX(x1));
    auto py1 = static_cast<float>(plot_area.dataToPixelY(y1));

    line_renderer.addSegment(splot::Point2F(pixelToNdcX(px0), pixelToNdcY(py0)),
                             splot::Point2F(pixelToNdcX(px1), pixelToNdcY(py1)),
                             splot::Color::rgb(1.0F, 0.5F, 0.0F),  // orange
                             2.0F);
  }

  line_renderer.draw(g_fb_width, g_fb_height);
  text_renderer.flush(g_fb_width, g_fb_height);

  renderer.endFrame();
}

static void event(const sapp_event* e) {
  if (e->type == SAPP_EVENTTYPE_KEY_DOWN && e->key_code == SAPP_KEYCODE_ESCAPE) {
    sapp_quit();
  }
}

static void cleanup() {
  left_axis.reset();
  bottom_axis.reset();
  text_renderer.shutdown();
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
  desc.window_title = "Splot - Axis Demo (M2.3)";
  desc.high_dpi = true;
  desc.logger.func = slog_func;
  return desc;
}
