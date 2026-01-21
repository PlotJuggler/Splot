/**
 * @file plot_exporter.h
 * @brief Export plots to image files (PNG, JPEG)
 *
 * PlotExporter renders plots to offscreen framebuffers at arbitrary
 * resolutions and saves them to image files.
 *
 * Usage:
 * @code
 * PlotExporter exporter;
 * exporter.exportPNG("plot.png", 1920, 1080, [&](int w, int h) {
 *     plot_area.setCanvasSize(w, h);
 *     // ... render code ...
 * });
 * @endcode
 */

#ifndef SPLOT_PLOT_EXPORTER_H
#define SPLOT_PLOT_EXPORTER_H

#include "splot/color.h"

#include <functional>
#include <memory>
#include <string>

namespace splot {

/**
 * @brief Exports plots to PNG and JPEG image files
 *
 * Uses offscreen rendering to support arbitrary output resolutions
 * independent of window size.
 */
class PlotExporter {
public:
    /**
     * @brief Callback function that renders the plot
     *
     * The callback receives the export dimensions and should render
     * the complete plot at that size. All renderers (LineRenderer,
     * TextRenderer, etc.) should use these dimensions.
     *
     * @param canvas_width  Export width in pixels
     * @param canvas_height Export height in pixels
     */
    using RenderCallback = std::function<void(int canvas_width, int canvas_height)>;

    PlotExporter();
    ~PlotExporter();

    PlotExporter(const PlotExporter&) = delete;
    PlotExporter& operator=(const PlotExporter&) = delete;
    PlotExporter(PlotExporter&&) noexcept;
    PlotExporter& operator=(PlotExporter&&) noexcept;

    /**
     * @brief Export plot to PNG file
     *
     * PNG is lossless and supports alpha transparency.
     *
     * @param filename Path to output file
     * @param width    Export width in pixels
     * @param height   Export height in pixels
     * @param render   Callback that renders the plot
     * @return true if export succeeded, false on error
     */
    bool exportPNG(const std::string& filename,
                   int width, int height,
                   RenderCallback render);

    /**
     * @brief Export plot to JPEG file
     *
     * JPEG is lossy but produces smaller files. Does not support transparency.
     *
     * @param filename Path to output file
     * @param width    Export width in pixels
     * @param height   Export height in pixels
     * @param render   Callback that renders the plot
     * @param quality  JPEG quality (1-100, default 90)
     * @return true if export succeeded, false on error
     */
    bool exportJPEG(const std::string& filename,
                    int width, int height,
                    RenderCallback render,
                    int quality = 90);

    /**
     * @brief Set background color for exported images
     *
     * Default is white. For PNG, alpha is preserved.
     * For JPEG, alpha is ignored (composited against white).
     */
    void setBackgroundColor(const Color& color);

    /**
     * @brief Get current background color
     */
    Color backgroundColor() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace splot

#endif  // SPLOT_PLOT_EXPORTER_H
