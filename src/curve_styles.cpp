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
#include "splot/decimated_series.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_series_data.h"

#include <algorithm>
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
  void render(const PlotSeriesData& data, const DecimatedSeries* decimated,
              const PlotArea& plot_area, LineRenderer& line_renderer,
              [[maybe_unused]] MarkerRenderer& marker_renderer,
              const CurveAttributes& attrs) override {
    const size_t count = data.size();
    if (count < 2) {
      return;  // Need at least 2 points for a line
    }

    const int fb_width = plot_area.width();
    const int fb_height = plot_area.height();

    // Use decimation if available (for large datasets)
    if (decimated != nullptr) {
      renderDecimated(decimated, plot_area, line_renderer, attrs, fb_width, fb_height);
      return;
    }

    // Full resolution rendering for small datasets
    std::vector<float> ndc_points(count * 2);

    for (size_t i = 0; i < count; ++i) {
      const double px = plot_area.dataToPixelX(data.xAt(i));
      const double py = plot_area.dataToPixelY(data.yAt(i));
      ndc_points[i * 2] = pixelToNdcX(px, fb_width);
      ndc_points[i * 2 + 1] = pixelToNdcY(py, fb_height);
    }

    line_renderer.addLineStrip(ndc_points.data(), static_cast<uint32_t>(count), attrs.r, attrs.g,
                               attrs.b, attrs.alpha, attrs.line_width);
  }

private:
  void renderDecimated(const DecimatedSeries* decimated, const PlotArea& plot_area,
                       LineRenderer& line_renderer, const CurveAttributes& attrs, int fb_width,
                       int fb_height) {
    // Get visible range from scale maps and pixel count from plot area
    const float x_min = static_cast<float>(plot_area.xScaleMap().dataMin());
    const float x_max = static_cast<float>(plot_area.xScaleMap().dataMax());
    const size_t pixel_count = static_cast<size_t>(plot_area.width());

    // Try M4 rendering if enabled (better than MinMax, fewer artifacts)
    // M4 will fall back to next method if point density is too low (< 2 pts/pixel)
    if (decimated->isM4Enabled()) {
      bool m4_rendered = renderM4(decimated, plot_area, line_renderer, attrs, fb_width, fb_height,
                                   pixel_count, x_min, x_max);
      if (m4_rendered) {
        return;  // M4 succeeded, done
      }
      // M4 returned empty (point density too low), fall through to next rendering method
    }

    // Fall back to min-max rendering
    renderMinMax(decimated, plot_area, line_renderer, attrs, fb_width, fb_height, pixel_count,
                 x_min, x_max);
  }

  void renderMinMax(const DecimatedSeries* decimated, const PlotArea& plot_area,
                    LineRenderer& line_renderer, const CurveAttributes& attrs, int fb_width,
                    int fb_height, size_t pixel_count, float x_min, float x_max) {
    // Get decimated vertical lines (one per pixel column)
    std::vector<VerticalLine> lines = decimated->getVerticalLines(pixel_count, x_min, x_max);

    if (lines.empty()) {
      return;
    }

    // Min-max decimation rendering strategy:
    // For each pixel column, draw the min-max envelope as vertical segments
    // and connect them to show line continuity
    //
    // Pattern: Connect via path that goes through (x, y_min) and (x, y_max)
    // This creates a filled envelope effect that represents all data in each pixel

    for (size_t i = 0; i < lines.size(); ++i) {
      const VerticalLine& line = lines[i];
      const float ndc_x = pixelToNdcX(plot_area.dataToPixelX(static_cast<double>(line.x)), fb_width);
      const float ndc_y_min =
          pixelToNdcY(plot_area.dataToPixelY(static_cast<double>(line.y_min)), fb_height);
      const float ndc_y_max =
          pixelToNdcY(plot_area.dataToPixelY(static_cast<double>(line.y_max)), fb_height);

      // Draw vertical segment for this pixel column (min to max)
      if (line.y_min != line.y_max) {
        line_renderer.addSegment(ndc_x, ndc_y_min, ndc_x, ndc_y_max, attrs.r, attrs.g, attrs.b,
                                 attrs.alpha, attrs.line_width);
      }

      // Connect to next column (using midpoints for smooth visual)
      if (i + 1 < lines.size()) {
        const VerticalLine& next_line = lines[i + 1];
        const float next_ndc_x =
            pixelToNdcX(plot_area.dataToPixelX(static_cast<double>(next_line.x)), fb_width);
        const float next_ndc_y_min =
            pixelToNdcY(plot_area.dataToPixelY(static_cast<double>(next_line.y_min)), fb_height);
        const float next_ndc_y_max =
            pixelToNdcY(plot_area.dataToPixelY(static_cast<double>(next_line.y_max)), fb_height);

        // Connect max of current to max of next
        line_renderer.addSegment(ndc_x, ndc_y_max, next_ndc_x, next_ndc_y_max, attrs.r, attrs.g,
                                 attrs.b, attrs.alpha, attrs.line_width);

        // Connect min of current to min of next
        line_renderer.addSegment(ndc_x, ndc_y_min, next_ndc_x, next_ndc_y_min, attrs.r, attrs.g,
                                 attrs.b, attrs.alpha, attrs.line_width);
      }
    }
  }

  bool renderM4(const DecimatedSeries* decimated, const PlotArea& plot_area,
                LineRenderer& line_renderer, const CurveAttributes& attrs, int fb_width,
                int fb_height, size_t pixel_count, float x_min, float x_max) {
    // Get M4 lines (one per pixel column with first, min, max, last)
    std::vector<M4Line> lines = decimated->getM4Lines(pixel_count, x_min, x_max);

    // If M4 returns empty (point density too low), caller should fall back to raw rendering
    if (lines.empty()) {
      return false;
    }

    // M4 rendering strategy:
    // - Within each column: draw path first → min → max → last (4 values)
    // - Between columns: connect last of previous to first of current
    // This preserves temporal ordering and eliminates false pixels

    for (size_t i = 0; i < lines.size(); ++i) {
      const M4Line& line = lines[i];
      // Use x_first for the vertical line position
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

      // Within-column path: first → min → max → last (vertical line at x_first)
      // Only draw if values differ (avoid zero-length segments)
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

    return true;  // Successfully rendered with M4
  }
};

