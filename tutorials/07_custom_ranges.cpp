/**
 * @file 07_custom_ranges.cpp
 * @brief Tutorial 7: Manual Ranges and Margins
 *
 * Demonstrates disabling auto-scale, explicit axis ranges, margins,
 * and background color. Plots a full dataset but shows only a windowed
 * portion via explicit X/Y ranges.
 *
 * Usage: 07_custom_ranges [--x-min V] [--x-max V] [--y-min V] [--y-max V]
 *
 * Controls:
 * - Mouse wheel: Zoom in/out
 * - Middle mouse drag: Pan
 * - R: Reset to auto-scale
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

double g_x_min = 5.0;
double g_x_max = 15.0;
double g_y_min = -1.5;
double g_y_max = 1.5;

splot::Renderer g_renderer;
splot::Plot g_plot;
std::unique_ptr<splot::PlotCurve<>> g_curve;

void init() {
  g_renderer.init();

  // Generate a long signal
  constexpr size_t N = 2000;
  auto data = std::make_unique<splot::VectorSeriesData>();
  for (size_t i = 0; i < N; ++i) {
    double t = static_cast<double>(i) / static_cast<double>(N - 1) * 30.0;
    double y = std::sin(t) * std::cos(t * 0.3);
    data->pushBack(t, y);
  }

  g_curve = std::make_unique<splot::PlotCurve<>>(std::move(data));
  g_curve->setColor(0.2F, 0.5F, 0.8F);
  g_curve->setLineWidth(2.0F);

  g_plot.init();
  g_plot.attachCurve(g_curve.get());

  // Disable auto-scale and set explicit ranges
  g_plot.setAutoScaleEnabled(false);
  g_plot.setXRange({ g_x_min, g_x_max });
  g_plot.setYRange({ g_y_min, g_y_max });

  // Custom margins (left, right, top, bottom)
  g_plot.setMargins({ 80, 20, 20, 50 });

  // Light blue plot area background
  g_plot.setBackgroundColor(splot::Color::rgba(0.95F, 0.97F, 1.0F, 1.0F));
}

void frame() {
  int w = g_renderer.canvasWidth();
  int h = g_renderer.canvasHeight();

  g_renderer.setClearColor(splot::Color::rgb(0.92F, 0.92F, 0.92F));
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
  CLI::App app{ "Splot Tutorial 7: Custom Ranges" };

  app.add_option("--x-min", g_x_min, "X axis minimum")->default_val(5.0);
  app.add_option("--x-max", g_x_max, "X axis maximum")->default_val(15.0);
  app.add_option("--y-min", g_y_min, "Y axis minimum")->default_val(-1.5);
  app.add_option("--y-max", g_y_max, "Y axis maximum")->default_val(1.5);

  CLI11_PARSE(app, argc, argv);

  sapp_desc desc{};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot Tutorial 7: Custom Ranges";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return 0;
}
