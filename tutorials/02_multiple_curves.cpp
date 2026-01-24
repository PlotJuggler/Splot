/**
 * @file 02_multiple_curves.cpp
 * @brief Tutorial 2: Multiple Curves
 *
 * Plots sin, cos, and a composite wave as three curves
 * with distinct colors and line widths.
 *
 * Usage: 02_multiple_curves [--points N]
 *
 * Controls:
 * - Mouse wheel: Zoom in/out
 * - Middle mouse drag: Pan
 * - Escape: Quit
 */

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#include <cli11/CLI11.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#define SOKOL_IMPL
#define SOKOL_NO_ENTRY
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

size_t g_num_points = 1000;

splot::Renderer g_renderer;
splot::Plot g_plot;
std::unique_ptr<splot::PlotCurve<>> g_curve_sin;
std::unique_ptr<splot::PlotCurve<>> g_curve_cos;
std::unique_ptr<splot::PlotCurve<>> g_curve_composite;

void init() {
  g_renderer.init();

  auto data_sin = std::make_unique<splot::VectorSeriesData>();
  auto data_cos = std::make_unique<splot::VectorSeriesData>();
  auto data_composite = std::make_unique<splot::VectorSeriesData>();

  for (size_t i = 0; i < g_num_points; ++i) {
    double t = static_cast<double>(i) / static_cast<double>(g_num_points - 1) * 20.0;
    data_sin->pushBack(t, std::sin(t));
    data_cos->pushBack(t, std::cos(t) * 0.8);
    data_composite->pushBack(t, std::sin(t * 2.0) * 0.5 + std::cos(t * 0.5) * 0.3);
  }

  g_curve_sin = std::make_unique<splot::PlotCurve<>>(std::move(data_sin));
  g_curve_sin->setColor(0.2F, 0.6F, 0.9F);
  g_curve_sin->setLineWidth(2.0F);

  g_curve_cos = std::make_unique<splot::PlotCurve<>>(std::move(data_cos));
  g_curve_cos->setColor(0.9F, 0.3F, 0.3F);
  g_curve_cos->setLineWidth(2.5F);

  g_curve_composite = std::make_unique<splot::PlotCurve<>>(std::move(data_composite));
  g_curve_composite->setColor(0.3F, 0.8F, 0.3F);
  g_curve_composite->setLineWidth(1.5F);

  g_plot.init();
  g_plot.attachCurve(g_curve_sin.get());
  g_plot.attachCurve(g_curve_cos.get());
  g_plot.attachCurve(g_curve_composite.get());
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

int main(int argc, char* argv[]) {
  CLI::App app{ "Splot Tutorial 2: Multiple Curves" };

  app.add_option("--points", g_num_points, "Number of data points")->default_val(1000);

  CLI11_PARSE(app, argc, argv);

  sapp_desc desc{};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot Tutorial 2: Multiple Curves";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return 0;
}
