/**
 * @file 10_pan.cpp
 * @brief Interactive pan and zoom example - Milestone M3.2
 *
 * Demonstrates:
 * - PlotPanner for mouse drag panning
 * - PlotMagnifier for mouse wheel zoom
 * - Combined pan + zoom interaction
 * - Pan limits (optional bounds)
 * - Configurable pan buttons
 *
 * Controls:
 * - Mouse wheel: Zoom in/out centered on cursor
 * - Middle mouse drag: Pan the view
 * - Left mouse drag: Pan the view (alternative, toggle with L key)
 * - Ctrl+Up/Down: Zoom in/out at center
 * - X/Y/B: Toggle zoom mode (X-axis, Y-axis, Both)
 * - L: Toggle pan button (Middle vs Left)
 * - P: Toggle pan limits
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
#include "splot/plot_panner.h"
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
splot::PlotMagnifier* magnifier = nullptr;
splot::PlotPanner* panner = nullptr;

// Data
std::vector<float> x_data;
std::vector<float> y_data;

// Data bounds (for auto-scale and limits)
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

// Configuration state
const char* zoom_mode_str = "Both Axes";
const char* pan_button_str = "Middle Mouse";
bool pan_limits_enabled = false;

// Convert pixel coordinates to NDC
float pixelToNdcX(float px) {
  return (px / static_cast<float>(g_fb_width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py) {
  return 1.0F - (py / static_cast<float>(g_fb_height)) * 2.0F;
}

void generateData() {
  // Generate sinusoidal test data with multiple harmonics
  const size_t num_points = 2000;
  x_data.resize(num_points);
  y_data.resize(num_points);

  data_x_min = 0.0F;
  data_x_max = 20.0F;
  data_y_min = -2.0F;
  data_y_max = 2.0F;

  for (size_t i = 0; i < num_points; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(num_points - 1) * 20.0F;
    x_data[i] = t;
    // Compound waveform for interesting visuals
    y_data[i] = std::sin(t * 2.0F * PI / 5.0F) + 0.5F * std::sin(t * 2.0F * PI / 2.0F) +
                0.25F * std::sin(t * 2.0F * PI);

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

  float ndc_left = pixelToNdcX(static_cast<float>(left));
  float ndc_right = pixelToNdcX(static_cast<float>(right));
  float ndc_top = pixelToNdcY(static_cast<float>(top));
  float ndc_bottom = pixelToNdcY(static_cast<float>(bottom));

  splot::Color gray_c = splot::Color::rgb(0.5F, 0.5F, 0.5F);
  line_renderer.addSegment(splot::Point2F(ndc_left, ndc_bottom),
                           splot::Point2F(ndc_right, ndc_bottom), gray_c, AXIS_WIDTH);
  line_renderer.addSegment(splot::Point2F(ndc_left, ndc_top), splot::Point2F(ndc_left, ndc_bottom),
                           gray_c, AXIS_WIDTH);
  line_renderer.addSegment(splot::Point2F(ndc_right, ndc_top),
                           splot::Point2F(ndc_right, ndc_bottom), gray_c, AXIS_WIDTH);
  line_renderer.addSegment(splot::Point2F(ndc_left, ndc_top), splot::Point2F(ndc_right, ndc_top),
                           gray_c, AXIS_WIDTH);
}

void drawData() {
  if (x_data.size() < 2) {
    return;
  }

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

  float ndc_mx = pixelToNdcX(mouse_x);
  float ndc_my = pixelToNdcY(mouse_y);
  float ndc_left = pixelToNdcX(static_cast<float>(left));
  float ndc_right = pixelToNdcX(static_cast<float>(right));
  float ndc_top = pixelToNdcY(static_cast<float>(top));
  float ndc_bottom = pixelToNdcY(static_cast<float>(bottom));

  // Color depends on pan state: yellow normally, green when panning
  float r = panner->isPanning() ? 0.0F : 1.0F;
  float g = 1.0F;
  float b = 0.0F;

  splot::Color crosshair_color = splot::Color::rgba(r, g, b, 0.5F);
  line_renderer.addSegment(splot::Point2F(ndc_mx, ndc_top), splot::Point2F(ndc_mx, ndc_bottom),
                           crosshair_color, 1.0F);
  line_renderer.addSegment(splot::Point2F(ndc_left, ndc_my), splot::Point2F(ndc_right, ndc_my),
                           crosshair_color, 1.0F);
}

void drawPanLimitIndicator() {
  if (!pan_limits_enabled) {
    return;
  }

  // Draw a subtle indicator showing the pan limits
  // Red dashed border at the data bounds
  float lx = static_cast<float>(plot_area.dataToPixelX(static_cast<double>(data_x_min)));
  float rx = static_cast<float>(plot_area.dataToPixelX(static_cast<double>(data_x_max)));
  float ty = static_cast<float>(plot_area.dataToPixelY(static_cast<double>(data_y_max)));
  float by = static_cast<float>(plot_area.dataToPixelY(static_cast<double>(data_y_min)));

  float ndc_lx = pixelToNdcX(lx);
  float ndc_rx = pixelToNdcX(rx);
  float ndc_ty = pixelToNdcY(ty);
  float ndc_by = pixelToNdcY(by);

  // Draw red limit indicators
  splot::Color red_semi = splot::Color::rgba(0.8F, 0.2F, 0.2F, 0.5F);
  line_renderer.addSegment(splot::Point2F(ndc_lx, ndc_ty), splot::Point2F(ndc_lx, ndc_by), red_semi,
                           2.0F);
  line_renderer.addSegment(splot::Point2F(ndc_rx, ndc_ty), splot::Point2F(ndc_rx, ndc_by), red_semi,
                           2.0F);
  line_renderer.addSegment(splot::Point2F(ndc_lx, ndc_ty), splot::Point2F(ndc_rx, ndc_ty), red_semi,
                           2.0F);
  line_renderer.addSegment(splot::Point2F(ndc_lx, ndc_by), splot::Point2F(ndc_rx, ndc_by), red_semi,
                           2.0F);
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

  plot_area.setCanvasSize(sapp_width(), sapp_height());
  plot_area.setMargins(splot::Margins{ 60, 40, 40, 60 });
  autoScale();

  magnifier = new splot::PlotMagnifier(plot_area);
  panner = new splot::PlotPanner(plot_area);

  // Configure pan limits (optional - disabled by default)
  panner->setLimits(
      splot::RectF::fromCoords(static_cast<double>(data_x_min), static_cast<double>(data_y_min),
                               static_cast<double>(data_x_max), static_cast<double>(data_y_max)));

  printf("\n=== Interactive Pan & Zoom Demo (M3.2) ===\n");
  printf("Controls:\n");
  printf("  Mouse wheel:       Zoom in/out centered on cursor\n");
  printf("  Middle drag:       Pan the view\n");
  printf("  Ctrl+Up/Down:      Zoom in/out at center\n");
  printf("  X/Y/B:             Zoom mode (X-axis, Y-axis, Both)\n");
  printf("  L:                 Toggle pan button (Middle vs Left)\n");
  printf("  P:                 Toggle pan limits\n");
  printf("  R:                 Reset to auto-scale\n");
  printf("  Escape:            Quit\n\n");
  printf("Current: Zoom=%s, Pan=%s, Limits=%s\n", zoom_mode_str, pan_button_str,
         pan_limits_enabled ? "ON" : "OFF");
}

static void frame() {
  g_fb_width = renderer.canvasWidth();
  g_fb_height = renderer.canvasHeight();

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

  // 3. Draw data, crosshair, and limit indicators (clipped to plot area)
  line_renderer.beginBatch();
  drawPanLimitIndicator();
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
      } else if (e->key_code == SAPP_KEYCODE_L) {
        // Toggle pan button
        static bool use_left = false;
        use_left = !use_left;
        if (use_left) {
          panner->setPanButton(splot::PanButton::LEFT);
          pan_button_str = "Left Mouse";
        } else {
          panner->setPanButton(splot::PanButton::MIDDLE);
          pan_button_str = "Middle Mouse";
        }
        printf("Pan button: %s\n", pan_button_str);
      } else if (e->key_code == SAPP_KEYCODE_P) {
        // Toggle pan limits
        pan_limits_enabled = !pan_limits_enabled;
        panner->setLimitsEnabled(pan_limits_enabled);
        printf("Pan limits: %s\n", pan_limits_enabled ? "ON" : "OFF");
      } else {
        // Try keyboard zoom
        splot::KeyEvent key_evt = splot::adapters::keyFromSokol(e);
        magnifier->onKey(key_evt);
      }
      break;

    case SAPP_EVENTTYPE_MOUSE_MOVE: {
      g_mouse_x = e->mouse_x;
      g_mouse_y = e->mouse_y;

      // Forward to panner for drag panning
      splot::MouseMoveEvent move_evt = splot::adapters::mouseMoveFromSokol(e);
      panner->onMouseMove(move_evt);
      break;
    }

    case SAPP_EVENTTYPE_MOUSE_DOWN:
    case SAPP_EVENTTYPE_MOUSE_UP: {
      splot::MouseButtonEvent btn_evt = splot::adapters::mouseButtonFromSokol(e);
      panner->onMouseButton(btn_evt);
      break;
    }

    case SAPP_EVENTTYPE_MOUSE_SCROLL: {
      splot::ScrollEvent scroll_evt = splot::adapters::fromSokol(e);
      magnifier->onScroll(scroll_evt);
      break;
    }

    default:
      break;
  }
}

static void cleanup() {
  delete panner;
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
  desc.window_title = "Splot - Pan & Zoom (M3.2)";
  desc.high_dpi = true;
  desc.logger.func = slog_func;
  return desc;
}
