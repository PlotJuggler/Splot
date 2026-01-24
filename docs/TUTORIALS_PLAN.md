# Splot Tutorial Series

## Overview

Create 8 tutorials in a `tutorials/` directory, each introducing one concept using the high-level `Plot` API. All tutorials follow the same Sokol app structure and use CLI11 when command-line arguments are needed.

## File Structure

```
tutorials/
  CMakeLists.txt
  01_hello_plot.cpp
  02_multiple_curves.cpp
  03_curve_styles.cpp
  04_interaction.cpp
  05_axes_and_grid.cpp
  06_custom_ranges.cpp
  07_large_datasets.cpp
  08_streaming.cpp
```

## Tutorial Progression

### 01_hello_plot.cpp — "Hello, Plot!"
**Concept:** Minimal setup - window, one curve, auto-scale
**What it does:** Creates a Plot, fills a VectorSeriesData with a sine wave (100 points), attaches one PlotCurve, renders it.
**New APIs:** `Plot`, `PlotCurve`, `VectorSeriesData`, `Renderer`, `adapters::fromSokol()`
**CLI11:** No (absolute minimum code)
**Result:** A window with a blue sine wave, axes, and grid visible by default.

### 02_multiple_curves.cpp — "Multiple Curves"
**Concept:** Multiple curves with different colors and line widths
**What it does:** Plots sin, cos, and a composite wave as three curves with distinct colors and widths.
**New APIs:** `curve.setColor(r, g, b)`, `curve.setLineWidth()`, `Color::fromHex()`
**CLI11:** `--points N` (number of data points, default 1000)
**Result:** Three colored curves overlaid on the same plot.

### 03_curve_styles.cpp — "Curve Styles"
**Concept:** The 6 CurveStyleType values and marker customization
**What it does:** Renders the same small dataset (30 points) with each of the 6 styles, vertically offset so all are visible simultaneously.
**New APIs:** `curve.setStyle()` (all 6 types), `curve.setMarkerShape()`, `curve.setMarkerSize()`, `curve.setBaseline()`
**CLI11:** No
**Result:** Six offset curves, each in a different style (Lines, Dots, LinesAndDots, Steps, StepsInverted, Sticks).

### 04_interaction.cpp — "Zoom and Pan"
**Concept:** Interactive navigation - zoom, pan, rectangle zoom, reset
**What it does:** Renders a dense signal (10000 pts) and enables all three interaction modes. 'R' key resets to auto-scale.
**New APIs:** `plot.setZoomEnabled()`, `plot.setPanEnabled()`, `plot.setRectZoomEnabled()`, `plot.autoScale(0.05)`
**CLI11:** No
**Result:** A dense waveform the user can zoom (scroll), pan (middle-drag), and rectangle-zoom (right-drag).

### 05_axes_and_grid.cpp — "Customizing Axes and Grid"
**Concept:** Axis appearance and grid style configuration
**What it does:** Customizes axes (colors, tick count) and grid (major solid, minor dotted, per-axis control). Includes a `--dark` flag to demonstrate theme switching.
**New APIs:** `plot.xAxis().setAxisColor()`, `.setLabelColor()`, `.setMajorTickCount()`, `plot.grid().setMajorGridConfig()`, `.setMinorGridConfig()`, `GridLineStyle::DASHED/DOTTED`
**CLI11:** `--dark` (switch to dark background with light axes/grid)
**Result:** A styled plot with customized axis colors and dashed/dotted grid lines.

### 06_custom_ranges.cpp — "Manual Ranges and Margins"
**Concept:** Disabling auto-scale, explicit axis ranges, margins, background color
**What it does:** Plots a full dataset but shows only a windowed portion via explicit X/Y ranges. Demonstrates margin control and background color.
**New APIs:** `plot.setAutoScaleEnabled(false)`, `plot.setXRange()`, `plot.setYRange()`, `plot.setMargins()`, `plot.setBackgroundColor()`
**CLI11:** `--x-min`, `--x-max`, `--y-min`, `--y-max` (optional range overrides)
**Result:** A plot showing a specific portion of the data with custom margins.

### 07_large_datasets.cpp — "Million Points"
**Concept:** Large datasets with automatic M4 decimation
**What it does:** Generates 1M points of a complex signal, attaches it with decimation enabled. Shows that rendering stays fast. Includes `--no-decimation` to compare.
**New APIs:** `curve.setDecimationEnabled()`, `curve.isDecimationEnabled()`
**CLI11:** `--points N` (default 1000000), `--no-decimation`
**Result:** A plot with 1M points that renders at 60 FPS thanks to automatic decimation.

### 08_streaming.cpp — "Streaming Data"
**Concept:** Live data append, invalidation, and sliding-window display
**What it does:** Simulates a live sensor feed by appending points every frame. The plot scrolls to show the last N seconds. Demonstrates pushBack, pushBatch, and invalidate().
**New APIs:** `data->pushBack()`, `data->pushBatch()`, `curve.invalidate()`, `stm_now()`/`stm_sec()` for timing
**CLI11:** `--rate N` (points/second, default 10000), `--window W` (visible seconds, default 5.0)
**Result:** A live-scrolling chart that stays smooth as point count grows.

## Common Structure (all tutorials)

```cpp
// CLI11 before Sokol (with pragma warning suppression)
#include <cli11/CLI11.hpp>

#define SOKOL_IMPL
#define SOKOL_NO_ENTRY
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/plot.h"
#include "splot/plot_curve.h"
#include "splot/plot_series_data.h"
#include "splot/renderer.h"
#include "splot/sokol_adapter.h"

namespace {
  splot::Renderer g_renderer;
  splot::Plot g_plot;
  // ... curves and data ...

  void init() { g_renderer.init(); g_plot.init(); /* setup */ }
  void frame() { g_renderer.beginFrame(); g_plot.render(w, h); g_renderer.endFrame(); }
  void event(const sapp_event* e) { /* forward to g_plot via adapters */ }
  void cleanup() { g_renderer.shutdown(); }
}

int main(int argc, char* argv[]) {
  CLI::App app{"Splot Tutorial N: Title"};
  // args...
  CLI11_PARSE(app, argc, argv);
  sapp_desc desc{};
  // ... callbacks, 1280x720, high_dpi, logger ...
  sapp_run(&desc);
}
```

Tutorials without CLI11 args (01, 03, 04) will omit the CLI11 include, `SOKOL_NO_ENTRY`, and custom `main()`, using `sokol_main()` instead.

## Build Integration

`tutorials/CMakeLists.txt` reuses the same `add_splot_example()` pattern from `examples/CMakeLists.txt`. Add `add_subdirectory(tutorials)` in the root CMakeLists.txt gated by a `SPLOT_BUILD_TUTORIALS` option.

## Key Files to Reference
- `examples/23_plot_simple.cpp` — Template for the Sokol+CLI11+Plot pattern
- `include/splot/plot.h` — Plot API surface
- `include/splot/plot_curve.h` — Curve styles, colors, markers
- `include/splot/plot_series_data.h` — VectorSeriesData, pushBack/pushBatch
- `examples/CMakeLists.txt` — Build helper function

## Verification
1. `cmake -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo && cmake --build build -j$(nproc)` — all tutorials compile without warnings
2. Run each tutorial manually to verify visual correctness
3. Tutorials with CLI11 args: test with `--help` and with custom values
