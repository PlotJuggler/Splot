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
  void render(const PlotSeriesData& data, [[maybe_unused]] const DecimatedSeries* decimated,
              const PlotArea& plot_area, LineRenderer& line_renderer,
              [[maybe_unused]] MarkerRenderer& marker_renderer,
              const CurveAttributes& attrs) override {
    const size_t count = data.size();
    if (count < 2) {
      return;  // Need at least 2 points for a line
    }

    const int fb_width = plot_area.width();
    const int fb_height = plot_area.height();

    // TODO: Use decimated series when available and count is large
    // For now, render full resolution

    // Build NDC point array for line strip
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

    // TODO: Sample/decimate for very large datasets
    // For now, render all points

    for (size_t i = 0; i < count; ++i) {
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
