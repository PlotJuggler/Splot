/**
 * @file 09_zoom.cpp
 * @brief Interactive zoom example - Milestone M3.1
 *
 * Demonstrates:
 * - PlotMagnifier for mouse wheel zoom
 * - Sokol adapter for event conversion
 * - Zoom centered on cursor position
 * - Keyboard shortcuts (layout-independent)
 * - Zoom modes (both axes, X only, Y only)
 *
 * Controls:
 * - Mouse wheel: Zoom in/out centered on cursor
 * - Ctrl+Up Arrow: Zoom in at center (works on all keyboard layouts)
 * - Ctrl+Down Arrow: Zoom out at center (works on all keyboard layouts)
 * - Ctrl+Numpad +/-: Alternative zoom shortcuts (desktop keyboards)
 * - X: Toggle X-axis only zoom
 * - Y: Toggle Y-axis only zoom
 * - B: Toggle both axes zoom (default)
 * - R: Reset to auto-scale
 * - Escape: Quit
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/point.h"
#include "splot/renderer.h"
#include "splot/line_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_magnifier.h"
#include "splot/sokol_adapter.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

constexpr float PI = 3.14159265358979F;
constexpr float LINE_WIDTH = 2.0F;
constexpr float AXIS_WIDTH = 1.0F;

splot::Renderer renderer;
splot::LineRenderer line_renderer;
splot::PlotArea plot_area;
splot::PlotMagnifier* magnifier = nullptr;  // Heap allocated to avoid initialization order issues

// Data
std::vector<float> x_data;
std::vector<float> y_data;

// Data bounds (for auto-scale)
float data_x_min = 0.0F;
float data_x_max = 0.0F;
float data_y_min = 0.0F;
float data_y_max = 0.0F;

// Cached framebuffer dimensions
int g_fb_width = 1280;
int g_fb_height = 720;

// Mouse position tracking
float g_mouse_x = 0.0F;
float g_mouse_y = 0.0F;

// Zoom mode display
const char* zoom_mode_str = "Both Axes";

// Convert pixel coordinates to NDC (Normalized Device Coordinates: -1 to 1)
float pixelToNdcX(float px) {
  return (px / static_cast<float>(g_fb_width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py) {
  // Flip Y: pixel 0 at top -> NDC +1
  return 1.0F - (py / static_cast<float>(g_fb_height)) * 2.0F;
}

void generateData() {
  // Generate sinusoidal test data
  const size_t num_points = 1000;
  x_data.resize(num_points);
  y_data.resize(num_points);

  data_x_min = 0.0F;
  data_x_max = 10.0F;
  data_y_min = -1.5F;
  data_y_max = 1.5F;

  for (size_t i = 0; i < num_points; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(num_points - 1) * 10.0F;
    x_data[i] = t;
    y_data[i] = std::sin(t * 2.0F * PI / 5.0F) + 0.3F * std::sin(t * 2.0F * PI);

    if (y_data[i] < data_y_min) {
      data_y_min = y_data[i];
    }
    if (y_data[i] > data_y_max) {
      data_y_max = y_data[i];
    }
  }
}

void autoScale() {
  plot_area.autoScale(
      splot::RectF::fromCoords(static_cast<double>(data_x_min), static_cast<double>(data_y_min),
                               static_cast<double>(data_x_max), static_cast<double>(data_y_max)),
      0.05);
}

void drawAxes() {
  int left = plot_area.left();
  int right = plot_area.right();
  int top = plot_area.top();
  int bottom = plot_area.bottom();

  // Convert pixel corners to NDC
  float ndc_left = pixelToNdcX(static_cast<float>(left));
  float ndc_right = pixelToNdcX(static_cast<float>(right));
  float ndc_top = pixelToNdcY(static_cast<float>(top));
  float ndc_bottom = pixelToNdcY(static_cast<float>(bottom));

  // Draw axis frame
  splot::Color gray = splot::Color::rgb(0.5F, 0.5F, 0.5F);
  // Bottom axis
  line_renderer.addSegment(splot::Point2F(ndc_left, ndc_bottom),
                           splot::Point2F(ndc_right, ndc_bottom), gray, AXIS_WIDTH);
  // Left axis
  line_renderer.addSegment(splot::Point2F(ndc_left, ndc_top), splot::Point2F(ndc_left, ndc_bottom),
                           gray, AXIS_WIDTH);
  // Right axis
  line_renderer.addSegment(splot::Point2F(ndc_right, ndc_top),
                           splot::Point2F(ndc_right, ndc_bottom), gray, AXIS_WIDTH);
  // Top axis
  line_renderer.addSegment(splot::Point2F(ndc_left, ndc_top), splot::Point2F(ndc_right, ndc_top),
                           gray, AXIS_WIDTH);
}

void drawData() {
  if (x_data.size() < 2) {
    return;
  }

  // Build NDC point array for line strip
  std::vector<float> ndc_points(x_data.size() * 2);

  for (size_t i = 0; i < x_data.size(); ++i) {
    float px = static_cast<float>(plot_area.dataToPixelX(static_cast<double>(x_data[i])));
    float py = static_cast<float>(plot_area.dataToPixelY(static_cast<double>(y_data[i])));
    ndc_points[i * 2] = pixelToNdcX(px);
    ndc_points[i * 2 + 1] = pixelToNdcY(py);
  }

  // Blue curve
  line_renderer.addLineStrip(ndc_points.data(), static_cast<uint32_t>(x_data.size()),
                             splot::Color::rgb(0.2F, 0.6F, 1.0F), LINE_WIDTH);
}

void drawCrosshair(float mouse_x, float mouse_y) {
  if (!plot_area.contains(static_cast<int>(mouse_x), static_cast<int>(mouse_y))) {
    return;
  }

  int left = plot_area.left();
  int right = plot_area.right();
  int top = plot_area.top();
  int bottom = plot_area.bottom();

  // Convert to NDC
  float ndc_mx = pixelToNdcX(mouse_x);
  float ndc_my = pixelToNdcY(mouse_y);
  float ndc_left = pixelToNdcX(static_cast<float>(left));
  float ndc_right = pixelToNdcX(static_cast<float>(right));
  float ndc_top = pixelToNdcY(static_cast<float>(top));
  float ndc_bottom = pixelToNdcY(static_cast<float>(bottom));

  // Draw crosshair at mouse position (yellow, semi-transparent)
  splot::Color yellow_semi = splot::Color::rgba(1.0F, 1.0F, 0.0F, 0.5F);
  // Vertical line
  line_renderer.addSegment(splot::Point2F(ndc_mx, ndc_top), splot::Point2F(ndc_mx, ndc_bottom),
                           yellow_semi, 1.0F);
  // Horizontal line
  line_renderer.addSegment(splot::Point2F(ndc_left, ndc_my), splot::Point2F(ndc_right, ndc_my),
                           yellow_semi, 1.0F);
}

}  // namespace

static void init() {
  sg_desc desc = {};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  renderer.init();
  line_renderer.init();

  generateData();

  // Set up plot area
  plot_area.setCanvasSize(sapp_width(), sapp_height());
  plot_area.setMargins(splot::Margins{ 60, 40, 40, 60 });  // left, right, top, bottom
  autoScale();

  // Create magnifier (heap allocated to control initialization)
  magnifier = new splot::PlotMagnifier(plot_area);

  printf("\n=== Interactive Zoom Demo (M3.1) ===\n");
  printf("Controls:\n");
  printf("  Mouse wheel:     Zoom in/out centered on cursor\n");
  printf("  Ctrl+Up:         Zoom in at center (all keyboard layouts)\n");
  printf("  Ctrl+Down:       Zoom out at center (all keyboard layouts)\n");
  printf("  Ctrl+Numpad+/-:  Alternative zoom shortcuts\n");
  printf("  X:               Toggle X-axis only zoom\n");
  printf("  Y:               Toggle Y-axis only zoom\n");
  printf("  B:               Toggle both axes zoom (default)\n");
  printf("  R:               Reset to auto-scale\n");
  printf("  Escape:          Quit\n\n");
  printf("Current zoom mode: %s\n", zoom_mode_str);
}

static void frame() {
  g_fb_width = renderer.canvasWidth();
  g_fb_height = renderer.canvasHeight();

  // Update plot area size if window resized
  static int last_width = 0;
  static int last_height = 0;
  if (g_fb_width != last_width || g_fb_height != last_height) {
    plot_area.setCanvasSize(g_fb_width, g_fb_height);
    last_width = g_fb_width;
    last_height = g_fb_height;
  }

  renderer.setClearColor({ 0.1F, 0.1F, 0.15F, 1.0F });
  renderer.beginFrame();

  // 1. Draw axes first (no clipping - they define the plot boundary)
  line_renderer.beginBatch();
  drawAxes();
  line_renderer.draw(g_fb_width, g_fb_height);

  // 2. Apply scissor clipping to plot area (curves stay inside)
  splot::adapters::applyPlotAreaClip(plot_area);

  // 3. Draw data and crosshair (clipped to plot area)
  line_renderer.beginBatch();
  drawData();
  drawCrosshair(g_mouse_x, g_mouse_y);
  line_renderer.draw(g_fb_width, g_fb_height);

  // 4. Reset scissor to full canvas
  splot::adapters::clearPlotAreaClip(g_fb_width, g_fb_height);

  renderer.endFrame();
}

static void event(const sapp_event* e) {
  switch (e->type) {
    case SAPP_EVENTTYPE_KEY_DOWN:
      if (e->key_code == SAPP_KEYCODE_ESCAPE) {
        sapp_quit();
      } else if (e->key_code == SAPP_KEYCODE_R) {
        autoScale();
        printf("Reset to auto-scale\n");
      } else if (e->key_code == SAPP_KEYCODE_X) {
        magnifier->setZoomMode(splot::ZoomMode::X_AXIS);
        zoom_mode_str = "X-Axis Only";
        printf("Zoom mode: %s\n", zoom_mode_str);
      } else if (e->key_code == SAPP_KEYCODE_Y) {
        magnifier->setZoomMode(splot::ZoomMode::Y_AXIS);
        zoom_mode_str = "Y-Axis Only";
        printf("Zoom mode: %s\n", zoom_mode_str);
      } else if (e->key_code == SAPP_KEYCODE_B) {
        magnifier->setZoomMode(splot::ZoomMode::BOTH_AXES);
        zoom_mode_str = "Both Axes";
        printf("Zoom mode: %s\n", zoom_mode_str);
      } else {
        // Try keyboard zoom
        splot::KeyEvent key_evt = splot::adapters::keyFromSokol(e);
        magnifier->onKey(key_evt);
      }
      break;

    case SAPP_EVENTTYPE_MOUSE_MOVE:
      g_mouse_x = e->mouse_x;
      g_mouse_y = e->mouse_y;
      break;

    case SAPP_EVENTTYPE_MOUSE_SCROLL: {
      // Use Sokol adapter to convert event
      splot::ScrollEvent scroll_evt = splot::adapters::fromSokol(e);
      magnifier->onScroll(scroll_evt);
      break;
    }

    default:
      break;
  }
}

static void cleanup() {
  delete magnifier;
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
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot - Interactive Zoom (M3.1)";
  desc.high_dpi = true;
  desc.logger.func = slog_func;
  return desc;
}
