/**
 * @file renderer.h
 * @brief Core rendering abstraction for Splot
 *
 * The Renderer class wraps Sokol GFX and provides a simplified interface
 * for 2D plotting operations. Uses PIMPL for ABI stability.
 */

#ifndef SPLOT_RENDERER_H
#define SPLOT_RENDERER_H

#include <cstdint>
#include <memory>

namespace splot {

/**
 * @brief RGBA color with float components [0.0, 1.0]
 */
struct Color {
  float r = 0.0f;
  float g = 0.0f;
  float b = 0.0f;
  float a = 1.0f;

  static Color rgb(float r, float g, float b) {
    return { r, g, b, 1.0f };
  }
  static Color rgba(float r, float g, float b, float a) {
    return { r, g, b, a };
  }

  // Predefined colors
  static Color black() {
    return { 0.0f, 0.0f, 0.0f, 1.0f };
  }
  static Color white() {
    return { 1.0f, 1.0f, 1.0f, 1.0f };
  }
  static Color red() {
    return { 1.0f, 0.0f, 0.0f, 1.0f };
  }
  static Color green() {
    return { 0.0f, 1.0f, 0.0f, 1.0f };
  }
  static Color blue() {
    return { 0.0f, 0.0f, 1.0f, 1.0f };
  }
  static Color darkGray() {
    return { 0.15f, 0.15f, 0.18f, 1.0f };
  }
};

/**
 * @brief Viewport rectangle in pixels
 */
struct Viewport {
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;
};

/**
 * @brief Vertex with position and color
 */
struct Vertex {
  float x, y;        // Position in normalized device coordinates [-1, 1]
  float r, g, b, a;  // Color
};

/**
 * @brief Core renderer wrapping Sokol GFX
 *
 * Manages GPU resources, shaders, and draw calls for 2D plotting.
 * Must be initialized after Sokol App creates the window context.
 */
class Renderer {
public:
  Renderer();
  ~Renderer();

  // Non-copyable, movable
  Renderer(const Renderer&) = delete;
  Renderer& operator=(const Renderer&) = delete;
  Renderer(Renderer&&) noexcept;
  Renderer& operator=(Renderer&&) noexcept;

  /**
   * @brief Initialize the renderer
   *
   * Must be called after sokol_app creates the graphics context.
   * Typically called from the app's init callback.
   */
  void init();

  /**
   * @brief Shutdown the renderer and release resources
   *
   * Called automatically on destruction, but can be called early.
   */
  void shutdown();

  /**
   * @brief Check if renderer is initialized
   */
  bool isInitialized() const;

  /**
   * @brief Set the clear (background) color
   */
  void setClearColor(const Color& color);

  /**
   * @brief Get the current clear color
   */
  Color clearColor() const;

  /**
   * @brief Begin a new frame
   *
   * Clears the framebuffer with the clear color and prepares for drawing.
   * Must be followed by endFrame().
   */
  void beginFrame();

  /**
   * @brief End the current frame
   *
   * Submits all draw commands and presents the frame.
   */
  void endFrame();

  /**
   * @brief Set the viewport for rendering
   *
   * @param viewport The viewport rectangle in pixels
   */
  void setViewport(const Viewport& viewport);

  /**
   * @brief Set scissor rectangle for clipping
   *
   * @param scissor The scissor rectangle in pixels
   */
  void setScissor(const Viewport& scissor);

  /**
   * @brief Draw triangles from vertex data
   *
   * @param vertices Array of vertices (3 per triangle)
   * @param vertexCount Number of vertices (must be multiple of 3)
   */
  void drawTriangles(const Vertex* vertices, uint32_t vertexCount);

  /**
   * @brief Get the current framebuffer width
   */
  int framebufferWidth() const;

  /**
   * @brief Get the current framebuffer height
   */
  int framebufferHeight() const;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace splot

#endif  // SPLOT_RENDERER_H
