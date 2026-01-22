/**
 * @file image_compare.cpp
 * @brief Image comparison implementation
 */

#include "image_compare.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

// Suppress warnings from stb headers
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wold-style-cast"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wcast-align"
#pragma GCC diagnostic ignored "-Wdouble-promotion"
#ifdef __GNUC__
#ifndef __clang__
#pragma GCC diagnostic ignored "-Wuseless-cast"
#pragma GCC diagnostic ignored "-Wduplicated-branches"
#endif
#endif
#endif

// STB_IMAGE for reading PNG files (implementation here)
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

// STB_IMAGE_WRITE for writing PNG files
// Implementation is in splot library (screenshot.cpp) - just include header for declarations
#include "stb_image_write.h"

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace splot {
namespace test {

namespace {

// Callback for stbi_write_png_to_func to write to a vector
void writePngToVector(void* context, void* data, int size) {
  auto* vec = static_cast<std::vector<uint8_t>*>(context);
  auto* bytes = static_cast<uint8_t*>(data);
  vec->insert(vec->end(), bytes, bytes + size);
}

}  // namespace

Image Image::loadPNG(const std::string& path) {
  Image img;
  int channels = 0;
  unsigned char* data = stbi_load(path.c_str(), &img.width, &img.height, &channels, 4);

  if (data == nullptr) {
    std::fprintf(stderr, "Failed to load image: %s\n", path.c_str());
    return img;
  }

  const size_t size = static_cast<size_t>(img.width) * static_cast<size_t>(img.height) * 4;
  img.pixels.assign(data, data + size);
  img.channels = 4;

  stbi_image_free(data);
  return img;
}

bool Image::savePNG(const std::string& path) const {
  if (!valid()) {
    return false;
  }

  const int stride = width * 4;
  int result = stbi_write_png(path.c_str(), width, height, 4, pixels.data(), stride);
  return result != 0;
}

Image Image::fromRGBA(const uint8_t* data, int w, int h) {
  Image img;
  img.width = w;
  img.height = h;
  img.channels = 4;

  const size_t size = static_cast<size_t>(w) * static_cast<size_t>(h) * 4;
  img.pixels.assign(data, data + size);

  return img;
}

namespace {

// Convert RGB to grayscale using luminance formula
inline double toGrayscale(uint8_t r, uint8_t g, uint8_t b) {
  return 0.299 * r + 0.587 * g + 0.114 * b;
}

// SSIM constants (from the original paper)
constexpr double K1 = 0.01;
constexpr double K2 = 0.03;
constexpr double L = 255.0;  // Dynamic range
constexpr double C1 = (K1 * L) * (K1 * L);
constexpr double C2 = (K2 * L) * (K2 * L);

// Window size for SSIM calculation
constexpr int WINDOW_SIZE = 8;

}  // namespace

double calculateSSIM(const Image& img1, const Image& img2) {
  if (!img1.valid() || !img2.valid()) {
    return 0.0;
  }

  if (img1.width != img2.width || img1.height != img2.height) {
    return 0.0;
  }

  const int w = img1.width;
  const int h = img1.height;

  // Convert to grayscale
  std::vector<double> gray1(static_cast<size_t>(w * h));
  std::vector<double> gray2(static_cast<size_t>(w * h));

  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      const size_t idx = static_cast<size_t>(y * w + x);
      const size_t pixel_idx = idx * 4;

      gray1[idx] = toGrayscale(img1.pixels[pixel_idx], img1.pixels[pixel_idx + 1],
                               img1.pixels[pixel_idx + 2]);
      gray2[idx] = toGrayscale(img2.pixels[pixel_idx], img2.pixels[pixel_idx + 1],
                               img2.pixels[pixel_idx + 2]);
    }
  }

  // Calculate SSIM over windows
  double ssim_sum = 0.0;
  int window_count = 0;

  for (int wy = 0; wy + WINDOW_SIZE <= h; wy += WINDOW_SIZE) {
    for (int wx = 0; wx + WINDOW_SIZE <= w; wx += WINDOW_SIZE) {
      // Calculate mean
      double mean1 = 0.0;
      double mean2 = 0.0;

      for (int dy = 0; dy < WINDOW_SIZE; ++dy) {
        for (int dx = 0; dx < WINDOW_SIZE; ++dx) {
          const size_t idx = static_cast<size_t>((wy + dy) * w + (wx + dx));
          mean1 += gray1[idx];
          mean2 += gray2[idx];
        }
      }

      const double window_pixels = static_cast<double>(WINDOW_SIZE * WINDOW_SIZE);
      mean1 /= window_pixels;
      mean2 /= window_pixels;

      // Calculate variance and covariance
      double var1 = 0.0;
      double var2 = 0.0;
      double covar = 0.0;

      for (int dy = 0; dy < WINDOW_SIZE; ++dy) {
        for (int dx = 0; dx < WINDOW_SIZE; ++dx) {
          const size_t idx = static_cast<size_t>((wy + dy) * w + (wx + dx));
          const double diff1 = gray1[idx] - mean1;
          const double diff2 = gray2[idx] - mean2;
          var1 += diff1 * diff1;
          var2 += diff2 * diff2;
          covar += diff1 * diff2;
        }
      }

      var1 /= (window_pixels - 1.0);
      var2 /= (window_pixels - 1.0);
      covar /= (window_pixels - 1.0);

      // SSIM formula
      const double numerator = (2.0 * mean1 * mean2 + C1) * (2.0 * covar + C2);
      const double denominator = (mean1 * mean1 + mean2 * mean2 + C1) * (var1 + var2 + C2);

      ssim_sum += numerator / denominator;
      ++window_count;
    }
  }

  if (window_count == 0) {
    return 1.0;  // Tiny images are considered identical
  }

  return ssim_sum / static_cast<double>(window_count);
}