//
// DotsStyle - Markers only
//

class DotsStyle : public CurveStyle {
public:
  void render(const PlotSeriesData& data, [[maybe_unused]] const DecimatedSeries* decimated,
              const PlotArea& plot_area, [[maybe_unused]] LineRenderer& line_renderer,
              MarkerRenderer& marker_renderer, const CurveAttributes& attrs) override {
    const size_t count = data.size();
    if (count == 0) {
      return;
    }

    const int fb_width = plot_area.width();
    const int fb_height = plot_area.height();

    // Decimate markers if we have more than the renderer can handle
    // Use uniform sampling to show markers distributed across the entire dataset
    // NOTE: Uniform sampling may miss outliers. Future improvement: spatial
    // decimation (one marker per pixel cell) as planned in M5.5
    const uint32_t max_markers = MarkerRenderer::maxMarkers();
    const size_t step =
        (count > max_markers) ? ((count + max_markers - 1) / max_markers) : 1;

    for (size_t i = 0; i < count; i += step) {
      const double px = plot_area.dataToPixelX(data.xAt(i));
      const double py = plot_area.dataToPixelY(data.yAt(i));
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
  void render(const PlotSeriesData& data, const DecimatedSeries* decimated,
              const PlotArea& plot_area, LineRenderer& line_renderer,
              MarkerRenderer& marker_renderer, const CurveAttributes& attrs) override {
    // Render lines first (background)
    line_style.render(data, decimated, plot_area, line_renderer, marker_renderer, attrs);

    // Then render dots (foreground)
    dots_style.render(data, decimated, plot_area, line_renderer, marker_renderer, attrs);
  }

private:
  LineStyle line_style;
  DotsStyle dots_style;
};

//
// StepsStyle - Horizontal then vertical (staircase)
// TODO(M5.5): Add decimation support for large datasets
//

class StepsStyle : public CurveStyle {
public:
  void render(const PlotSeriesData& data, [[maybe_unused]] const DecimatedSeries* decimated,
              const PlotArea& plot_area, LineRenderer& line_renderer,
              [[maybe_unused]] MarkerRenderer& marker_renderer,
              const CurveAttributes& attrs) override {
    const size_t count = data.size();
    if (count < 2) {
      return;
    }

    const int fb_width = plot_area.width();
    const int fb_height = plot_area.height();

    // Convert to horizontal + vertical segments
    for (size_t i = 0; i < count - 1; ++i) {
      const double x0 = data.xAt(i);
      const double y0 = data.yAt(i);
      const double x1 = data.xAt(i + 1);
      const double y1 = data.yAt(i + 1);

      const float ndc_x0 = pixelToNdcX(plot_area.dataToPixelX(x0), fb_width);
      const float ndc_y0 = pixelToNdcY(plot_area.dataToPixelY(y0), fb_height);
      const float ndc_x1 = pixelToNdcX(plot_area.dataToPixelX(x1), fb_width);
      const float ndc_y1 = pixelToNdcY(plot_area.dataToPixelY(y1), fb_height);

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
// TODO(M5.5): Add decimation support for large datasets
//

class StepsInvertedStyle : public CurveStyle {
public:
  void render(const PlotSeriesData& data, [[maybe_unused]] const DecimatedSeries* decimated,
              const PlotArea& plot_area, LineRenderer& line_renderer,
              [[maybe_unused]] MarkerRenderer& marker_renderer,
              const CurveAttributes& attrs) override {
    const size_t count = data.size();
    if (count < 2) {
      return;
    }

    const int fb_width = plot_area.width();
    const int fb_height = plot_area.height();

    // Convert to vertical + horizontal segments
    for (size_t i = 0; i < count - 1; ++i) {
      const double x0 = data.xAt(i);
      const double y0 = data.yAt(i);
      const double x1 = data.xAt(i + 1);
      const double y1 = data.yAt(i + 1);

      const float ndc_x0 = pixelToNdcX(plot_area.dataToPixelX(x0), fb_width);
      const float ndc_y0 = pixelToNdcY(plot_area.dataToPixelY(y0), fb_height);
      const float ndc_x1 = pixelToNdcX(plot_area.dataToPixelX(x1), fb_width);
      const float ndc_y1 = pixelToNdcY(plot_area.dataToPixelY(y1), fb_height);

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
// TODO(M5.5): Add decimation support for large datasets
//

class SticksStyle : public CurveStyle {
public:
  void render(const PlotSeriesData& data, [[maybe_unused]] const DecimatedSeries* decimated,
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
      const double x = data.xAt(i);
      const double y = data.yAt(i);

      const float ndc_x = pixelToNdcX(plot_area.dataToPixelX(x), fb_width);
      const float ndc_y_data = pixelToNdcY(plot_area.dataToPixelY(y), fb_height);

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
