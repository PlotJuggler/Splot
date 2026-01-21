/**
 * @file screenshot.cpp
 * @brief Screenshot capture implementation using stb_image_write
 */

#include "splot/screenshot.h"

// Include OpenGL headers based on backend
#if defined(__EMSCRIPTEN__)
#include <GLES3/gl3.h>
#elif defined(SOKOL_GLCORE) || defined(SOKOL_GLCORE33)
#include <glad/glad.h>
#endif

// Disable warnings for external stb_image_write.h
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)  // sprintf deprecated
#endif

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wold-style-cast"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wcast-align"
#pragma GCC diagnostic ignored "-Wnull-dereference"
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#ifdef __GNUC__
#ifndef __clang__
// -Wuseless-cast is GCC-specific, not available in Clang/Emscripten
#pragma GCC diagnostic ignored "-Wuseless-cast"
#endif
#endif
#endif

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

#if defined(_MSC_VER)
#pragma warning(pop)
#endif

#include "sokol_gfx.h"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <vector>

namespace splot {

bool saveScreenshot(const std::string& filename, int width, int height) {
  if (width <= 0 || height <= 0) {
    std::fprintf(stderr, "Invalid dimensions: %dx%d\n", width, height);
    return false;
  }

#if defined(SOKOL_GLCORE) || defined(SOKOL_GLCORE33)
  // Initialize GLAD if not already done (desktop OpenGL only)
  static bool glad_initialized = false;
  if (!glad_initialized) {
    if (!gladLoadGL()) {
      std::fprintf(stderr, "Failed to initialize GLAD\n");
      return false;
    }
    glad_initialized = true;
  }
#endif

  // Allocate buffer for pixel data (RGBA, 4 bytes per pixel)
  const size_t pixel_count = static_cast<size_t>(width) * static_cast<size_t>(height);
  const size_t buffer_size = pixel_count * 4;
  std::vector<uint8_t> pixels(buffer_size);

  // Read pixels from the default framebuffer
#if defined(SOKOL_GLCORE) || defined(SOKOL_GLCORE33) || defined(SOKOL_GLES3)
  glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

  // Check for OpenGL errors
  GLenum error = glGetError();
  if (error != GL_NO_ERROR) {
    std::fprintf(stderr, "OpenGL error reading pixels: 0x%x\n", error);
    return false;
  }
#else
  std::fprintf(stderr, "Screenshot not implemented for this graphics backend\n");
  return false;
#endif

  // Flip image vertically (OpenGL's origin is bottom-left, PNG is top-left)
  std::vector<uint8_t> flipped(buffer_size);
  const size_t row_size = static_cast<size_t>(width) * 4;
  const size_t height_sz = static_cast<size_t>(height);
  for (size_t y = 0; y < height_sz; ++y) {
    const size_t src_offset = (height_sz - 1 - y) * row_size;
    const size_t dst_offset = y * row_size;
    const uint8_t* src_row = pixels.data() + src_offset;
    uint8_t* dst_row = flipped.data() + dst_offset;
    std::copy(src_row, src_row + row_size, dst_row);
  }

  // Write PNG file
  int result = stbi_write_png(filename.c_str(), width, height, 4, flipped.data(),
                              static_cast<int>(row_size));

  if (result == 0) {
    fprintf(stderr, "Failed to write PNG file: %s\n", filename.c_str());
    return false;
  }

  return true;
}

std::string saveScreenshotTimestamped(const std::string& prefix, int width, int height) {
  // Generate timestamp
  std::time_t now = std::time(nullptr);
  std::tm local_time_buf{};
#if defined(_MSC_VER)
  localtime_s(&local_time_buf, &now);
#else
  local_time_buf = *std::localtime(&now);
#endif

  char timestamp[64];
  std::strftime(timestamp, sizeof(timestamp), "%Y%m%d_%H%M%S", &local_time_buf);

  // Create filename
  std::string filename = prefix + "_" + timestamp + ".png";

  // Save screenshot
  if (saveScreenshot(filename, width, height)) {
    return filename;
  } else {
    return "";
  }
}

}  // namespace splot
