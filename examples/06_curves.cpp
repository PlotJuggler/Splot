/**
 * @file 06_curves.cpp
 * @brief Curve rendering example - Milestone M2.2
 *
 * Demonstrates all 6 curve styles simultaneously in a grid layout:
 * - Lines: Connected line segments
 * - Dots: Markers only
 * - LinesAndDots: Both lines and markers
 * - Steps: Horizontal then vertical (staircase)
 * - StepsInverted: Vertical then horizontal
 * - Sticks: Vertical lines from baseline
 *
 * Controls:
 * - Escape: Quit
 */

#define SOKOL_IMPL
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/curve_attributes.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/point.h"
#include "splot/plot_area.h"
#include "splot/plot_curve.h"
#include "splot/plot_series_data.h"
#include "splot/renderer.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <deque>
#include <memory>
#include <vector>

namespace {

constexpr float PI = 3.14159265358979F;
constexpr int GRID_COLS = 3;
constexpr int GRID_ROWS = 2;
constexpr int MARGIN = 10;

splot::Renderer renderer;
splot::LineRenderer line_renderer;
splot::MarkerRenderer marker_renderer;

// 6 plot areas (one per style) and 6 curves
std::array<splot::PlotArea, 6> plot_areas;
std::array<std::unique_ptr<splot::PlotCurve<>>, 6> curves;

// Style names for labels
const char* style_names[6] = {
  "Lines", "Dots", "LinesAndDots", "Steps", "StepsInverted", "Sticks"
};

splot::CurveStyleType styles[6] = {
  splot::CurveStyleType::Lines,         splot::CurveStyleType::Dots,
  splot::CurveStyleType::LinesAndDots,  splot::CurveStyleType::Steps,
  splot::CurveStyleType::StepsInverted, splot::CurveStyleType::Sticks
};

// Colors for each curve (to differentiate them)
float colors[6][3] = { { 0.2F, 0.6F, 1.0F },    // Blue
                       { 1.0F, 0.4F, 0.2F },    // Orange
                       { 0.3F, 0.8F, 0.3F },    // Green
                       { 0.8F, 0.2F, 0.8F },    // Magenta
                       { 0.9F, 0.8F, 0.2F },    // Yellow
                       { 0.2F, 0.8F, 0.9F } };  // Cyan

// Cached framebuffer dimensions
int g_fb_width = 1280;
int g_fb_height = 720;

// Convert pixel coordinates to NDC
float pixelToNdcX(float px) {
  return (px / static_cast<float>(g_fb_width)) * 2.0F - 1.0F;
}

float pixelToNdcY(float py) {
  return 1.0F - (py / static_cast<float>(g_fb_height)) * 2.0F;
}

void generateData() {
  // Generate sinusoidal test data
  const size_t num_points = 50;  // Moderate for clear visualization
  std::vector<double> x_data(num_points);
  std::vector<double> y_data(num_points);

  for (size_t i = 0; i < num_points; ++i) {
    double t = static_cast<double>(i) / static_cast<double>(num_points - 1) * 10.0;
    x_data[i] = t;
    y_data[i] = std::sin(t * 2.0 * static_cast<double>(PI) / 5.0) +
                0.3 * std::sin(t * 2.0 * static_cast<double>(PI));
  }

  // Create 6 curves (one per style)
  for (size_t i = 0; i < 6; ++i) {
    auto data = std::make_unique<splot::VectorSeriesData>();
    std::deque<double> xd(x_data.begin(), x_data.end());
    std::deque<double> yd(y_data.begin(), y_data.end());
    data->setData(std::move(xd), std::move(yd));
    curves[i] = std::make_unique<splot::PlotCurve<>>(std::move(data));

    curves[i]->setStyle(styles[i]);
    curves[i]->setColor(colors[i][0], colors[i][1], colors[i][2]);
    curves[i]->setLineWidth(1.0F);
    curves[i]->setMarkerSize(2.0F);
    curves[i]->setMarkerShape(splot::MarkerShape::Circle);
  }
}

void updatePlotAreas(int fb_width, int fb_height) {
  // Calculate subplot dimensions
  const int subplot_width = (fb_width - MARGIN * (GRID_COLS + 1)) / GRID_COLS;
  const int subplot_height = (fb_height - MARGIN * (GRID_ROWS + 1)) / GRID_ROWS;

  // Set up each plot area in grid
  for (int row = 0; row < GRID_ROWS; ++row) {
    for (int col = 0; col < GRID_COLS; ++col) {
      size_t idx = static_cast<size_t>(row * GRID_COLS + col);

      plot_areas[idx].setCanvasSize(subplot_width, subplot_height);
      plot_areas[idx].setMargins(splot::Margins{ 40, 10, 30, 40 });  // left, right, top, bottom

      // Position the plot area within the full window
      // We'll handle this by adjusting NDC coordinates in rendering

      // Auto-scale from data
      splot::RectF data_bounds = curves[idx]->data().bounds();
      plot_areas[idx].autoScale(data_bounds, 0.05);
    }
  }
}

void drawAxes(int subplot_idx) {
  const splot::PlotArea& area = plot_areas[static_cast<size_t>(subplot_idx)];

  int left = area.left();
  int right = area.right();
  int top = area.top();
  int bottom = area.bottom();

  // Calculate subplot position in full window
  int row = subplot_idx / GRID_COLS;
  int col = subplot_idx % GRID_COLS;

  const int subplot_width = (g_fb_width - MARGIN * (GRID_COLS + 1)) / GRID_COLS;
  const int subplot_height = (g_fb_height - MARGIN * (GRID_ROWS + 1)) / GRID_ROWS;

  int subplot_left = MARGIN + col * (subplot_width + MARGIN);
  int subplot_top = MARGIN + row * (subplot_height + MARGIN);

  // Convert local plot coordinates to global window coordinates
  float global_left = pixelToNdcX(static_cast<float>(subplot_left + left));
  float global_right = pixelToNdcX(static_cast<float>(subplot_left + right));
  float global_top = pixelToNdcY(static_cast<float>(subplot_top + top));
  float global_bottom = pixelToNdcY(static_cast<float>(subplot_top + bottom));

  // Draw axis frame (gray)
  float gray = 0.4F;
  float axis_width = 1.0F;

  splot::Color gray_color = splot::Color::rgb(gray, gray, gray);
  line_renderer.addSegment(splot::Point2F(global_left, global_bottom),
                           splot::Point2F(global_right, global_bottom), gray_color, axis_width);
  line_renderer.addSegment(splot::Point2F(global_left, global_top),
                           splot::Point2F(global_left, global_bottom), gray_color, axis_width);
  line_renderer.addSegment(splot::Point2F(global_right, global_top),
                           splot::Point2F(global_right, global_bottom), gray_color, axis_width);
  line_renderer.addSegment(splot::Point2F(global_left, global_top),
                           splot::Point2F(global_right, global_top), gray_color, axis_width);

  // Draw baseline at y=0 for Sticks style
  if (styles[subplot_idx] == splot::CurveStyleType::Sticks) {
    float baseline_y = static_cast<float>(area.dataToPixelY(0.0));
    float global_baseline =
        pixelToNdcY(static_cast<float>(subplot_top + static_cast<int>(baseline_y)));
    line_renderer.addSegment(splot::Point2F(global_left, global_baseline),
                             splot::Point2F(global_right, global_baseline),
                             splot::Color::rgba(0.6F, 0.6F, 0.6F, 0.5F), 1.0F);
  }

  // Draw title text (simple, using line segments to spell out style name)
  // For now, we'll skip text rendering as we don't have font support yet
  // The user can identify styles by their visual appearance
}

void renderSubplot(int subplot_idx) {
  // Calculate subplot position
  int row = subplot_idx / GRID_COLS;
  int col = subplot_idx % GRID_COLS;

  const int subplot_width = (g_fb_width - MARGIN * (GRID_COLS + 1)) / GRID_COLS;
  const int subplot_height = (g_fb_height - MARGIN * (GRID_ROWS + 1)) / GRID_ROWS;

  int subplot_left = MARGIN + col * (subplot_width + MARGIN);
  int subplot_top = MARGIN + row * (subplot_height + MARGIN);

  // We need to transform the curve coordinates to the subplot's position
  // This requires creating a temporary modified plot area or adjusting coordinates

  // For now, we'll use a simpler approach: render directly and adjust NDC after
  // Actually, PlotArea already handles this internally, but we need to adjust the final NDC

  // The issue is that PlotCurve renders to the full window's NDC space.
  // We need to render each subplot to its own region.

  // Workaround: We'll need to modify how we render. Let me create a helper that
  // transforms from subplot-local pixels to global NDC.

  drawAxes(subplot_idx);

  // For the curve, we need to manually transform points
  // Let's do this by rendering the curve data manually for now
  const splot::PlotSeriesData& data = curves[static_cast<size_t>(subplot_idx)]->data();
  const splot::PlotArea& area = plot_areas[static_cast<size_t>(subplot_idx)];
  const size_t count = data.size();

  if (count < 2) {
    return;
  }

  const splot::CurveStyleType style = styles[subplot_idx];
  const float* color = colors[subplot_idx];

  // Helper lambda to convert data point to global NDC
  auto dataToGlobalNdc = [&](double data_x, double data_y) -> std::pair<float, float> {
    double px = area.dataToPixelX(data_x);
    double py = area.dataToPixelY(data_y);
    float global_px = static_cast<float>(subplot_left) + static_cast<float>(px);
    float global_py = static_cast<float>(subplot_top) + static_cast<float>(py);
    return { pixelToNdcX(global_px), pixelToNdcY(global_py) };
  };

  // Render based on style
  if (style == splot::CurveStyleType::Lines || style == splot::CurveStyleType::LinesAndDots) {
    // Line strip
    std::vector<float> ndc_points(count * 2);
    for (size_t i = 0; i < count; ++i) {
      const splot::Point2D pt = data.sample(i);
      auto [ndc_x, ndc_y] = dataToGlobalNdc(pt.x, pt.y);
      ndc_points[i * 2] = ndc_x;
      ndc_points[i * 2 + 1] = ndc_y;
    }
    line_renderer.addLineStrip(ndc_points.data(), static_cast<uint32_t>(count),
                               splot::Color::rgb(color[0], color[1], color[2]), 1.0F);
  }

  if (style == splot::CurveStyleType::Dots || style == splot::CurveStyleType::LinesAndDots) {
    // Markers
    for (size_t i = 0; i < count; ++i) {
      const splot::Point2D pt = data.sample(i);
      auto [ndc_x, ndc_y] = dataToGlobalNdc(pt.x, pt.y);
      marker_renderer.addMarker(splot::Point2F(ndc_x, ndc_y), 2.0F,
                                splot::Color::rgb(color[0], color[1], color[2]),
                                splot::MarkerShape::Circle);
    }
  }

  if (style == splot::CurveStyleType::Steps) {
    // Horizontal then vertical
    for (size_t i = 0; i < count - 1; ++i) {
      const splot::Point2D p0 = data.sample(i);
      const splot::Point2D p1 = data.sample(i + 1);
      auto [x0, y0] = dataToGlobalNdc(p0.x, p0.y);
      auto [x1, y1] = dataToGlobalNdc(p1.x, p1.y);
      splot::Color curve_color = splot::Color::rgb(color[0], color[1], color[2]);
      // Horizontal at y0
      line_renderer.addSegment(splot::Point2F(x0, y0), splot::Point2F(x1, y0), curve_color, 1.0F);
      // Vertical at x1
      line_renderer.addSegment(splot::Point2F(x1, y0), splot::Point2F(x1, y1), curve_color, 1.0F);
    }
  }

  if (style == splot::CurveStyleType::StepsInverted) {
    // Vertical then horizontal
    for (size_t i = 0; i < count - 1; ++i) {
      const splot::Point2D p0 = data.sample(i);
      const splot::Point2D p1 = data.sample(i + 1);
      auto [x0, y0] = dataToGlobalNdc(p0.x, p0.y);
      auto [x1, y1] = dataToGlobalNdc(p1.x, p1.y);
      splot::Color curve_color = splot::Color::rgb(color[0], color[1], color[2]);
      // Vertical at x0
      line_renderer.addSegment(splot::Point2F(x0, y0), splot::Point2F(x0, y1), curve_color, 1.0F);
      // Horizontal at y1
      line_renderer.addSegment(splot::Point2F(x0, y1), splot::Point2F(x1, y1), curve_color, 1.0F);
    }
  }

  if (style == splot::CurveStyleType::Sticks) {
    // Vertical lines from baseline
    double baseline = 0.0;
    auto [_, y_base] = dataToGlobalNdc(0.0, baseline);
    (void)_;  // Suppress unused warning
    for (size_t i = 0; i < count; ++i) {
      const splot::Point2D pt = data.sample(i);
      auto [x, y] = dataToGlobalNdc(pt.x, pt.y);
      line_renderer.addSegment(splot::Point2F(x, y_base), splot::Point2F(x, y),
                               splot::Color::rgb(color[0], color[1], color[2]), 1.0F);
    }
  }
}

}  // namespace

