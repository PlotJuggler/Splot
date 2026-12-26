# Splot as PlotJuggler 4's replacement for Qwt

Written 2026-12-26. It replaces `pj4_parity_plan.md` (July 2026, on the `pj4-parity` branch), which is not continued.

## Goal

Splot replaces Qwt in PlotJuggler 4 (PJ4), for the features PJ4 uses and no others. When the work is done, PJ4 links
no Qwt, and Splot is an Apache-2.0 Qt 6 plot library that PJ4 consumes.

## Why the July plan is not continued

The July plan put Splot's Sokol renderer inside a `QOpenGLWidget`. Since then PJ4 gained `PlotRhiCanvas`, which draws
curves, grid and markers through QRhi on OpenGL, D3D11, Metal, Vulkan and WebGL2. Against today's PJ4 the July design
fails on facts read in the code:

- Sokol picks one backend at compile time (Metal on macOS, D3D11 on Windows), while the Qt widget hands it an OpenGL
  framebuffer: it can draw on Linux only.
- PJ4 allows one graphics API per top-level window, and a `QOpenGLWidget` pins its window to OpenGL
  (`pj_widgets/GraphicsApi.h`). A Sokol plot next to a QRhi scene would force the whole application back to OpenGL.
- Splot's renderers support one plot per process; PJ4 shows a grid of docked plots.
- Splot's Qt layer is disabled under Emscripten; PJ4 ships in the browser.
- There is no QPainter path; PJ4 needs one for `--disable-opengl` and for a GPU failure.
- Curve data is cast to float32 before reduction. At epoch-scale time one float step is 64 s; PJ4 zooms to 2 ns.
- Text is one embedded font through stb_truetype; PJ4's axes, legend and tracker use Qt fonts, locale and metrics.

What Qwt still does for PJ4 is therefore not GPU drawing. It is the list under "Scope".

## Scope: what PJ4 uses from Qwt

Measured on PJ4 `main` at d382d3041 by searching `pj_plotting`, `pj_dialog_host` and `pj_app` for Qwt names. The rule
for the whole project: **a Splot class or method exists only if PJ4 calls its Qwt counterpart today.**

