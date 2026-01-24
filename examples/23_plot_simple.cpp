/**
 * @file 23_plot_simple.cpp
 * @brief High-level Plot API demo
 *
 * Demonstrates the simplified Plot API:
 * - Create a Plot (axes, grid, interaction built-in)
 * - Attach curves with data
 * - Mouse wheel zoom, middle-button pan, right-button rect zoom
 *
 * This example achieves the same result as examples 09-14 combined,
 * in a fraction of the code.
 *
 * Controls:
 * - Mouse wheel: Zoom in/out
 * - Middle mouse drag: Pan
 * - Right mouse drag: Rectangle zoom
 * - R: Reset to auto-scale
 * - Escape: Quit
 */

// Include CLI11 BEFORE Sokol to avoid macro conflicts
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#include <cli11/CLI11.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#define SOKOL_IMPL
#define SOKOL_NO_ENTRY  // We define our own main() to use CLI11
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

bool g_no_decimation = false;

splot::Renderer g_renderer;
splot::Plot g_plot;

// Curves (externally owned, attached to plot)
std::unique_ptr<splot::PlotCurve<>> g_curve1;
std::unique_ptr<splot::PlotCurve<>> g_curve2;
std::unique_ptr<splot::PlotCurve<>> g_curve3;

void generateData() {
  constexpr size_t N = 10000;

  auto data1 = std::make_unique<splot::VectorSeriesData>();
  auto data2 = std::make_unique<splot::VectorSeriesData>();
  auto data3 = std::make_unique<splot::VectorSeriesData>();

  for (size_t i = 0; i < N; ++i) {
    double t = static_cast<double>(i) / static_cast<double>(N - 1) * 20.0;
    data1->pushBack(t, std::sin(t));
    data2->pushBack(t, std::cos(t) * 0.8);
    data3->pushBack(t, std::sin(t * 2.0) * 0.5 + std::cos(t * 0.5) * 0.3);
  }

  g_curve1 = std::make_unique<splot::PlotCurve<>>(std::move(data1));
  g_curve1->setColor(0.2F, 0.6F, 0.9F);
  g_curve1->setLineWidth(2.0F);

  g_curve2 = std::make_unique<splot::PlotCurve<>>(std::move(data2));
  g_curve2->setColor(0.9F, 0.3F, 0.3F);
  g_curve2->setLineWidth(2.0F);

  g_curve3 = std::make_unique<splot::PlotCurve<>>(std::move(data3));
  g_curve3->setColor(0.3F, 0.8F, 0.3F);
  g_curve3->setLineWidth(2.0F);
}

void init() {
  g_renderer.init();

  generateData();

  g_plot.init();
  g_plot.setRectZoomEnabled(true);
  g_plot.attachCurve(g_curve1.get());
  g_plot.attachCurve(g_curve2.get());
  g_plot.attachCurve(g_curve3.get());

  if (g_no_decimation) {
    g_curve1->setDecimationEnabled(false);
    g_curve2->setDecimationEnabled(false);
    g_curve3->setDecimationEnabled(false);
  }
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

int main(int argc, char* argv[]) {
  CLI::App app{ "Splot - High-Level Plot API" };

  app.add_flag("--no-decimation", g_no_decimation, "Disable decimation to render all data points");

  CLI11_PARSE(app, argc, argv);

  sapp_desc desc{};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot - High-Level Plot API";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return 0;
}
