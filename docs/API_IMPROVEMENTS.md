# API Improvement Notes

Issues and gaps in the public API, organized by priority.

---

## High Priority

### 1. Ownership model is error-prone

`Plot::attachCurve(PlotCurve*)` takes a non-owning raw pointer while `PlotCurve(std::unique_ptr<PlotSeriesData>)` takes ownership. This asymmetry is confusing and invites use-after-free bugs.

**Options:**
- `plot.attachCurve(std::shared_ptr<PlotCurve>)` for shared ownership
- `plot.attachCurve(std::unique_ptr<PlotCurve>)` for exclusive ownership (Plot manages lifetime)
- Keep raw pointer but document lifetime requirements clearly

### 2. Plot doesn't expose renderers

`PlotLegend`, `PlotMarker`, and `CurveTracker` all require `LineRenderer&`, `MarkerRenderer&`, `TextRenderer&` to render. The `Plot` class creates these internally but doesn't expose them. Users wanting legend/annotations must abandon `Plot` entirely and manually compose all components (the pattern in examples 14-17).

**Fix options:**
- `plot.lineRenderer()` / `plot.markerRenderer()` / `plot.textRenderer()` accessors
- Or integrate these features directly (see #3)

### 3. No legend/annotation/tracker integration in Plot

The `Plot` class handles axes, grid, curves, and interaction but stops short of legend and annotations. These are very common plotting features.

**Suggested API:**
```cpp
// Legend
plot.setLegendVisible(bool);
plot.setLegendPosition(LegendPosition);
plot.legend(); // returns PlotLegend& for detailed configuration

// Annotations
plot.addMarker(PlotMarker marker); // returns handle/index
plot.removeMarker(size_t index);
plot.clearMarkers();

// Curve tracker
plot.setTrackerEnabled(bool);
plot.tracker(); // returns CurveTracker& for configuration
```

### 4. No simple usage example

The examples jump from raw triangle rendering (01) to manual line rendering (03) to complex multi-subplot curves (06). There's no example showing the minimal `Plot` + `PlotCurve` + `VectorSeriesData` workflow.

**Status:** Being addressed by the tutorial series (see `docs/TUTORIALS_PLAN.md`). Example 23 exists but is not the first example users encounter.

---

## Medium Priority

### 5. Verbose data setup

Creating a simple curve requires too many steps:
```cpp
auto data = std::make_unique<VectorSeriesData>();
std::deque<double> x(...), y(...);
data->setData(std::move(x), std::move(y));
auto curve = std::make_unique<PlotCurve>(std::move(data));
plot.attachCurve(curve.get());
```

`VectorSeriesData` also lacks a `std::vector`-based constructor — the most common container users will have.

**Suggested API:**
```cpp
// Direct vector constructor
VectorSeriesData(std::vector<double> x, std::vector<double> y);

// Set data from vectors
void setData(const std::vector<double>& x, const std::vector<double>& y);

// One-liner on Plot (highest convenience, if ownership model is resolved)
PlotCurve& plot.addCurve(std::vector<double> x, std::vector<double> y);
```

### 6. PlotCurve has no `valueAt(x)` method

Example 17 (curve tracker) implements its own binary search to find the Y value at a given X. This should be a `PlotCurve` method since it has access to the data and knows whether X values are monotonically increasing.

**Suggested API:**
```cpp
std::optional<double> curve.valueAt(double x) const;
std::optional<Point2D> curve.nearestPoint(double x) const;
```

### 7. Plot::setBackgroundColor vs Renderer::setClearColor confusion

In example 23, the clear color is set on `g_renderer.setClearColor()`, not on the `Plot`. `Plot::setBackgroundColor()` exists in the header but the actual rendering uses the Renderer's clear color. Users expect `plot.setBackgroundColor()` to work standalone.

**Fix:** `Plot::render()` should set the clear color itself, or document the separation clearly.

### 8. Mixed integer types for sizes

`size_t` in `PlotSeriesData`, `uint32_t` in `LineRenderer`, `int` in `PlotAxis` tick count. Implicit conversions between these can hide bugs (truncation, sign issues).

**Fix:** Audit and unify to a consistent type policy. Use `size_t` for counts/indices, `int` for pixel coordinates, and minimize implicit conversions at API boundaries.

### 9. Thread-safety undocumented

The streaming use-case (`pushBack` while rendering) has no documented thread-safety guarantees. Users doing real-time data feeds need to know whether they need external synchronization.

**Fix:** Document thread-safety guarantees (or lack thereof) for `VectorSeriesData` mutation methods. If single-threaded only, state it explicitly. If concurrent access is a goal, consider a lock-free ring buffer or double-buffering approach.

---

## Low Priority

### 10. No curve data bounds accessor on PlotCurve

To get data bounds you must call `curve.data()->bounds()`. A convenience `curve.bounds()` would be cleaner.

**Suggested API:**
```cpp
RectF curve.bounds() const; // delegates to data()->bounds()
```

### 11. Marker type mismatches silently ignored

Calling `setShape()` on an `HLINE` marker compiles and runs but has no effect. Properties that don't apply to a marker type are silently ignored.

**Fix options:**
- Runtime warning/assert when setting inapplicable properties
- Type-safe variant: separate `PointMarker` / `HLineMarker` / `VLineMarker` classes that only expose relevant setters
- Document which properties apply to which marker types