| Group | What PJ4 uses | Where in PJ4 |
|---|---|---|
| Plot shell | One canvas, bottom X and left Y axis (top and right are only switched off), replot order, auto-replot off, canvas swap between GPU and raster, QSS names | `PlotWidgetBase` |
| Layout | Axis extent from the tick labels, canvas aligned to the scales, minimum border distance so the canvas does not jitter, XY keep-ratio fit that settles | `PlotWidgetBase::applyRectKeepingRatio`, `updateLayout` |
| Plot title | Restored from the `title` attribute of a layout's `<plot>` and written back on save. Nothing in PJ4 sets one, so it is empty unless the layout file carries a text; `QwtPlot` then shows it above the canvas, which gets that much lower | `PlotWidget::xmlLoadState`, `xmlSaveState` |
| Linear scale | Major, medium and minor ticks, `Floating` on X, auto-scale, explicit step on Y | `PlotWidgetBase` |
| Time scale | Clock ticks in UTC and local time over a seconds axis | `PlotTimeScaleEngine`, `PlotTimeScaleDraw` |
| Tick labels | Fixed notation, 6 decimals, locale, trailing zeros stripped; time formats | `PlotScaleDraw` |
| Scale map | Value to pixel and back, per axis | about 20 files |
| Series | An indexed series of points in doubles, a rect of interest, a bounding rect, a content revision | `DatastoreCurveAdapter`, `FilteredCurveAdapter`, `PointSeriesXY`, `RevisionedSeries` |
| Curve | Lines, Dots, Lines and Dots, Sticks, Steps, Steps inverted; pen with width and dash; gaps at non-finite samples; samples far outside the view; title and legend suffix; visibility | `PlotCurve`, `PlotRhiGeometry` |
| Grid | Major and minor lines per axis, each with its pen | `PlotWidgetBase` |
| Marker | Vertical and horizontal line, an ellipse symbol with pen and brush, a label with alignment | `CurveTracker`, `PlotWidget` |
| Custom item | An item that paints itself with QPainter at a Z position | `PlotMarkersItem`, `MarkerPainter` |
| Legend | Inside the canvas, aligned to a corner, background, hidden curves kept greyed, click to toggle, collapse button, Ctrl+wheel resize; a checkable legend below the plot in the dialog preview | `PlotLegend`, `chart_preview_widget.cpp` |
| Tracker | A vertical line, a dot per curve, one value box with aligned columns, a reference line with deltas | `CurveTracker`, `TrackerTextEngine` |
| Zoom | Rubber-band rectangle, a zoom stack with a base, a minimum size, keep-ratio | `PlotZoomer` |
| Pan | Two triggers (Ctrl+left, middle), swappable with zoom | `PlotPanner` |
| Wheel | Zoom about the cursor, per-axis on the axis margins and with held X or Y keys, clamped to limits and to a 2 ns floor | `PlotMagnifier` |
| Painting | QRhi canvas (already PJ4's own code) and a QPainter canvas | `PlotRhiCanvas`, `QwtPlotCanvas` |

Not in scope, because PJ4 does not use it: logarithmic and power scales, top and right axes with ticks, fitted curves,
symbols other than the ellipse, image or vector export (`QwtPlotRenderer` appears in one test only), polar, bar,
spectrogram and every other Qwt plot type.

## Architecture

- **A Qt 6 library.** Splot depends on Qt Core, Gui and Widgets. It has no second text stack and no second event
  model.
- **Three layers inside it:**
  1. `axis`: scale divisions, tick engines, labels, scale maps, the layout solver. Qt Core plus font metrics. No
     widgets. This is the part compared with Qwt number by number.
  2. `scene`: the series interface, curves, grid, markers, custom items, legend and tracker as plain data that a
     painter reads. One scene, two painters.
  3. `widget`: the plot widget, the axis widgets, interaction, and the two canvases: QRhi (PJ4's `PlotRhi*` code) and
     QPainter.
- **Doubles until the last step.** Values stay double through mapping and reduction; only bounded screen coordinates
  become floats for the GPU.
- **Qwt is the oracle, never a source.** Qwt's licence is LGPL-based and Splot is Apache-2.0: no Qwt text is copied.
  Behaviour is reimplemented and proven against real Qwt, linked only into tests.
- **The Sokol renderer is not part of this library.** See "Open decisions".

## Existing Splot code

| Code | Fate |
|---|---|
| Zoom, pan, hit-region and modifier tests on `pj4-parity` | Port the cases to the new interaction layer |
| `ScaleMap`, value types (`Point`, `Rect`, `Range`, `Color`) | Reuse where they fit the `axis` layer |
| SSIM visual-test runner | Reuse the idea for whole-widget comparisons |
| `ScaleEngine`, `TickLabelFormatter`, `PlotAxis`, `PlotArea`, `Plot`, legend, tracker | Replaced by the new layers |
| Sokol renderers, `text_renderer`, M4 float path, `qt/` widgets, glad, exporter | Not used by the new library |

## Milestones

Each one ends with Qwt removed from something, or with a measured answer. The riskiest unknown comes first.

### M1. Ticks, labels and layout equal to Qwt (the gate)

Risk retired: whether Qwt's axis behaviour can be reproduced at a reasonable cost. If it cannot, the project stops at
the "smallest useful version" below.

- M1a. `splot_axis`: `ScaleDiv`, `LinearScaleEngine`, `TimeScaleEngine`, label formatting. A differential test of
  seeded cases against Qwt 6.3.0: widths from 2 ns to 1e12, epoch-scale centres, inverted intervals, `Floating` on and
  off, UTC and a zone with daylight saving. **Done: all 14,500 cases are equal to the last bit, and 18,511 labels equal
  PJ4's label code.**
- M1b. Scale map and layout solver: axis extents from font metrics, canvas rect, border distances. The keep-ratio fit
  is PJ4's own code over the layout and is tested at M5. Differential test against a real `QwtPlot` for several fonts,
  sizes and label lengths, including a resize round trip and a scrolling time axis whose canvas width must not
  oscillate. **Done: 15,844 of 15,850 cases match after `replot()`, after the event loop and when settled. The other 6
  are among the 300 that switch between seconds and clock time, in plots 100 to 164 pixels wide, and match from the
  next `replot()` on.**

Done when every case matches, or each class of difference is listed, explained and accepted.

### M2. A scene between PJ4's GPU canvas and Qwt

Risk retired: PJ4's GPU canvas can live without Qwt. This step is done in PJ4.

- The `PlotRhi*` builders take a scene snapshot (Splot's `scene` types) in place of `const QwtPlot*`. An adapter
  fills the snapshot from the Qwt objects, so nothing else changes yet.
- Done when no Qwt header is included by `PlotRhiCanvas`, `PlotRhiGeometry` or `PlotRhiTextAtlas`,
  `plot_rhi_render_test` is green on every backend and in the browser, and `plot_canvas_benchmark` shows no loss.
- **Done in PJ4 pull request 1891 (not merged): 443 plotting tests and 159 GPU tests pass on Linux, and
  `plot_canvas_benchmark` shows no loss in 7 cases. The browser is checked by that pull request's CI.**

### M3. A QPainter painter on the same scene

Risk retired: two definitions of how a curve is drawn become one.

- The raster canvas paints the scene with QPainter: all six styles, dashes, gaps at non-finite samples, far samples
  without integer overflow, grid, markers, custom items.
- Done when it matches Qwt's QPainter output within the render test's thresholds, and it replaces Qwt's item painting
  on PJ4's raster path.
- **Splot half done (`painter/`): lines, grid and ellipse markers are bit-identical to Qwt's raster canvas; steps, sticks,
  dense dots and dashes differ within the bounds that `qwt_painter_differential_test.cpp` states.**

### M4. Interaction without Qwt base classes

Risk retired: event and rubber-band behaviour.

- Zoom, pan and wheel as Splot classes over Qt events and the Splot scale maps, with the cases ported from
  `pj4-parity`. PJ4's `PlotZoomer`, `PlotPanner` and `PlotMagnifier` keep their policy and lose their Qwt base.
- Done when PJ4's clamp, zoom and keep-ratio tests pass with unchanged expectations.
- **Splot half done (`interaction/`): 1,000 random event sequences against Qwt with zero differences.**

### M5. The plot widget, behind a switch

Risk retired: integration (docking, QSS, legend, tracker, fallback).

- **Splot half done (`plot/`): `splot::Plot` with its `AxisWidget`s and `RasterCanvas`, in the place of `QwtPlot`,
  `QwtScaleWidget` and `QwtPlotCanvas`. Its header states the order of `replot()`.
  `qwt_plot_differential_test.cpp` drives it and a `QwtPlot` with the same calls, at device pixel ratios 1 and 2:
  settled rectangles, canvas maps and pictures are equal, except where the canvas is empty, where Qwt draws its ticks
  beside its own grid lines, and where a title is longer than its axis. It has no plot title and no legend; PJ4
  draws its legend with QPainter on the canvas.**
- Before the swap, PJ4 tests that reach Qwt types directly are moved to `PlotWidgetBase` accessors, so that they can
  judge both shells.
- `ChartPreviewWidget` in `pj_dialog_host` moves first: it is small and has its own test.
- Then `PlotWidgetBase`, with the legend and the tracker, selected by a switch.
- Done when the full PJ4 suite, the browser suite and a QA pass are green on both shells.

### After M5

The new shell becomes the default for one release with Qwt kept as a test-only oracle. Then Qwt is removed from PJ4
(`3rdparty/qwt`, `PJ_SYSTEM_QWT`, the notices), and the reference images are frozen.

## Oracles

- **Numbers:** the differential tests of M1 against Qwt.
- **Pixels:** PJ4's `plot_rhi_render_test`, which compares the GPU canvas with Qwt's QPainter output. It covers the
  canvas only, so M1b and M5 add whole-widget comparisons that include the axes.
- **Behaviour:** PJ4's plotting tests, run against both shells.
- **Cost:** `plot_canvas_benchmark` and the browser vertex budgets. A reference image never comes from Splot's own
  output.

## What stays in PJ4

Datastore adapters, marker topics, what the tracker shows, XML persistence and time bases, the curve editor and
statistics, colour policy, docking, undo, linked zoom, theme tokens. Splot supplies mechanisms; PJ4 supplies meaning.

## Rules that keep the project from stalling

- No public Splot API without a PJ4 caller.
- Each milestone lowers the count of lines that mention Qwt in `pj_plotting/widget` (585 on 2026-12-26). A milestone
  that does not is stopped and reviewed.
- Two shells are alive only during M5.

## The smallest useful version

If M1 shows that axis and layout parity is expensive: do M2 and M3 (one scene, two painters, Qwt kept for shell and
axes) and rebuild `ChartPreviewWidget` on `PlotWidgetBase`. That removes the duplicated scale draw and the second
drawing definition, and leaves Qwt as a pinned, unpatched dependency.

## Decisions

The owner set the goal (PJ4 without Qwt) and the licence (Apache-2.0) and left the route open. These were decided on
2026-12-26, after separate views from Opus, Codex and Gemini; each says when it would be worth reopening.

1. **The library grows in the Splot repository.** PJ4 consumes it as a pinned revision, with a local-checkout option
   for development, as it does for `plotjuggler_sdk`. Reason: Splot is the Apache-2.0 product and PJ4 is MPL-2.0, so
   code written in the PJ4 tree would have to be relicensed file by file later. The cost is that a change can cross
   two repositories; the backends and the browser are covered by building the PJ4 branch that pins the Splot revision.
   Two council members preferred growing it inside PJ4 for that CI coverage. Reopen if cross-repository changes slow
   M2 or M3 down measurably.
2. **M2 is done in PJ4**, because the code it changes lives there.
3. **The Sokol renderer and the `pj4-parity` branch are left as they are** until M5 is done; nothing new depends on
   them. They are removed from `main`, or kept as a demo, when the new library stands.
4. **PJ4 code that moves into Splot** (`PlotRhi*`, `PlotSampleReducer`, `PlotScaleDraw`,
   `pj_widgets/src/TimeFormat.cpp`) changes from MPL-2.0 to Apache-2.0 by the owner's decision. Each file's pull
   requests are checked for other contributors before it moves.
5. **PlotJuggler pins `3rdparty/splot` to a commit of the branch `qwt-parity`.** That branch is append-only (no rebase,
   no force-push) and is merged to `main` without squash, so every pinned commit stays reachable.
