/**
 * @file 05_axes_and_grid.cpp
 * @brief Tutorial 5: Customizing Axes and Grid
 *
 * Demonstrates axis appearance (colors, tick count) and grid style
 * configuration (major solid, minor dotted). Includes a --dark flag
 * for theme switching.
 *
 * Usage: 05_axes_and_grid [--dark]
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
#include "splot/plot_axis.h"
#include "splot/plot_curve.h"
#include "splot/plot_grid.h"
#include "splot/plot_series_data.h"
#include "splot/renderer.h"
#include "splot/sokol_adapter.h"

#include <cmath>
#include <memory>

namespace {

bool g_dark_mode = false;

splot::Renderer g_renderer;
splot::Plot g_plot;
std::unique_ptr<splot::PlotCurve<>> g_curve;

void init() {
  g_renderer.init();

  // Generate data
  constexpr size_t N = 500;
  auto data = std::make_unique<splot::VectorSeriesData>();
  for (size_t i = 0; i < N; ++i) {
    double t = static_cast<double>(i) / static_cast<double>(N - 1) * 10.0;
    data->pushBack(t, std::sin(t) * std::exp(-t * 0.1));
  }

  g_curve = std::make_unique<splot::PlotCurve<>>(std::move(data));
  g_curve->setLineWidth(2.0F);

  g_plot.init();
  g_plot.attachCurve(g_curve.get());

  if (g_dark_mode) {
    // Dark theme
    g_curve->setColor(0.4F, 0.8F, 1.0F);

    g_plot.xAxis().setAxisColor(splot::Color::rgb(0.8F, 0.8F, 0.8F));
    g_plot.xAxis().setLabelColor(splot::Color::rgb(0.7F, 0.7F, 0.7F));
    g_plot.yAxis().setAxisColor(splot::Color::rgb(0.8F, 0.8F, 0.8F));
    g_plot.yAxis().setLabelColor(splot::Color::rgb(0.7F, 0.7F, 0.7F));

    g_plot.grid().setMajorGridConfig({
        .enabled = true,
        .style = splot::GridLineStyle::SOLID,
        .line_width = 1.0F,
        .color = splot::Color::rgba(0.4F, 0.4F, 0.4F, 0.6F),
    });
    g_plot.grid().setMinorGridConfig({
        .enabled = true,
        .style = splot::GridLineStyle::DOTTED,
        .line_width = 0.5F,
        .color = splot::Color::rgba(0.3F, 0.3F, 0.3F, 0.4F),
    });

    g_plot.setBackgroundColor(splot::Color::rgb(0.15F, 0.15F, 0.18F));
  } else {
    // Light theme with custom styling
    g_curve->setColor(0.1F, 0.4F, 0.7F);

    g_plot.xAxis().setAxisColor(splot::Color::rgb(0.3F, 0.3F, 0.3F));
    g_plot.xAxis().setLabelColor(splot::Color::rgb(0.2F, 0.2F, 0.2F));
    g_plot.yAxis().setAxisColor(splot::Color::rgb(0.3F, 0.3F, 0.3F));
    g_plot.yAxis().setLabelColor(splot::Color::rgb(0.2F, 0.2F, 0.2F));

    g_plot.grid().setMajorGridConfig({
        .enabled = true,
        .style = splot::GridLineStyle::SOLID,
        .line_width = 1.0F,
        .color = splot::Color::rgba(0.7F, 0.7F, 0.7F, 0.5F),
    });
    g_plot.grid().setMinorGridConfig({
        .enabled = true,
        .style = splot::GridLineStyle::DASHED,
        .line_width = 0.5F,
        .color = splot::Color::rgba(0.8F, 0.8F, 0.8F, 0.4F),
    });
  }

  g_plot.xAxis().setMajorTickCount(10);
  g_plot.yAxis().setMajorTickCount(8);
}

void frame() {
  int w = g_renderer.canvasWidth();
  int h = g_renderer.canvasHeight();

  if (g_dark_mode) {
    g_renderer.setClearColor(splot::Color::rgb(0.1F, 0.1F, 0.12F));
  } else {
    g_renderer.setClearColor(splot::Color::rgb(1.0F, 1.0F, 1.0F));
  }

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
  CLI::App app{ "Splot Tutorial 5: Axes and Grid" };

  app.add_flag("--dark", g_dark_mode, "Use dark theme");

  CLI11_PARSE(app, argc, argv);

  sapp_desc desc{};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot Tutorial 5: Axes and Grid";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return 0;
}
