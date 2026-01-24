/**
 * @file 03_curve_styles.cpp
 * @brief Tutorial 3: Curve Styles
 *
 * Renders the same small dataset (30 points) with each of the 6 CurveStyleType
 * values, vertically offset so all are visible simultaneously.
 *
 * Controls:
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
#include "splot/plot_series_data.h"
#include "splot/renderer.h"
#include "splot/sokol_adapter.h"
#include "splot/curve_style.h"
#include "splot/curve_attributes.h"

#include <array>
#include <cmath>
#include <memory>

namespace {

splot::Renderer g_renderer;
splot::Plot g_plot;

struct StyleDemo {
  std::unique_ptr<splot::PlotCurve<>> curve;
  splot::CurveStyleType style;
  const char* name;
};

std::array<StyleDemo, 6> g_demos;

void init() {
  g_renderer.init();

  constexpr size_t N = 30;
  constexpr double OFFSET = 3.0;  // vertical offset between curves

  struct StyleInfo {
    splot::CurveStyleType type;
    const char* name;
    float r, g, b;
  };

  const std::array<StyleInfo, 6> styles = { {
      { splot::CurveStyleType::Lines, "Lines", 0.2F, 0.6F, 0.9F },
      { splot::CurveStyleType::Dots, "Dots", 0.9F, 0.3F, 0.3F },
      { splot::CurveStyleType::LinesAndDots, "LinesAndDots", 0.3F, 0.8F, 0.3F },
      { splot::CurveStyleType::Steps, "Steps", 0.8F, 0.5F, 0.2F },
      { splot::CurveStyleType::StepsInverted, "StepsInverted", 0.6F, 0.3F, 0.8F },
      { splot::CurveStyleType::Sticks, "Sticks", 0.5F, 0.5F, 0.5F },
  } };

  for (size_t s = 0; s < 6; ++s) {
    auto data = std::make_unique<splot::VectorSeriesData>();
    double y_offset = static_cast<double>(5 - s) * OFFSET;

    for (size_t i = 0; i < N; ++i) {
      double t = static_cast<double>(i) / static_cast<double>(N - 1) * 10.0;
      double y = std::sin(t) + y_offset;
      data->pushBack(t, y);
    }

    g_demos[s].curve = std::make_unique<splot::PlotCurve<>>(std::move(data));
    g_demos[s].curve->setColor(styles[s].r, styles[s].g, styles[s].b);
    g_demos[s].curve->setLineWidth(2.0F);
    g_demos[s].curve->setStyle(styles[s].type);
    g_demos[s].style = styles[s].type;
    g_demos[s].name = styles[s].name;

    // Marker customization for Dots and LinesAndDots
    if (styles[s].type == splot::CurveStyleType::Dots ||
        styles[s].type == splot::CurveStyleType::LinesAndDots) {
      g_demos[s].curve->setMarkerShape(splot::MarkerShape::Circle);
      g_demos[s].curve->setMarkerSize(8.0F);
    }

    // Baseline for Sticks style
    if (styles[s].type == splot::CurveStyleType::Sticks) {
      double y_offset_val = static_cast<double>(5 - s) * OFFSET;
      g_demos[s].curve->setBaseline(y_offset_val);
    }
  }

  g_plot.init();
  for (auto& demo : g_demos) {
    g_plot.attachCurve(demo.curve.get());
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

sapp_desc sokol_main(int /*argc*/, char* /*argv*/[]) {
  sapp_desc desc{};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot Tutorial 3: Curve Styles";
  desc.high_dpi = true;
  desc.logger.func = slog_func;
  return desc;
}
