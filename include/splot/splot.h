/**
 * @file splot.h
 * @brief Main header for the Splot plotting library
 *
 * Splot is a high-performance 2D plotting library designed for
 * real-time visualization of millions of data points at 50+ Hz.
 *
 * @version 0.1.0
 */

#ifndef SPLOT_SPLOT_H
#define SPLOT_SPLOT_H

// Core components
#include "splot/color.h"
#include "splot/curve_tracker.h"
#include "splot/legend_item.h"
#include "splot/plot_axis.h"
#include "splot/plot_grid.h"
#include "splot/plot_legend.h"
#include "splot/plot_zoomer.h"
#include "splot/scale_engine.h"
#include "splot/text_renderer.h"
#include "splot/tick_label_formatter.h"

#define SPLOT_VERSION_MAJOR 0
#define SPLOT_VERSION_MINOR 1
#define SPLOT_VERSION_PATCH 0

namespace splot {

/**
 * @brief Get the library version as a string
 * @return Version string in format "major.minor.patch"
 */
inline const char* version() {
  return "0.1.0";
}

}  // namespace splot

#endif  // SPLOT_SPLOT_H
