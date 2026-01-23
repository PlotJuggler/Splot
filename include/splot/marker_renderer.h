/**
 * @file marker_renderer.h
 * @brief High-performance SDF-based marker rendering for Splot
 *
 * The MarkerRenderer class renders point markers as GPU-expanded quads
 * with fragment shader SDF (Signed Distance Field) antialiasing.
 * Supports multiple shapes: Circle, Square, Diamond, Triangle, Cross, Plus.
 */

#pragma once

#include "splot/color.h"
#include "splot/curve_attributes.h"

#include <cstdint>
#include <memory>

namespace splot {

/**
 * @brief A single marker with position, size, color, and shape
 */
struct Marker {
  float x, y;         ///< Center position (NDC: -1 to 1)
  float size;         ///< Marker size in pixels
  float r, g, b, a;   ///< Color components (0 to 1)
  MarkerShape shape;  ///< Shape type
};

/**
 * @brief High-performance antialiased marker renderer
 *
 * Renders point markers as GPU-expanded quads with fragment shader
 * SDF (Signed Distance Field) shape computation and antialiasing.
 *
 * Each marker becomes a screen-space quad (4 vertices, 6 indices).
 * The fragment shader computes the SDF for the requested shape and
 * applies smooth antialiasing at the edges.
 */
class MarkerRenderer {
public:
  MarkerRenderer();
  ~MarkerRenderer();

  // Non-copyable, movable
  MarkerRenderer(const MarkerRenderer&) = delete;
  MarkerRenderer& operator=(const MarkerRenderer&) = delete;
  MarkerRenderer(MarkerRenderer&&) noexcept;
  MarkerRenderer& operator=(MarkerRenderer&&) noexcept;

  /**
   * @brief Initialize the marker renderer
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
  [[nodiscard]] bool isInitialized() const;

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
  [[nodiscard]] float antialias() const;

  /**
   * @brief Begin a new batch of markers
   *
   * Clears any previously staged markers. Must be followed by draw().
   */
  void beginBatch();

  /**
   * @brief Add a marker to the current batch
   *
   * @param marker The marker to add
   */
  void addMarker(const Marker& marker);

  /**
   * @brief Add a marker with individual parameters
   *
   * @param x, y Center position in NDC (-1 to 1)
   * @param size Marker size in pixels
   * @param r, g, b, a Color components (0 to 1)
   * @param shape Marker shape
   */
  void addMarker(float x, float y, float size, float r, float g, float b, float a,
                 MarkerShape shape);

  /**
   * @brief Add a marker with Color
   *
   * @param x, y Center position in NDC (-1 to 1)
   * @param size Marker size in pixels
   * @param color Marker color
   * @param shape Marker shape
   */
  void addMarker(float x, float y, float size, const Color& color, MarkerShape shape);

  /**
   * @brief Draw all batched markers
   *
   * Uploads vertex data to GPU and issues draw call.
   * The batch is consumed (marker count resets to 0).
   *
   * @param canvas_width Current canvas width in pixels
   * @param canvas_height Current canvas height in pixels
   */
  void draw(int canvas_width, int canvas_height);

  /**
   * @brief Get the number of markers in the current batch
   */
  [[nodiscard]] uint32_t markerCount() const;

  /**
   * @brief Get the maximum number of markers per batch
   *
   * Markers beyond this limit are silently dropped to prevent buffer overflow.
   * For large datasets, implement decimation to stay within this limit.
   */
  [[nodiscard]] static constexpr uint32_t maxMarkers() {
    return 16384;
  }

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace splot
