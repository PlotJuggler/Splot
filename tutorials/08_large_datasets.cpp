/**
 * @file 08_large_datasets.cpp
 * @brief Tutorial 8: Million Points
 *
 * Generates a complex multi-frequency signal with 1M points and renders
 * it with automatic M4 decimation. Use --no-decimation to compare
 * performance without it.
 *
 * Usage: 08_large_datasets [--points N] [--no-decimation]
 *
 * Controls:
 * - Mouse wheel: Zoom in/out
 * - Middle mouse drag: Pan
 * - Right mouse drag: Rectangle zoom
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
#include "sokol_time.h"

#include "splot/plot.h"
#include "splot/plot_curve.h"
#include "splot/plot_series_data.h"
#include "splot/renderer.h"
#include "splot/sokol_adapter.h"

#include <cmath>
#include <cstdio>
#include <memory>

namespace {

size_t g_num_points = 1000000;
bool g_no_decimation = false;

splot::Renderer g_renderer;
splot::Plot g_plot;
std::unique_ptr<splot::PlotCurve<>> g_curve;

uint64_t g_last_time = 0;
int g_frame_count = 0;

void init() {
  g_renderer.init();
  stm_setup();

  // Generate complex multi-frequency signal
  auto data = std::make_unique<splot::VectorSeriesData>();
  for (size_t i = 0; i < g_num_points; ++i) {
    double t = static_cast<double>(i) / static_cast<double>(g_num_points - 1) * 100.0;
    double y = std::sin(t) + 0.5 * std::sin(5.0 * t) + 0.25 * std::cos(13.0 * t) +
               0.1 * std::sin(37.0 * t);
    data->pushBack(t, y);
  }

  g_curve = std::make_unique<splot::PlotCurve<>>(std::move(data));
  g_curve->setColor(0.2F, 0.5F, 0.8F);
  g_curve->setLineWidth(1.5F);

  if (g_no_decimation) {
    g_curve->setDecimationEnabled(false);
  }

  g_plot.init();
  g_plot.setRectZoomEnabled(true);
  g_plot.attachCurve(g_curve.get());

  g_last_time = stm_now();
  std::printf("Rendering %zu points (decimation: %s)\n", g_num_points,
              g_curve->isDecimationEnabled() ? "ON" : "OFF");
}

void frame() {
  int w = g_renderer.canvasWidth();
  int h = g_renderer.canvasHeight();

  g_renderer.setClearColor(splot::Color::rgb(1.0F, 1.0F, 1.0F));
  g_renderer.beginFrame();
  g_plot.render(w, h);
  g_renderer.endFrame();

  // Print FPS every 60 frames
  g_frame_count++;
  if (g_frame_count % 60 == 0) {
    uint64_t now = stm_now();
    double elapsed = stm_sec(stm_diff(now, g_last_time));
    double fps = 60.0 / elapsed;
    std::printf("FPS: %.1f\n", fps);
    g_last_time = now;
  }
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
  CLI::App app{ "Splot Tutorial 8: Large Datasets" };

  app.add_option("--points", g_num_points, "Number of data points")->default_val(1000000);
  app.add_flag("--no-decimation", g_no_decimation, "Disable M4 decimation");

  CLI11_PARSE(app, argc, argv);

  sapp_desc desc{};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot Tutorial 8: Large Datasets";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return 0;
}
