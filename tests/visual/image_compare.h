/**
 * @file image_compare.h
 * @brief Image comparison utilities for visual regression testing
 *
 * Provides pixel-perfect comparison and SSIM (Structural Similarity Index)
 * for comparing rendered images against reference images.
 */

#ifndef SPLOT_TEST_IMAGE_COMPARE_H
#define SPLOT_TEST_IMAGE_COMPARE_H

#include <cstdint>
#include <string>
#include <vector>

namespace splot {
namespace test {

/**
 * @brief Result of an image comparison
 */
struct CompareResult {
  bool passed = false;         ///< True if images match within threshold
  bool pixel_perfect = false;  ///< True if images are byte-identical
  double ssim = 0.0;           ///< SSIM score (0.0 to 1.0)
  double threshold = 0.99;     ///< SSIM threshold used
  int diff_pixels = 0;         ///< Number of different pixels
  std::string error_message;   ///< Error message if comparison failed

  /// PNG-encoded diff image (empty if comparison passed or couldn't generate)
  std::vector<uint8_t> diff_image_png;
};

/**
 * @brief Image data container
 */
struct Image {
  std::vector<uint8_t> pixels;  ///< RGBA pixel data
  int width = 0;
  int height = 0;
  int channels = 4;  ///< Always RGBA (4 channels)

  bool valid() const {
    return !pixels.empty() && width > 0 && height > 0;
  }

  /// Load image from PNG file
  static Image loadPNG(const std::string& path);

  /// Save image to PNG file
  bool savePNG(const std::string& path) const;

  /// Create image from raw RGBA data
  static Image fromRGBA(const uint8_t* data, int w, int h);
};

/**
 * @brief Compare two images using hybrid pixel-perfect + SSIM approach
 *
 * Algorithm:
 * 1. Fast path: Check for pixel-perfect match (byte-by-byte)
 * 2. If not pixel-perfect: Calculate SSIM score
 * 3. Pass if SSIM >= threshold
 * 4. Generate diff image highlighting differences
 *
 * @param actual     The rendered image to test
 * @param reference  The reference image to compare against
 * @param threshold  SSIM threshold (0.0-1.0, default 0.99)
 * @return CompareResult with pass/fail status, SSIM score, and optional diff image
 */
CompareResult compareImages(const Image& actual, const Image& reference, double threshold = 0.99);

/**
 * @brief Calculate SSIM (Structural Similarity Index) between two images
 *
 * SSIM is a perceptual metric that considers luminance, contrast, and structure.
 * Returns 1.0 for identical images, lower values for more different images.
 *
 * @param img1 First image
 * @param img2 Second image
 * @return SSIM score (0.0 to 1.0)
 */
double calculateSSIM(const Image& img1, const Image& img2);

/**
 * @brief Generate a diff image highlighting differences between two images
 *
 * Output format:
 * - Unchanged pixels: Dimmed version of reference
 * - Changed pixels: Bright red
 *
 * @param actual    The actual (rendered) image
 * @param reference The reference image
 * @return Diff image showing differences
 */
Image generateDiffImage(const Image& actual, const Image& reference);

}  // namespace test
}  // namespace splot

#endif  // SPLOT_TEST_IMAGE_COMPARE_H