Image generateDiffImage(const Image& actual, const Image& reference) {
  Image diff;

  if (!actual.valid() || !reference.valid()) {
    return diff;
  }

  // Use larger dimensions if they differ
  diff.width = std::max(actual.width, reference.width);
  diff.height = std::max(actual.height, reference.height);
  diff.channels = 4;
  diff.pixels.resize(static_cast<size_t>(diff.width) * static_cast<size_t>(diff.height) * 4);

  for (int y = 0; y < diff.height; ++y) {
    for (int x = 0; x < diff.width; ++x) {
      const size_t diff_idx = static_cast<size_t>(y * diff.width + x) * 4;

      // Check bounds
      const bool in_actual = (x < actual.width && y < actual.height);
      const bool in_reference = (x < reference.width && y < reference.height);

      if (!in_actual || !in_reference) {
        // Outside bounds of one image - mark as magenta
        diff.pixels[diff_idx + 0] = 255;
        diff.pixels[diff_idx + 1] = 0;
        diff.pixels[diff_idx + 2] = 255;
        diff.pixels[diff_idx + 3] = 255;
        continue;
      }

      const size_t actual_idx = static_cast<size_t>(y * actual.width + x) * 4;
      const size_t ref_idx = static_cast<size_t>(y * reference.width + x) * 4;

      const uint8_t ar = actual.pixels[actual_idx + 0];
      const uint8_t ag = actual.pixels[actual_idx + 1];
      const uint8_t ab = actual.pixels[actual_idx + 2];
      const uint8_t aa = actual.pixels[actual_idx + 3];

      const uint8_t rr = reference.pixels[ref_idx + 0];
      const uint8_t rg = reference.pixels[ref_idx + 1];
      const uint8_t rb = reference.pixels[ref_idx + 2];
      const uint8_t ra = reference.pixels[ref_idx + 3];

      // Check if pixels are identical
      if (ar == rr && ag == rg && ab == rb && aa == ra) {
        // Same pixel - show dimmed version of reference
        diff.pixels[diff_idx + 0] = static_cast<uint8_t>(rr / 3);
        diff.pixels[diff_idx + 1] = static_cast<uint8_t>(rg / 3);
        diff.pixels[diff_idx + 2] = static_cast<uint8_t>(rb / 3);
        diff.pixels[diff_idx + 3] = 255;
      } else {
        // Different pixel - show bright red
        diff.pixels[diff_idx + 0] = 255;
        diff.pixels[diff_idx + 1] = 0;
        diff.pixels[diff_idx + 2] = 0;
        diff.pixels[diff_idx + 3] = 255;
      }
    }
  }

  return diff;
}

CompareResult compareImages(const Image& actual, const Image& reference, double threshold) {
  CompareResult result;
  result.threshold = threshold;

  // Validate inputs
  if (!actual.valid()) {
    result.error_message = "Actual image is invalid";
    return result;
  }

  if (!reference.valid()) {
    result.error_message = "Reference image is invalid";
    return result;
  }

  // Check dimensions
  if (actual.width != reference.width || actual.height != reference.height) {
    result.error_message = "Image dimensions differ: actual " + std::to_string(actual.width) + "x" +
                           std::to_string(actual.height) + " vs reference " +
                           std::to_string(reference.width) + "x" + std::to_string(reference.height);

    // Generate diff image anyway for visualization
    Image diff = generateDiffImage(actual, reference);
    if (diff.valid()) {
      // Encode diff to PNG in memory using callback
      stbi_write_png_to_func(writePngToVector, &result.diff_image_png, diff.width, diff.height, 4,
                             diff.pixels.data(), diff.width * 4);
    }

    return result;
  }

  // Fast path: pixel-perfect comparison
  const size_t pixel_count = static_cast<size_t>(actual.width) * static_cast<size_t>(actual.height);
  const size_t byte_count = pixel_count * 4;

  if (std::memcmp(actual.pixels.data(), reference.pixels.data(), byte_count) == 0) {
    result.passed = true;
    result.pixel_perfect = true;
    result.ssim = 1.0;
    return result;
  }

  // Count different pixels
  for (size_t i = 0; i < pixel_count; ++i) {
    const size_t idx = i * 4;
    if (actual.pixels[idx + 0] != reference.pixels[idx + 0] ||
        actual.pixels[idx + 1] != reference.pixels[idx + 1] ||
        actual.pixels[idx + 2] != reference.pixels[idx + 2] ||
        actual.pixels[idx + 3] != reference.pixels[idx + 3]) {
      ++result.diff_pixels;
    }
  }

  // Calculate SSIM
  result.ssim = calculateSSIM(actual, reference);

  // Check threshold
  result.passed = (result.ssim >= threshold);

  // Generate diff image if failed
  if (!result.passed) {
    Image diff = generateDiffImage(actual, reference);
    if (diff.valid()) {
      // Encode diff to PNG in memory using callback
      stbi_write_png_to_func(writePngToVector, &result.diff_image_png, diff.width, diff.height, 4,
                             diff.pixels.data(), diff.width * 4);
    }

    result.error_message = "SSIM " + std::to_string(result.ssim) + " below threshold " +
                           std::to_string(threshold) + " (" + std::to_string(result.diff_pixels) +
                           " pixels differ)";
  }

  return result;
}

}  // namespace test
}  // namespace splot
