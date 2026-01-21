/**
 * @file screenshot.h
 * @brief Screenshot capture utility for debugging
 *
 * Captures the current framebuffer to PNG file.
 * Works on native (OpenGL) and WASM (WebGL2) builds.
 */

#pragma once

#include <string>

namespace splot {

/**
 * @brief Save the current framebuffer to a PNG file
 *
 * Call this after rendering but before sg_commit() to capture
 * the current frame. The image is read from the default framebuffer.
 *
 * @param filename Output filename (should end in .png)
 * @param width    Framebuffer width in pixels
 * @param height   Framebuffer height in pixels
 * @return true on success, false on failure
 *
 * Example:
 * @code
 *   // In your frame callback, after drawing:
 *   if (should_capture) {
 *       splot::saveScreenshot("debug.png", sapp_width(), sapp_height());
 *   }
 *   sg_commit();
 * @endcode
 */
bool saveScreenshot(const std::string& filename, int width, int height);

/**
 * @brief Save screenshot with automatic timestamped filename
 *
 * Creates filename like "screenshot_20240115_143022.png"
 *
 * @param prefix  Filename prefix (default: "screenshot")
 * @param width   Framebuffer width in pixels
 * @param height  Framebuffer height in pixels
 * @return The generated filename, or empty string on failure
 */
std::string saveScreenshotTimestamped(const std::string& prefix, int width, int height);

}  // namespace splot
