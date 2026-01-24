/**
 * @file 06_interactive_legends.cpp
 * @brief Tutorial 6: Interactive Legends
 *
 * Demonstrates the legend API with click-to-toggle curve visibility.
 * Four curves are displayed with a legend in the top-right corner.
 * Click a legend item to show/hide the corresponding curve.
 *
 * Controls:
 * - Click legend item: Toggle curve visibility
 * - Mouse wheel: Zoom in/out
 * - Middle mouse drag: Pan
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
#include "splot/plot_legend.h"
#include "splot/plot_series_data.h"
#include "splot/renderer.h"
#include "splot/sokol_adapter.h"

#include <array>
#include <cmath>
#include <memory>

namespace {

splot::Renderer g_renderer;
splot::Plot g_plot;

struct CurveEntry {
  std::unique_ptr<splot::PlotCurve<>> curve;
  std::shared_ptr<splot::LegendItem> legend_item;
};

std::array<CurveEntry, 4> g_curves;

void init() {
  g_renderer.init();

  struct CurveInfo {
    const char* name;
    float r, g, b;
  };

  const std::array<CurveInfo, 4> infos = { {
      { "Sine", 0.2F, 0.6F, 0.9F },
      { "Cosine", 0.9F, 0.3F, 0.3F },
      { "Sawtooth", 0.3F, 0.8F, 0.3F },
      { "Damped", 0.8F, 0.5F, 0.2F },
  } };

  constexpr size_t N = 500;

  for (size_t c = 0; c < 4; ++c) {
    auto data = std::make_unique<splot::VectorSeriesData>();

    for (size_t i = 0; i < N; ++i) {
      double t = static_cast<double>(i) / static_cast<double>(N - 1) * 20.0;
      double y = 0.0;

      switch (c) {
        case 0:
          y = std::sin(t);
          break;
        case 1:
          y = std::cos(t);
          break;
        case 2:
          y = 2.0 * (t / 6.28 - std::floor(t / 6.28 + 0.5));
          break;
        case 3:
          y = std::sin(t * 2.0) * std::exp(-t * 0.1);
          break;
      }

      data->pushBack(t, y);
    }

    g_curves[c].curve = std::make_unique<splot::PlotCurve<>>(std::move(data));
    g_curves[c].curve->setColor(infos[c].r, infos[c].g, infos[c].b);
    g_curves[c].curve->setLineWidth(2.0F);
  }

  g_plot.init();

  for (size_t c = 0; c < 4; ++c) {
    g_plot.attachCurve(g_curves[c].curve.get());

    // Add legend item with click callback to toggle visibility
    auto item = g_plot.legend().addItem(infos[c].name,
                                        splot::Color::rgb(infos[c].r, infos[c].g, infos[c].b));

    g_curves[c].legend_item = item;

    // Capture by index to avoid dangling references
    item->setOnClicked([c]() {
      auto& curve = g_curves[c].curve;
      auto& legend_item = g_curves[c].legend_item;

      bool visible = curve->isVisible();
      curve->setVisible(!visible);

      // Gray out text when curve is hidden
      if (visible) {
        legend_item->setTextColor(splot::Color::gray());
      } else {
        legend_item->setTextColor(splot::Color::black());
      }
    });
  }

  g_plot.setLegendVisible(true);
  g_plot.setLegendPosition(splot::LegendPosition::TopRight);

  // Customize legend style
  splot::LegendStyle style;
  style.background = splot::Color::rgba(1.0F, 1.0F, 1.0F, 0.9F);
  style.border = splot::Color::rgba(0.4F, 0.4F, 0.4F, 0.8F);
  style.font_size = 14.0F;
  style.padding = 10.0F;
  style.item_spacing = 5.0F;
  g_plot.legend().setStyle(style);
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
  desc.window_title = "Splot Tutorial 6: Interactive Legends";
  desc.high_dpi = true;
  desc.logger.func = slog_func;
  return desc;
}
