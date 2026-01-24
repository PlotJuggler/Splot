/**
 * @file 09_streaming.cpp
 * @brief Tutorial 9: Streaming Data
 *
 * Simulates a live sensor feed by appending points every frame.
 * The plot scrolls to show the last N seconds of data using a
 * sliding X window.
 *
 * Usage: 09_streaming [--rate N] [--window W]
 *
 * Controls:
 * - Mouse wheel: Zoom Y axis
 * - R: Reset to auto-scale
 * - Space: Pause/resume streaming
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
#include <vector>

namespace {

size_t g_rate = 10000;  // points per second
double g_window = 5.0;  // visible window in seconds

splot::Renderer g_renderer;
splot::Plot g_plot;
std::unique_ptr<splot::PlotCurve<splot::VectorSeriesData>> g_curve;

uint64_t g_last_time = 0;
double g_time_cursor = 0.0;
bool g_streaming = true;

void init() {
  g_renderer.init();
  stm_setup();

  auto data = std::make_unique<splot::VectorSeriesData>();
  g_curve = std::make_unique<splot::PlotCurve<splot::VectorSeriesData>>(std::move(data));
  g_curve->setColor(0.2F, 0.6F, 0.9F);
  g_curve->setLineWidth(1.5F);

  g_plot.init();
  g_plot.attachCurve(g_curve.get());

  // Start with auto-scale disabled - we'll control X range manually
  g_plot.setAutoScaleEnabled(false);
  g_plot.setXRange({ 0.0, g_window });
  g_plot.setYRange({ -2.0, 2.0 });

  g_last_time = stm_now();
  std::printf("Streaming at %zu pts/sec, window: %.1f sec\n", g_rate, g_window);
}

void frame() {
  int w = g_renderer.canvasWidth();
  int h = g_renderer.canvasHeight();

  if (g_streaming) {
    // Calculate how many points to add this frame
    uint64_t now = stm_now();
    double dt = stm_sec(stm_diff(now, g_last_time));
    g_last_time = now;

    size_t points_to_add = static_cast<size_t>(static_cast<double>(g_rate) * dt);
    if (points_to_add > 0) {
      double time_step = dt / static_cast<double>(points_to_add);

      // Generate and append points as a batch
      std::vector<splot::Point2D> batch;
      batch.reserve(points_to_add);

      for (size_t i = 0; i < points_to_add; ++i) {
        double t = g_time_cursor;
        double y = std::sin(t * 3.0) + 0.5 * std::sin(t * 7.0) + 0.2 * std::cos(t * 13.0);
        batch.push_back({ t, y });
        g_time_cursor += time_step;
      }

      g_curve->data().pushBatch(batch);
      g_curve->invalidate();

      // Slide the X window
      if (g_time_cursor > g_window) {
        g_plot.setXRange({ g_time_cursor - g_window, g_time_cursor });
      }
    }
  } else {
    // Keep last_time updated while paused so we don't get a burst on resume
    g_last_time = stm_now();
  }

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
      if (e->key_code == SAPP_KEYCODE_SPACE) {
        g_streaming = !g_streaming;
        std::printf("Streaming: %s\n", g_streaming ? "ON" : "OFF");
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
  CLI::App app{ "Splot Tutorial 9: Streaming Data" };

  app.add_option("--rate", g_rate, "Points per second")->default_val(10000);
  app.add_option("--window", g_window, "Visible time window in seconds")->default_val(5.0);

  CLI11_PARSE(app, argc, argv);

  sapp_desc desc{};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot Tutorial 9: Streaming Data";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return 0;
}
