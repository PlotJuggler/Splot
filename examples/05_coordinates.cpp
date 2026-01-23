/**
 * @file 05_coordinates.cpp
 * @brief Coordinate system and transformation example - Milestone M2.1
 *
 * Demonstrates:
 * - PlotArea for managing canvas layout and margins
 * - ScaleMap for data-to-pixel coordinate transformation
 * - Auto-scaling from data bounds
 * - Interactive zoom (mouse wheel) and pan (drag)
 *
 * Controls:
 * - Mouse wheel: Zoom in/out
 * - Mouse drag: Pan
 * - R: Reset to auto-scale
 * - I: Toggle Y-axis inversion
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

// Data
std::vector<float> x_data;
std::vector<float> y_data;

// Data bounds (for auto-scale)
float data_x_min = 0.0F;
float data_x_max = 0.0F;
float data_y_min = 0.0F;
float data_y_max = 0.0F;

// Interaction state
bool is_dragging = false;
float drag_start_x = 0.0F;
float drag_start_y = 0.0F;
double drag_start_data_x_min = 0.0;
double drag_start_data_x_max = 0.0;
double drag_start_data_y_min = 0.0;
double drag_start_data_y_max = 0.0;

// Cached framebuffer dimensions
int g_fb_width = 1280;
int g_fb_height = 720;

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

void printCoordinateInfo(float mouse_x, float mouse_y) {
  static int frame_count = 0;
  if (++frame_count % 60 != 0) {
    return;  // Print every 60 frames
  }

  if (plot_area.contains(static_cast<int>(mouse_x), static_cast<int>(mouse_y))) {
    double data_x = plot_area.pixelToDataX(static_cast<double>(mouse_x));
    double data_y = plot_area.pixelToDataY(static_cast<double>(mouse_y));
    printf("Pixel (%.0f, %.0f) -> Data (%.3f, %.3f)\n", static_cast<double>(mouse_x),
           static_cast<double>(mouse_y), data_x, data_y);
  }
}

// Mouse position tracking
float g_mouse_x = 0.0F;
float g_mouse_y = 0.0F;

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

  printf("\n=== Coordinate System Demo (M2.1) ===\n");
  printf("Controls:\n");
  printf("  Mouse wheel: Zoom in/out\n");
  printf("  Mouse drag:  Pan\n");
  printf("  R:           Reset to auto-scale\n");
  printf("  I:           Toggle Y-axis inversion\n");
  printf("  Escape:      Quit\n\n");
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

  line_renderer.beginBatch();

  drawAxes();
  drawData();
  drawCrosshair(g_mouse_x, g_mouse_y);

  line_renderer.draw(g_fb_width, g_fb_height);
  renderer.endFrame();

  printCoordinateInfo(g_mouse_x, g_mouse_y);
}

static void event(const sapp_event* e) {
  switch (e->type) {
    case SAPP_EVENTTYPE_KEY_DOWN:
      if (e->key_code == SAPP_KEYCODE_ESCAPE) {
        sapp_quit();
      } else if (e->key_code == SAPP_KEYCODE_R) {
        autoScale();
        printf("Reset to auto-scale\n");
      } else if (e->key_code == SAPP_KEYCODE_I) {
        splot::ScaleMap& y_map = plot_area.yScaleMap();
        y_map.setInverted(!y_map.isInverted());
        printf("Y-axis inversion: %s\n", y_map.isInverted() ? "ON" : "OFF");
      }
      break;

    case SAPP_EVENTTYPE_MOUSE_MOVE:
      g_mouse_x = e->mouse_x;
      g_mouse_y = e->mouse_y;

      if (is_dragging) {
        // Calculate pan delta in data coordinates
        double current_data_x = plot_area.pixelToDataX(static_cast<double>(e->mouse_x));
        double current_data_y = plot_area.pixelToDataY(static_cast<double>(e->mouse_y));
        double start_data_x = plot_area.pixelToDataX(static_cast<double>(drag_start_x));
        double start_data_y = plot_area.pixelToDataY(static_cast<double>(drag_start_y));

        double dx = current_data_x - start_data_x;
        double dy = current_data_y - start_data_y;

        // Update ranges (drag in opposite direction moves the view)
        splot::ScaleMap& x_map = plot_area.xScaleMap();
        splot::ScaleMap& y_map = plot_area.yScaleMap();

        x_map.setDataRange(splot::RangeD{ drag_start_data_x_min - dx, drag_start_data_x_max - dx });
        y_map.setDataRange(splot::RangeD{ drag_start_data_y_min - dy, drag_start_data_y_max - dy });
      }
      break;

    case SAPP_EVENTTYPE_MOUSE_DOWN:
      if (e->mouse_button == SAPP_MOUSEBUTTON_LEFT) {
        is_dragging = true;
        drag_start_x = e->mouse_x;
        drag_start_y = e->mouse_y;

        // Store initial data ranges
        splot::ScaleMap& x_map = plot_area.xScaleMap();
        splot::ScaleMap& y_map = plot_area.yScaleMap();
        drag_start_data_x_min = x_map.dataRange().min;
        drag_start_data_x_max = x_map.dataRange().max;
        drag_start_data_y_min = y_map.dataRange().min;
        drag_start_data_y_max = y_map.dataRange().max;
      }
      break;

    case SAPP_EVENTTYPE_MOUSE_UP:
      if (e->mouse_button == SAPP_MOUSEBUTTON_LEFT) {
        is_dragging = false;
      }
      break;

    case SAPP_EVENTTYPE_MOUSE_SCROLL: {
      // Zoom centered on mouse position
      float zoom_factor = (e->scroll_y > 0) ? 0.9F : 1.1F;

      // Get mouse position in data coordinates
      double center_x = plot_area.pixelToDataX(static_cast<double>(e->mouse_x));
      double center_y = plot_area.pixelToDataY(static_cast<double>(e->mouse_y));

      // Get current ranges
      splot::ScaleMap& x_map = plot_area.xScaleMap();
      splot::ScaleMap& y_map = plot_area.yScaleMap();

      double x_range = x_map.dataRange().span();
      double y_range = y_map.dataRange().span();

      // Calculate new ranges (zoom toward mouse position)
      double new_x_range = x_range * static_cast<double>(zoom_factor);
      double new_y_range = y_range * static_cast<double>(zoom_factor);

      // Keep mouse position fixed (proportional distance from edges)
      double x_ratio = (center_x - x_map.dataRange().min) / x_range;
      double y_ratio = (center_y - y_map.dataRange().min) / y_range;

      double new_x_min = center_x - x_ratio * new_x_range;
      double new_x_max = new_x_min + new_x_range;
      double new_y_min = center_y - y_ratio * new_y_range;
      double new_y_max = new_y_min + new_y_range;

      x_map.setDataRange(splot::RangeD{ new_x_min, new_x_max });
      y_map.setDataRange(splot::RangeD{ new_y_min, new_y_max });
      break;
    }

    default:
      break;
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
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot - Coordinate System (M2.1)";
  desc.high_dpi = true;
  desc.logger.func = slog_func;
  return desc;
}