static void init() {
  sg_desc desc = {};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  renderer.init();
  line_renderer.init();
  marker_renderer.init();

  generateData();
  updatePlotAreas(sapp_width(), sapp_height());

  printf("\n=== Curve Rendering Demo (M2.2) ===\n");
  printf("Displaying all 6 curve styles:\n");
  for (int i = 0; i < 6; ++i) {
    printf("  %d. %s\n", i + 1, style_names[i]);
  }
  printf("\nControls:\n");
  printf("  Escape: Quit\n\n");
}

static void frame() {
  g_fb_width = renderer.canvasWidth();
  g_fb_height = renderer.canvasHeight();

  // Update plot areas if window resized
  static int last_width = 0;
  static int last_height = 0;
  if (g_fb_width != last_width || g_fb_height != last_height) {
    updatePlotAreas(g_fb_width, g_fb_height);
    last_width = g_fb_width;
    last_height = g_fb_height;
  }

  renderer.setClearColor(splot::Color::white());
  renderer.beginFrame();

  // Begin batching
  line_renderer.beginBatch();
  marker_renderer.beginBatch();

  // Render all 6 subplots
  for (int i = 0; i < 6; ++i) {
    renderSubplot(i);
  }

  // Draw all batched geometry
  line_renderer.draw(g_fb_width, g_fb_height);
  marker_renderer.draw(g_fb_width, g_fb_height);

  renderer.endFrame();
}

static void event(const sapp_event* e) {
  if (e->type == SAPP_EVENTTYPE_KEY_DOWN && e->key_code == SAPP_KEYCODE_ESCAPE) {
    sapp_quit();
  }
}

static void cleanup() {
  marker_renderer.shutdown();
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
  desc.width = 1280;
  desc.height = 720;
  desc.window_title = "Splot - All Curve Styles (M2.2)";
  desc.high_dpi = true;
  desc.logger.func = slog_func;
  return desc;
}
