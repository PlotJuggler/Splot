/**
 * @file curve_styles.cpp
 * @brief Implementation of all curve rendering styles
 *
 * Contains all 6 curve style implementations:
 * - LineStyle: Connected line segments
 * - DotsStyle: Markers only
 * - LinesAndDotsStyle: Both lines and markers
 * - StepsStyle: Horizontal then vertical
 * - StepsInvertedStyle: Vertical then horizontal
 * - SticksStyle: Vertical lines from baseline
 */

#include "splot/curve_style.h"

#include "splot/curve_attributes.h"
#include "splot/line_renderer.h"
#include "splot/m4_decimation.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_series_data.h"

#include <vector>

namespace splot {

namespace {

// Helper: Convert pixel coordinates to NDC
inline float pixelToNdcX(double px, int fb_width) {
  return (static_cast<float>(px) / static_cast<float>(fb_width)) * 2.0F - 1.0F;
}

inline float pixelToNdcY(double py, int fb_height) {
  return 1.0F - (static_cast<float>(py) / static_cast<float>(fb_height)) * 2.0F;
}

}  // namespace

//
// LineStyle - Connected line segments
//

class LineStyle : public CurveStyle {
public:
  void render(const PlotSeriesData& data, const std::vector<M4Line>* m4_lines,
              const PlotArea& plot_area, LineRenderer& line_renderer,
              [[maybe_unused]] MarkerRenderer& marker_renderer,
              const CurveAttributes& attrs) override {
    const size_t count = data.size();
    if (count < 2) {
      return;
    }

    const int fb_width = plot_area.width();
    const int fb_height = plot_area.height();

    // Use M4 decimation if available
    if (m4_lines != nullptr && !m4_lines->empty()) {
      renderM4(*m4_lines, plot_area, line_renderer, attrs, fb_width, fb_height);
      return;
    }

    // Full resolution rendering
    std::vector<float> ndc_points(count * 2);

    for (size_t i = 0; i < count; ++i) {
      const Point2D pt = data.sample(i);
      const double px = plot_area.dataToPixelX(pt.x);
      const double py = plot_area.dataToPixelY(pt.y);
      ndc_points[i * 2] = pixelToNdcX(px, fb_width);
      ndc_points[i * 2 + 1] = pixelToNdcY(py, fb_height);
    }

    line_renderer.addLineStrip(ndc_points.data(), static_cast<uint32_t>(count), attrs.r, attrs.g,
                               attrs.b, attrs.alpha, attrs.line_width);
  }

private:
  void renderM4(const std::vector<M4Line>& lines, const PlotArea& plot_area,
                LineRenderer& line_renderer, const CurveAttributes& attrs, int fb_width,
                int fb_height) {
    // M4 rendering strategy:
    // - Within each column: draw path first -> min -> max -> last (4 values)
    // - Between columns: connect last of previous to first of current
    // This preserves temporal ordering and eliminates false pixels

    for (size_t i = 0; i < lines.size(); ++i) {
      const M4Line& line = lines[i];
      const float ndc_x_first =
          pixelToNdcX(plot_area.dataToPixelX(static_cast<double>(line.x_first)), fb_width);
      const float ndc_first =
          pixelToNdcY(plot_area.dataToPixelY(static_cast<double>(line.first)), fb_height);
      const float ndc_min =
          pixelToNdcY(plot_area.dataToPixelY(static_cast<double>(line.min)), fb_height);
      const float ndc_max =
          pixelToNdcY(plot_area.dataToPixelY(static_cast<double>(line.max)), fb_height);
      const float ndc_last =
          pixelToNdcY(plot_area.dataToPixelY(static_cast<double>(line.last)), fb_height);

      // Within-column path: first -> min -> max -> last
      if (ndc_first != ndc_min) {
        line_renderer.addSegment(ndc_x_first, ndc_first, ndc_x_first, ndc_min, attrs.r, attrs.g,
                                 attrs.b, attrs.alpha, attrs.line_width);
      }
      if (ndc_min != ndc_max) {
        line_renderer.addSegment(ndc_x_first, ndc_min, ndc_x_first, ndc_max, attrs.r, attrs.g,
                                 attrs.b, attrs.alpha, attrs.line_width);
      }
      if (ndc_max != ndc_last) {
        line_renderer.addSegment(ndc_x_first, ndc_max, ndc_x_first, ndc_last, attrs.r, attrs.g,
                                 attrs.b, attrs.alpha, attrs.line_width);
      }

      // Connect to next column: use x_last from this column and x_first from next
      if (i + 1 < lines.size()) {
        const M4Line& next_line = lines[i + 1];
        const float ndc_x_last =
            pixelToNdcX(plot_area.dataToPixelX(static_cast<double>(line.x_last)), fb_width);
        const float next_ndc_x_first =
            pixelToNdcX(plot_area.dataToPixelX(static_cast<double>(next_line.x_first)), fb_width);
        const float next_ndc_first =
            pixelToNdcY(plot_area.dataToPixelY(static_cast<double>(next_line.first)), fb_height);

        line_renderer.addSegment(ndc_x_last, ndc_last, next_ndc_x_first, next_ndc_first, attrs.r,
                                 attrs.g, attrs.b, attrs.alpha, attrs.line_width);
      }
    }
  }
};

//
// DotsStyle - Markers only
//

class DotsStyle : public CurveStyle {
public:
  void render(const PlotSeriesData& data, [[maybe_unused]] const std::vector<M4Line>* m4_lines,
              const PlotArea& plot_area, [[maybe_unused]] LineRenderer& line_renderer,
              MarkerRenderer& marker_renderer, const CurveAttributes& attrs) override {
    const size_t count = data.size();
    if (count == 0) {
      return;
    }

    const int fb_width = plot_area.width();
    const int fb_height = plot_area.height();

    const uint32_t max_markers = MarkerRenderer::maxMarkers();
    const size_t step = (count > max_markers) ? ((count + max_markers - 1) / max_markers) : 1;

    for (size_t i = 0; i < count; i += step) {
      const Point2D pt = data.sample(i);
      const double px = plot_area.dataToPixelX(pt.x);
      const double py = plot_area.dataToPixelY(pt.y);
      const float ndc_x = pixelToNdcX(px, fb_width);
      const float ndc_y = pixelToNdcY(py, fb_height);

      marker_renderer.addMarker(ndc_x, ndc_y, attrs.marker_size, attrs.r, attrs.g, attrs.b,
                                attrs.alpha, attrs.marker_shape);
    }
  }
};

//
// LinesAndDotsStyle - Both lines and markers
//

class LinesAndDotsStyle : public CurveStyle {
public:
  void render(const PlotSeriesData& data, const std::vector<M4Line>* m4_lines,
              const PlotArea& plot_area, LineRenderer& line_renderer,
              MarkerRenderer& marker_renderer, const CurveAttributes& attrs) override {
    // Render lines first (background)
    line_style.render(data, m4_lines, plot_area, line_renderer, marker_renderer, attrs);

    // Then render dots (foreground)
    dots_style.render(data, m4_lines, plot_area, line_renderer, marker_renderer, attrs);
  }

private:
  LineStyle line_style;
  DotsStyle dots_style;
};

//
// StepsStyle - Horizontal then vertical (staircase)
//

class StepsStyle : public CurveStyle {
public:
  void render(const PlotSeriesData& data, [[maybe_unused]] const std::vector<M4Line>* m4_lines,
              const PlotArea& plot_area, LineRenderer& line_renderer,
              [[maybe_unused]] MarkerRenderer& marker_renderer,
              const CurveAttributes& attrs) override {
    const size_t count = data.size();
    if (count < 2) {
      return;
    }

    const int fb_width = plot_area.width();
    const int fb_height = plot_area.height();

    for (size_t i = 0; i < count - 1; ++i) {
      const Point2D p0 = data.sample(i);
      const Point2D p1 = data.sample(i + 1);

      const float ndc_x0 = pixelToNdcX(plot_area.dataToPixelX(p0.x), fb_width);
      const float ndc_y0 = pixelToNdcY(plot_area.dataToPixelY(p0.y), fb_height);
      const float ndc_x1 = pixelToNdcX(plot_area.dataToPixelX(p1.x), fb_width);
      const float ndc_y1 = pixelToNdcY(plot_area.dataToPixelY(p1.y), fb_height);

      // Horizontal segment at y0
      line_renderer.addSegment(ndc_x0, ndc_y0, ndc_x1, ndc_y0, attrs.r, attrs.g, attrs.b,
                               attrs.alpha, attrs.line_width);

      // Vertical segment at x1
      line_renderer.addSegment(ndc_x1, ndc_y0, ndc_x1, ndc_y1, attrs.r, attrs.g, attrs.b,
                               attrs.alpha, attrs.line_width);
    }
  }
};

//
// StepsInvertedStyle - Vertical then horizontal
//

class StepsInvertedStyle : public CurveStyle {
public:
  void render(const PlotSeriesData& data, [[maybe_unused]] const std::vector<M4Line>* m4_lines,
              const PlotArea& plot_area, LineRenderer& line_renderer,
              [[maybe_unused]] MarkerRenderer& marker_renderer,
              const CurveAttributes& attrs) override {
    const size_t count = data.size();
    if (count < 2) {
      return;
    }

    const int fb_width = plot_area.width();
    const int fb_height = plot_area.height();

    for (size_t i = 0; i < count - 1; ++i) {
      const Point2D p0 = data.sample(i);
      const Point2D p1 = data.sample(i + 1);

      const float ndc_x0 = pixelToNdcX(plot_area.dataToPixelX(p0.x), fb_width);
      const float ndc_y0 = pixelToNdcY(plot_area.dataToPixelY(p0.y), fb_height);
      const float ndc_x1 = pixelToNdcX(plot_area.dataToPixelX(p1.x), fb_width);
      const float ndc_y1 = pixelToNdcY(plot_area.dataToPixelY(p1.y), fb_height);

      // Vertical segment at x0
      line_renderer.addSegment(ndc_x0, ndc_y0, ndc_x0, ndc_y1, attrs.r, attrs.g, attrs.b,
                               attrs.alpha, attrs.line_width);

      // Horizontal segment at y1
      line_renderer.addSegment(ndc_x0, ndc_y1, ndc_x1, ndc_y1, attrs.r, attrs.g, attrs.b,
                               attrs.alpha, attrs.line_width);
    }
  }
};

//
// SticksStyle - Vertical lines from baseline
//

class SticksStyle : public CurveStyle {
public:
  void render(const PlotSeriesData& data, [[maybe_unused]] const std::vector<M4Line>* m4_lines,
              const PlotArea& plot_area, LineRenderer& line_renderer,
              [[maybe_unused]] MarkerRenderer& marker_renderer,
              const CurveAttributes& attrs) override {
    const size_t count = data.size();
    if (count == 0) {
      return;
    }

    const int fb_width = plot_area.width();
    const int fb_height = plot_area.height();

    const double baseline = attrs.baseline;
    const float ndc_y_base = pixelToNdcY(plot_area.dataToPixelY(baseline), fb_height);

    for (size_t i = 0; i < count; ++i) {
      const Point2D pt = data.sample(i);

      const float ndc_x = pixelToNdcX(plot_area.dataToPixelX(pt.x), fb_width);
      const float ndc_y_data = pixelToNdcY(plot_area.dataToPixelY(pt.y), fb_height);

      line_renderer.addSegment(ndc_x, ndc_y_base, ndc_x, ndc_y_data, attrs.r, attrs.g, attrs.b,
                               attrs.alpha, attrs.line_width);
    }
  }
};

//
// Factory function
//

std::unique_ptr<CurveStyle> createCurveStyle(CurveStyleType type) {
  switch (type) {
    case CurveStyleType::Lines:
      return std::make_unique<LineStyle>();
    case CurveStyleType::Dots:
      return std::make_unique<DotsStyle>();
    case CurveStyleType::LinesAndDots:
      return std::make_unique<LinesAndDotsStyle>();
    case CurveStyleType::Steps:
      return std::make_unique<StepsStyle>();
    case CurveStyleType::StepsInverted:
      return std::make_unique<StepsInvertedStyle>();
    case CurveStyleType::Sticks:
      return std::make_unique<SticksStyle>();
  }
  return std::make_unique<LineStyle>();  // Default fallback
}

}  // namespace splot
