/**
 * @file text_renderer.h
 * @brief GPU text rendering using sokol_fontstash
 */

#pragma once

#include <cstdint>
#include <memory>

#include "splot/color.h"

namespace splot {

/**
 * @brief Text alignment options
 */
enum class TextAlign { LEFT, CENTER, RIGHT };

/**
 * @brief Vertical text alignment options
 */
enum class TextBaseline { TOP, MIDDLE, BOTTOM };

/**
 * @brief GPU-accelerated text renderer using sokol_fontstash
 *
 * Uses PIMPL to hide fontstash/stb_truetype dependencies from header.
 */
class TextRenderer {
public:
  TextRenderer();
  ~TextRenderer();

  // Non-copyable, movable
  TextRenderer(const TextRenderer&) = delete;
  TextRenderer& operator=(const TextRenderer&) = delete;
  TextRenderer(TextRenderer&&) noexcept;
  TextRenderer& operator=(TextRenderer&&) noexcept;

  /**
   * @brief Initialize the text renderer
   *
   * Must be called after Sokol GFX is initialized.
   * Loads the embedded default font.
   */
  void init();

  /**
   * @brief Shutdown and release resources
   */
  void shutdown();

  /**
   * @brief Check if initialized
   */
  [[nodiscard]] bool isInitialized() const;

  /**
   * @brief Begin text rendering for a frame
   *
   * Must be called once at the start of each frame, before any drawText() calls.
   * Sets up the projection matrix for 2D text rendering.
   *
   * @param canvas_width Canvas width in pixels
   * @param canvas_height Canvas height in pixels
   */
  void beginFrame(int canvas_width, int canvas_height);

  /**
   * @brief Draw text at pixel position
   *
   * @param text The text string to render
   * @param x X position in pixels
   * @param y Y position in pixels
   * @param font_size Font size in pixels
   * @param color Text color
   * @param align Horizontal alignment
   * @param baseline Vertical alignment
   */
  void drawText(const char* text, float x, float y, float font_size,
                const Color& color = Color::black(), TextAlign align = TextAlign::LEFT,
                TextBaseline baseline = TextBaseline::TOP);

  /**
   * @brief Measure text width
   *
   * @param text The text string to measure
   * @param font_size Font size in pixels
   * @return Width in pixels
   */
  [[nodiscard]] float textWidth(const char* text, float font_size);

  /**
   * @brief Flush batched text to GPU
   *
   * Call this after all drawText calls, before endFrame.
   * @param canvas_width Canvas width in pixels
   * @param canvas_height Canvas height in pixels
   */
  void flush(int canvas_width, int canvas_height);

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace splot
