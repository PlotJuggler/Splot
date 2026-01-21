/**
 * @file line_renderer.h
 * @brief High-performance antialiased line rendering for Splot
 *
 * The LineRenderer class renders line segments as GPU-expanded quads
 * with fragment shader distance-based antialiasing (Datoviz technique).
 */

#ifndef SPLOT_LINE_RENDERER_H
#define SPLOT_LINE_RENDERER_H

#include <cstdint>
#include <memory>

#include "splot/color.h"

namespace splot {

/**
 * @brief Line cap styles
 */
enum class LineCap {
  NoCap = 0,   ///< No cap (line ends abruptly)
  Round = 1,   ///< Circular cap
  Square = 4,  ///< Square cap extending past endpoint
  Butt = 5     ///< Flat cap at endpoint
};

/**
 * @brief A line segment with position, color, and width
 */
struct LineSegment {
  float x0, y0;      ///< Start point (NDC: -1 to 1)
  float x1, y1;      ///< End point (NDC: -1 to 1)
  float r, g, b, a;  ///< Color components (0 to 1)
  float width;       ///< Width in pixels
};

/**
 * @brief High-performance antialiased line renderer
 *
 * Renders line segments as GPU-expanded quads with fragment shader
 * distance-based antialiasing (Datoviz technique).
 *
 * Each line segment becomes a screen-space quad (4 vertices, 6 indices).
 * The fragment shader computes distance to line center and applies
 * Gaussian antialiasing: alpha = exp(-(d/antialias)^2)
 */
class LineRenderer {
public:
  LineRenderer();
  ~LineRenderer();

  // Non-copyable, movable
  LineRenderer(const LineRenderer&) = delete;
  LineRenderer& operator=(const LineRenderer&) = delete;
  LineRenderer(LineRenderer&&) noexcept;
  LineRenderer& operator=(LineRenderer&&) noexcept;

  /**
   * @brief Initialize the line renderer
   *
   * Must be called after sokol_app creates the graphics context.
   * Typically called from the app's init callback.
   */
  void init();

  /**
   * @brief Shutdown and release GPU resources
   *
   * Called automatically on destruction, but can be called early.
   */
  void shutdown();

  /**
   * @brief Check if renderer is initialized
   */
  bool isInitialized() const;

  /**
   * @brief Set the line cap style
   *
   * @param cap The cap style to use for line endpoints
   */
  void setLineCap(LineCap cap);

  /**
   * @brief Get the current line cap style
   */
  LineCap lineCap() const;

  /**
   * @brief Set the antialias smoothing width in pixels
   *
   * Larger values give softer edges. Default is 1.5 pixels.
   * @param antialias Width of antialiasing zone in pixels
   */
  void setAntialias(float antialias);

  /**
   * @brief Get the current antialias width
   */
  float antialias() const;

  /**
   * @brief Begin a new batch of line segments
   *
   * Clears any previously staged segments. Must be followed by draw().
   */
  void beginBatch();

  /**
   * @brief Add a line segment to the current batch
   *
   * @param segment The line segment to add
   */
  void addSegment(const LineSegment& segment);

  /**
   * @brief Add a line segment with individual parameters
   *
   * @param x0, y0 Start point in NDC (-1 to 1)
   * @param x1, y1 End point in NDC (-1 to 1)
   * @param r, g, b, a Color components (0 to 1)
   * @param width Line width in pixels
   */
  void addSegment(float x0, float y0, float x1, float y1, float r, float g, float b, float a,
                  float width);

  /**
   * @brief Add a line segment with Color
   *
   * @param x0, y0 Start point in NDC (-1 to 1)
   * @param x1, y1 End point in NDC (-1 to 1)
   * @param color Line color
   * @param width Line width in pixels
   */
  void addSegment(float x0, float y0, float x1, float y1, const Color& color, float width);

  /**
   * @brief Add a connected line strip
   *
   * Creates N-1 line segments from N points.
   *
   * @param points Array of (x, y) pairs in NDC, size = pointCount * 2
   * @param pointCount Number of points (minimum 2)
   * @param r, g, b, a Color components (0 to 1)
   * @param width Line width in pixels
   */
  void addLineStrip(const float* points, uint32_t pointCount, float r, float g, float b, float a,
                    float width);

  /**
   * @brief Add a connected line strip with Color
   *
   * Creates N-1 line segments from N points.
   *
   * @param points Array of (x, y) pairs in NDC, size = pointCount * 2
   * @param pointCount Number of points (minimum 2)
   * @param color Line color
   * @param width Line width in pixels
   */
  void addLineStrip(const float* points, uint32_t pointCount, const Color& color, float width);

  /**
   * @brief Draw all batched segments
   *
   * Uploads vertex data to GPU and issues draw call.
   * The batch is consumed (segment count resets to 0).
   *
   * @param canvas_width Current canvas width in pixels
   * @param canvas_height Current canvas height in pixels
   */
  void draw(int canvas_width, int canvas_height);

  /**
   * @brief Get the number of segments in the current batch
   */
  uint32_t segmentCount() const;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace splot

#endif  // SPLOT_LINE_RENDERER_H
