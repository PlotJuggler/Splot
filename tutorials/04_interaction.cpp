/**
 * @file 04_interaction.cpp
 * @brief Tutorial 4: Zoom and Pan
 *
 * Renders a dense signal (10000 pts) and enables all three interaction modes:
 * zoom (scroll), pan (middle-drag), and rectangle zoom (right-drag).
 * Press 'R' to reset to auto-scale.
 *
 * Controls:
 * - Mouse wheel: Zoom in/out
 * - Middle mouse drag: Pan
 * - Right mouse drag: Rectangle zoom
 * - R: Reset to auto-scale
 * - Escape: Quit
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/plot.h"
#include "splot/plot_curve.h"
#include "splot/plot_series_data.h"
#include "splot/renderer.h"
#include "splot/sokol_adapter.h"

#include <cmath>
#include <memory>

namespace {

splot::Renderer g_renderer;
splot::Plot g_plot;
std::unique_ptr<splot::PlotCurve<>> g_curve;

void init() {
  g_renderer.init();

  // Generate a dense multi-frequency signal
  constexpr size_t N = 10000;
  auto data = std::make_unique<splot::VectorSeriesData>();

  for (size_t i = 0; i < N; ++i) {
    double t = static_cast<double>(i) / static_cast<double>(N - 1) * 50.0;
    double y = std::sin(t) + 0.5 * std::sin(3.0 * t) + 0.25 * std::sin(7.0 * t);
    data->pushBack(t, y);
  }

  g_curve = std::make_unique<splot::PlotCurve<>>(std::move(data));
  g_curve->setColor(0.2F, 0.4F, 0.8F);
  g_curve->setLineWidth(1.5F);

  g_plot.init();
  g_plot.setZoomEnabled(true);
  g_plot.setPanEnabled(true);
  g_plot.setRectZoomEnabled(true);
  g_plot.attachCurve(g_curve.get());
}

void frame() {
  int w = g_renderer.canvasWidth();
  int h = g_renderer.canvasHeight();

  g_renderer.setClearColor(splot::Color::rgb(1.0F, 1.0F, 1.0F));
  g_renderer.beginFrame();
  g_plot.render(w, h);
  g_renderer.endFrame();
}

void event(const sapp_event* e) {
  switch (e->type) {
    case SAPP_EVENTTYPE_MOUSE_SCROLL: {
      splot::ScrollEvent scroll = splot::adapters::fromSokol(e);
      g_plot.onScroll(scroll);
      break;
    }
    case SAPP_EVENTTYPE_MOUSE_DOWN:
    case SAPP_EVENTTYPE_MOUSE_UP: {
      splot::MouseButtonEvent btn = splot::adapters::mouseButtonFromSokol(e);
      g_plot.onMouseButton(btn);
      break;
    }
    case SAPP_EVENTTYPE_MOUSE_MOVE: {
      splot::MouseMoveEvent move = splot::adapters::mouseMoveFromSokol(e);
      g_plot.onMouseMove(move);
      break;
    }
    case SAPP_EVENTTYPE_KEY_DOWN: {
      if (e->key_code == SAPP_KEYCODE_ESCAPE) {
        sapp_request_quit();
        return;
      }
      if (e->key_code == SAPP_KEYCODE_R) {
        g_plot.autoScale(0.05);
        return;
      }
      splot::KeyEvent key = splot::adapters::keyFromSokol(e);
      g_plot.onKey(key);
      break;
    }
    case SAPP_EVENTTYPE_KEY_UP: {
      splot::KeyEvent key = splot::adapters::keyFromSokol(e);
      g_plot.onKey(key);
      break;
    }
    default:
      break;
  }
}

void cleanup() {
  g_renderer.shutdown();
}

}  // namespace

sapp_desc sokol_main(int /*argc*/, char* /*argv*/[]) {
  sapp_desc desc{};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot Tutorial 4: Zoom and Pan";
  desc.high_dpi = true;
  desc.logger.func = slog_func;
  return desc;
}
