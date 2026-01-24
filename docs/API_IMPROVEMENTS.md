# API Improvement Notes

Issues and gaps in the public API, organized by priority.

---

## Completed

### ~~1. Ownership model~~ (done: df75bd8)

PlotCurve is now a template `PlotCurve<DataT = VectorSeriesData>` inheriting from `PlotCurveBase`. Data ownership is typed and explicit. `Plot::attachCurve(PlotCurveBase*)` accepts any specialization.

### ~~5. Verbose data setup~~ (done: 7c5e78b)

Added `VectorSeriesData(vector, vector)` constructor and `setData(vector, vector)` overload. Combined with the default `PlotCurve` constructor, usage is now:
```cpp
PlotCurve curve;
curve.data().pushBack(x, y);
```

### ~~10. No curve bounds accessor~~ (done: 7c5e78b)

Added `PlotCurveBase::bounds()` convenience method.

### ~~2. Plot doesn't expose renderers~~ (done)

Added `plot.lineRenderer()`, `plot.markerRenderer()`, `plot.textRenderer()` accessors for custom rendering extensions.

### ~~3. No legend/annotation/tracker integration in Plot~~ (done)

Integrated PlotLegend, PlotMarker, and CurveTracker directly into Plot's render and input pipelines:
```cpp
// Legend
plot.setLegendVisible(bool);
plot.setLegendPosition(LegendPosition);
plot.legend(); // PlotLegend& for detailed configuration

// Markers
plot.addMarker(MarkerType, Point2D); // returns PlotMarker&
plot.removeMarker(size_t index);
plot.clearMarkers();
plot.marker(size_t index); // PlotMarker&

// Tracker
plot.setTrackerEnabled(bool);
plot.setTrackerMode(TrackerMode);
plot.tracker(); // CurveTracker&
```

Render order: axes → grid → curves → markers → tracker → zoom rect → legend → text.
Input priority: legend → tracker → zoomer → panner → magnifier.

---

## High Priority

### 4. No simple usage example

The examples jump from raw triangle rendering (01) to manual line rendering (03) to complex multi-subplot curves (06). There's no example showing the minimal `Plot` + `PlotCurve` + `VectorSeriesData` workflow.

**Status:** Being addressed by the tutorial series (see `docs/TUTORIALS_PLAN.md`). Example 23 exists but is not the first example users encounter.

---

## Medium Priority

### 6. PlotCurve has no `valueAt(x)` method

Example 17 (curve tracker) implements its own binary search to find the Y value at a given X. This should be a `PlotCurveBase` method since it has access to the data and knows whether X values are monotonically increasing.

**Suggested API:**
```cpp
std::optional<double> curve.valueAt(double x) const;
std::optional<Point2D> curve.nearestPoint(double x) const;
```

### 7. Plot::setBackgroundColor is dead code

`Plot::setBackgroundColor()` stores a color in `impl_->background_color` but `render()` never uses it. The actual window background is controlled by `Renderer::setClearColor()` which is called before `Plot::render()`. One visual test calls it with no effect.

**Options:**
- Remove the method (breaking if anyone relies on it)
- Have `Plot::render()` draw a filled background quad in the plot area (requires a fill primitive or marker-based approach)
- Document that window background is the Renderer's responsibility, rename to `setPlotAreaBackground()` if we add plot-area-specific fill

### 8. Mixed integer types for sizes

`size_t` in `PlotSeriesData`, `uint32_t` in `LineRenderer`, `int` in `PlotAxis` tick count. Implicit conversions between these can hide bugs (truncation, sign issues).

**Fix:** Audit and unify to a consistent type policy. Use `size_t` for counts/indices, `int` for pixel coordinates, and minimize implicit conversions at API boundaries.

### 9. Thread-safety undocumented

The streaming use-case (`pushBack` while rendering) has no documented thread-safety guarantees. Users doing real-time data feeds need to know whether they need external synchronization.

**Fix:** Document thread-safety guarantees (or lack thereof) for `VectorSeriesData` mutation methods. If single-threaded only, state it explicitly. If concurrent access is a goal, consider a lock-free ring buffer or double-buffering approach.

---

## Low Priority

### 11. Marker type mismatches silently ignored

Calling `setShape()` on an `HLINE` marker compiles and runs but has no effect. Properties that don't apply to a marker type are silently ignored.

**Fix options:**
- Runtime warning/assert when setting inapplicable properties
- Type-safe variant: separate `PointMarker` / `HLineMarker` / `VLineMarker` classes that only expose relevant setters
- Document which properties apply to which marker types
