/**
 * @file 14_tracker.cpp
 * @brief Full interaction demo - Milestone M3.3
 *
 * Demonstrates:
 * - PlotZoomer: Rectangle zoom selection with rubber band
 * - CurveTracker: Crosshair with curve value display
 * - PlotMagnifier: Mouse wheel zoom
 * - PlotPanner: Middle mouse drag pan
 * - PlotGrid: Background grid
 * - Axis: Labeled axes with ticks
 *
 * Controls:
 * - Left mouse drag: Rectangle zoom selection
 * - Right click: Undo zoom (restore previous)
 * - Mouse wheel: Zoom in/out centered on cursor
 * - Middle mouse drag: Pan the view
 * - T: Cycle tracker modes (Line/Value/ValueName/Off)
 * - G: Toggle grid
 * - R: Reset to original view
 * - Escape: Quit
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/plot_axis.h"
#include "splot/curve_tracker.h"
#include "splot/line_renderer.h"
#include "splot/point.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_grid.h"
#include "splot/plot_magnifier.h"
#include "splot/plot_panner.h"
#include "splot/plot_zoomer.h"
#include "splot/renderer.h"
#include "splot/sokol_adapter.h"
#include "splot/text_renderer.h"

#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

namespace {

splot::Renderer renderer;
splot::LineRenderer line_renderer;
splot::TextRenderer text_renderer;
splot::MarkerRenderer marker_renderer;
splot::PlotArea plot_area;

std::unique_ptr<splot::PlotAxis> left_axis;
std::unique_ptr<splot::PlotAxis> bottom_axis;
std::unique_ptr<splot::PlotGrid> grid;
splot::PlotMagnifier* magnifier = nullptr;
splot::PlotPanner* panner = nullptr;
splot::PlotZoomer* zoomer = nullptr;
splot::CurveTracker* tracker = nullptr;

// Data
std::vector<double> x_data;
std::vector<double> y_sin;
std::vector<double> y_cos;

// Original view for reset
double orig_x_min = 0.0;
double orig_x_max = 0.0;
double orig_y_min = 0.0;
double orig_y_max = 0.0;

int g_fb_width = 800;
int g_fb_height = 600;

// Tracker mode cycling
int tracker_mode_idx = 1;  // Start with VALUE mode
const char* tracker_mode_names[] = { "Off", "Line Only", "Value", "Value+Name" };

float pixelToNdcX(float px) {
  return (px / static_cast<float>(g_fb_width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py) {
  return 1.0F - (py / static_cast<float>(g_fb_height)) * 2.0F;
}

void generateData() {
  const size_t num_points = 1000;
  x_data.resize(num_points);
  y_sin.resize(num_points);
  y_cos.resize(num_points);

  for (size_t i = 0; i < num_points; ++i) {
    double t = static_cast<double>(i) / static_cast<double>(num_points - 1) * 4.0 * 3.14159265359;
    x_data[i] = t;
    y_sin[i] = std::sin(t);
    y_cos[i] = std::cos(t);
  }

  orig_x_min = 0.0;
  orig_x_max = 4.0 * 3.14159265359;
  orig_y_min = -1.2;
  orig_y_max = 1.2;
}

// Binary search interpolation for tracker
double interpolateValue(const std::vector<double>& x, const std::vector<double>& y,
                        double target_x) {
  if (x.empty()) {
    return 0.0;
  }
  if (target_x <= x.front()) {
    return y.front();
  }
  if (target_x >= x.back()) {
    return y.back();
  }

  // Binary search for interval
  size_t lo = 0;
  size_t hi = x.size() - 1;
  while (hi - lo > 1) {
    size_t mid = (lo + hi) / 2;
    if (x[mid] <= target_x) {
      lo = mid;
    } else {
      hi = mid;
    }
  }

  // Linear interpolation
  double t = (target_x - x[lo]) / (x[hi] - x[lo]);
  return y[lo] + t * (y[hi] - y[lo]);
}

void resetView() {
  plot_area.setXRange(splot::RangeD(orig_x_min, orig_x_max));
  plot_area.setYRange(splot::RangeD(orig_y_min, orig_y_max));
  if (zoomer != nullptr) {
    zoomer->clearZoomStack();
  }
}

void printControls() {
  printf("\n=== Full Interaction Demo (M3.3) ===\n");
  printf("Demonstrating rectangle zoom, crosshair tracker, wheel zoom, and pan\n");
  printf("\nControls:\n");
  printf("  Left mouse drag:    Rectangle zoom selection\n");
  printf("  Right click:        Undo zoom (restore previous)\n");
  printf("  Mouse wheel:        Zoom in/out centered on cursor\n");
  printf("  Middle mouse drag:  Pan the view\n");
  printf("  T:                  Cycle tracker modes (%s)\n", tracker_mode_names[tracker_mode_idx]);
  printf("  G:                  Toggle grid\n");
  printf("  R:                  Reset to original view\n");
  printf("  Escape:             Quit\n\n");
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
  marker_renderer.init();

  generateData();

  // Setup plot area
  plot_area.setCanvasSize(800, 600);
  plot_area.setMargins(splot::Margins{ 60, 20, 20, 40 });
  plot_area.setXRange(splot::RangeD(orig_x_min, orig_x_max));
  plot_area.setYRange(splot::RangeD(orig_y_min, orig_y_max));

  // Create axes
  left_axis = std::make_unique<splot::PlotAxis>(splot::AxisPosition::LEFT, &plot_area.yScaleMap());
  bottom_axis =
      std::make_unique<splot::PlotAxis>(splot::AxisPosition::BOTTOM, &plot_area.xScaleMap());

  // Create grid
  grid = std::make_unique<splot::PlotGrid>(&plot_area.xScaleMap(), &plot_area.yScaleMap());

  // Create interaction handlers
  magnifier = new splot::PlotMagnifier(plot_area);
  panner = new splot::PlotPanner(plot_area);
  zoomer = new splot::PlotZoomer(plot_area);
  tracker = new splot::CurveTracker(plot_area);

  // Configure tracker with curves
  tracker->setMode(splot::TrackerMode::VALUE);

  splot::TrackedCurve sin_curve;
  sin_curve.name = "sin(x)";
  sin_curve.color = splot::Color::fromUint32(0xFF8000FF);  // Orange
  sin_curve.value_at = [](double x) { return interpolateValue(x_data, y_sin, x); };
  tracker->addCurve(sin_curve);

  splot::TrackedCurve cos_curve;
  cos_curve.name = "cos(x)";
  cos_curve.color = splot::Color::fromUint32(0x4080FFFF);  // Blue
  cos_curve.value_at = [](double x) { return interpolateValue(x_data, y_cos, x); };
  tracker->addCurve(cos_curve);

  printControls();
}

static void frame() {
  g_fb_width = sapp_width();
  g_fb_height = sapp_height();

  plot_area.setCanvasSize(g_fb_width, g_fb_height);

  renderer.setClearColor(splot::Color::white());
  renderer.beginFrame();

  // 1. Render axes first (no clipping - they render in margin areas)
  line_renderer.beginBatch();

  // Set up text rendering projection - must be called before any drawText
  text_renderer.beginFrame(g_fb_width, g_fb_height);

  left_axis->render(line_renderer, text_renderer, plot_area, g_fb_width, g_fb_height);
  bottom_axis->render(line_renderer, text_renderer, plot_area, g_fb_width, g_fb_height);
  line_renderer.draw(g_fb_width, g_fb_height);

  // 2. Apply scissor clipping to plot canvas (curves, grid, etc. will be clipped)
  splot::adapters::applyPlotAreaClip(plot_area);

  // 3. Render grid (clipped to plot area)
  line_renderer.beginBatch();
  grid->render(line_renderer, plot_area, g_fb_width, g_fb_height);
  line_renderer.draw(g_fb_width, g_fb_height);

  // 4. Render curves (clipped to plot area)
  line_renderer.beginBatch();
  marker_renderer.beginBatch();

  // Sine curve (orange)
  for (size_t i = 0; i + 1 < x_data.size(); ++i) {
    auto px0 = static_cast<float>(plot_area.dataToPixelX(x_data[i]));
    auto py0 = static_cast<float>(plot_area.dataToPixelY(y_sin[i]));
    auto px1 = static_cast<float>(plot_area.dataToPixelX(x_data[i + 1]));
    auto py1 = static_cast<float>(plot_area.dataToPixelY(y_sin[i + 1]));

    line_renderer.addSegment(splot::Point2F(pixelToNdcX(px0), pixelToNdcY(py0)),
                             splot::Point2F(pixelToNdcX(px1), pixelToNdcY(py1)),
                             splot::Color::rgb(1.0F, 0.5F, 0.0F), 2.0F);
  }

  // Cosine curve (blue)
  for (size_t i = 0; i + 1 < x_data.size(); ++i) {
    auto px0 = static_cast<float>(plot_area.dataToPixelX(x_data[i]));
    auto py0 = static_cast<float>(plot_area.dataToPixelY(y_cos[i]));
    auto px1 = static_cast<float>(plot_area.dataToPixelX(x_data[i + 1]));
    auto py1 = static_cast<float>(plot_area.dataToPixelY(y_cos[i + 1]));

    line_renderer.addSegment(splot::Point2F(pixelToNdcX(px0), pixelToNdcY(py0)),
                             splot::Point2F(pixelToNdcX(px1), pixelToNdcY(py1)),
                             splot::Color::rgb(0.25F, 0.5F, 1.0F), 2.0F);
  }

  // 5. Render tracker (crosshair and values - clipped)
  tracker->render(line_renderer, &text_renderer, &marker_renderer, g_fb_width, g_fb_height);

  // 6. Render zoom selection rectangle (clipped)
  zoomer->render(line_renderer, g_fb_width, g_fb_height);

  line_renderer.draw(g_fb_width, g_fb_height);
  marker_renderer.draw(g_fb_width, g_fb_height);

  // 7. Reset scissor to full canvas for text rendering (labels can appear in margins)
  splot::adapters::clearPlotAreaClip(g_fb_width, g_fb_height);
  text_renderer.flush(g_fb_width, g_fb_height);

  renderer.endFrame();
}

static void event(const sapp_event* e) {
  switch (e->type) {
    case SAPP_EVENTTYPE_KEY_DOWN:
      switch (e->key_code) {
        case SAPP_KEYCODE_ESCAPE:
          sapp_quit();
          break;
        case SAPP_KEYCODE_R:
          resetView();
          printf("Reset to original view\n");
          break;
        case SAPP_KEYCODE_G:
          grid->setEnabled(!grid->isEnabled());
          printf("Grid: %s\n", grid->isEnabled() ? "ON" : "OFF");
          break;
        case SAPP_KEYCODE_T:
          tracker_mode_idx = (tracker_mode_idx + 1) % 4;
          if (tracker_mode_idx == 0) {
            tracker->setEnabled(false);
          } else {
            tracker->setEnabled(true);
            switch (tracker_mode_idx) {
              case 1:
                tracker->setMode(splot::TrackerMode::LINE_ONLY);
                break;
              case 2:
                tracker->setMode(splot::TrackerMode::VALUE);
                break;
              case 3:
                tracker->setMode(splot::TrackerMode::VALUE_NAME);
                break;
            }
          }
          printf("Tracker mode: %s\n", tracker_mode_names[tracker_mode_idx]);
          break;
        default:
          break;
      }
      break;

    case SAPP_EVENTTYPE_MOUSE_SCROLL: {
      splot::ScrollEvent scroll_evt = splot::adapters::fromSokol(e);
      magnifier->onScroll(scroll_evt);
      break;
    }

    case SAPP_EVENTTYPE_MOUSE_DOWN:
    case SAPP_EVENTTYPE_MOUSE_UP: {
      splot::MouseButtonEvent btn_evt = splot::adapters::mouseButtonFromSokol(e);
      // Try zoomer first, then panner
      if (!zoomer->onMouseButton(btn_evt)) {
        panner->onMouseButton(btn_evt);
      }
      break;
    }

    case SAPP_EVENTTYPE_MOUSE_MOVE: {
      splot::MouseMoveEvent move_evt = splot::adapters::mouseMoveFromSokol(e);
      tracker->onMouseMove(move_evt);
      if (!zoomer->onMouseMove(move_evt)) {
        panner->onMouseMove(move_evt);
      }
      break;
    }

    default:
      break;
  }
}

static void cleanup() {
  delete tracker;
  delete zoomer;
  delete panner;
  delete magnifier;
  grid.reset();
  left_axis.reset();
  bottom_axis.reset();
  marker_renderer.shutdown();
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
  desc.window_title = "Splot - Full Interaction Demo (M3.3)";
  desc.high_dpi = true;
  desc.logger.func = slog_func;
  return desc;
}
