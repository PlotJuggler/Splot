/**
 * @file 13_grid.cpp
 * @brief Grid rendering example - Milestone M2.4
 *
 * Demonstrates:
 * - Major and minor grid lines
 * - Grid line styles (solid, dashed, dotted)
 * - Grid aligned with axis ticks
 * - Grid rendered behind curves
 *
 * Controls:
 * - G: Toggle grid visibility
 * - M: Toggle minor grid
 * - S: Cycle grid styles (solid/dashed/dotted)
 * - Mouse wheel: Zoom
 * - Middle mouse drag: Pan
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
#include "splot/plot_grid.h"
#include "splot/plot_magnifier.h"
#include "splot/plot_panner.h"
#include "splot/renderer.h"
#include "splot/sokol_adapter.h"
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
std::unique_ptr<splot::PlotGrid> grid;
splot::PlotMagnifier* magnifier = nullptr;
splot::PlotPanner* panner = nullptr;

int g_fb_width = 800;
int g_fb_height = 600;

// Grid style cycling
int current_style = 0;
const char* style_names[] = { "Solid", "Dashed", "Dotted" };

float pixelToNdcX(float px) {
  return (px / static_cast<float>(g_fb_width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py) {
  return 1.0F - (py / static_cast<float>(g_fb_height)) * 2.0F;
}

void printControls() {
  printf("\n=== Grid Rendering Demo (M2.4) ===\n");
  printf("Displaying sine and cosine curves with grid\n");
  printf("\nControls:\n");
  printf("  G: Toggle grid visibility\n");
  printf("  M: Toggle minor grid\n");
  printf("  S: Cycle grid styles (solid/dashed/dotted)\n");
  printf("  Mouse wheel: Zoom\n");
  printf("  Middle mouse drag: Pan\n");
  printf("  Escape: Quit\n\n");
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

  // Create grid - uses same scale maps as axes for alignment
  grid = std::make_unique<splot::PlotGrid>(&plot_area.xScaleMap(), &plot_area.yScaleMap());

  // Configure major grid (default: solid light gray)
  splot::GridConfig major_config;
  major_config.enabled = true;
  major_config.style = splot::GridLineStyle::SOLID;
  major_config.line_width = 1.0F;
  major_config.color = splot::Color::fromUint32(0xCCCCCCFF);
  major_config.alpha = 0.6F;
  grid->setMajorGridConfig(major_config);

  // Configure minor grid (default: dotted, lighter)
  splot::GridConfig minor_config;
  minor_config.enabled = true;
  minor_config.style = splot::GridLineStyle::DOTTED;
  minor_config.line_width = 1.0F;
  minor_config.color = splot::Color::fromUint32(0xDDDDDDFF);
  minor_config.alpha = 0.4F;
  grid->setMinorGridConfig(minor_config);

  // Create interaction handlers
  magnifier = new splot::PlotMagnifier(plot_area);
  panner = new splot::PlotPanner(plot_area);

  printControls();
}

static void frame() {
  g_fb_width = sapp_width();
  g_fb_height = sapp_height();

  // Update plot area on resize
  plot_area.setCanvasSize(g_fb_width, g_fb_height);

  // White background
  renderer.setClearColor(splot::Color::white());
  renderer.beginFrame();

  // 1. Render axes first (no clipping - they render in margins)
  line_renderer.beginBatch();

  // Set up text rendering projection - must be called before any drawText
  text_renderer.beginFrame(g_fb_width, g_fb_height);

  left_axis->render(line_renderer, text_renderer, plot_area, g_fb_width, g_fb_height);
  bottom_axis->render(line_renderer, text_renderer, plot_area, g_fb_width, g_fb_height);
  line_renderer.draw(g_fb_width, g_fb_height);

  // 2. Apply scissor clipping to plot area
  splot::adapters::applyPlotAreaClip(plot_area);

  // 3. Render grid (clipped to plot area)
  line_renderer.beginBatch();
  grid->render(line_renderer, plot_area, g_fb_width, g_fb_height);

  // 4. Draw sine curve (clipped to plot area)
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

  // 5. Draw cosine curve (clipped to plot area)
  for (int i = 0; i < NUM_POINTS - 1; ++i) {
    double x0 = static_cast<double>(i) / static_cast<double>(NUM_POINTS - 1) * 10.0;
    double x1 = static_cast<double>(i + 1) / static_cast<double>(NUM_POINTS - 1) * 10.0;
    double y0 = std::cos(x0);
    double y1 = std::cos(x1);

    auto px0 = static_cast<float>(plot_area.dataToPixelX(x0));
    auto py0 = static_cast<float>(plot_area.dataToPixelY(y0));
    auto px1 = static_cast<float>(plot_area.dataToPixelX(x1));
    auto py1 = static_cast<float>(plot_area.dataToPixelY(y1));

    line_renderer.addSegment(splot::Point2F(pixelToNdcX(px0), pixelToNdcY(py0)),
                             splot::Point2F(pixelToNdcX(px1), pixelToNdcY(py1)),
                             splot::Color::rgb(0.2F, 0.6F, 1.0F),  // blue
                             2.0F);
  }

  line_renderer.draw(g_fb_width, g_fb_height);

  // 6. Reset scissor to full canvas for text rendering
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
        case SAPP_KEYCODE_G:
          grid->setEnabled(!grid->isEnabled());
          printf("Grid: %s\n", grid->isEnabled() ? "ON" : "OFF");
          break;
        case SAPP_KEYCODE_M: {
          auto minor = grid->minorGridConfig();
          minor.enabled = !minor.enabled;
          grid->setMinorGridConfig(minor);
          printf("Minor grid: %s\n", minor.enabled ? "ON" : "OFF");
          break;
        }
        case SAPP_KEYCODE_S: {
          current_style = (current_style + 1) % 3;
          auto style = static_cast<splot::GridLineStyle>(current_style);

          auto major = grid->majorGridConfig();
          major.style = style;
          grid->setMajorGridConfig(major);

          auto minor = grid->minorGridConfig();
          minor.style = style;
          grid->setMinorGridConfig(minor);

          printf("Grid style: %s\n", style_names[current_style]);
          break;
        }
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
      panner->onMouseButton(btn_evt);
      break;
    }

    case SAPP_EVENTTYPE_MOUSE_MOVE: {
      splot::MouseMoveEvent move_evt = splot::adapters::mouseMoveFromSokol(e);
      panner->onMouseMove(move_evt);
      break;
    }

    default:
      break;
  }
}

static void cleanup() {
  delete panner;
  delete magnifier;
  grid.reset();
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
  desc.window_title = "Splot - Grid Demo (M2.4)";
  desc.high_dpi = true;
  desc.logger.func = slog_func;
  return desc;
}
