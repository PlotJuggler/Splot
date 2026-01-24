# API Improvement Notes

Issues discovered while designing the tutorial series. These are gaps in the high-level `Plot` API that force users to drop down to the low-level component API for common features.

## 1. Plot doesn't expose renderers

`PlotLegend`, `PlotMarker`, and `CurveTracker` all require `LineRenderer&`, `MarkerRenderer&`, `TextRenderer&` to render. The `Plot` class creates these internally but doesn't expose them. Users wanting legend/annotations must abandon `Plot` entirely and manually compose all components (the pattern used in examples 14-17).

**Fix options:**
- `plot.lineRenderer()` / `plot.markerRenderer()` / `plot.textRenderer()` accessors
- Or integrate these features directly (see #2)

## 2. No legend/annotation integration in Plot

The `Plot` class handles axes, grid, curves, and interaction but stops short of legend and annotations. These are very common plotting features that every user will want.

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

## 3. PlotCurve has no `valueAt(x)` method

Example 17 (curve tracker) implements its own binary search to find the Y value at a given X coordinate. This should be a `PlotCurve` method since it has access to the underlying data and knows whether X values are monotonically increasing (enabling binary search).

**Suggested API:**
```cpp
// Interpolated value at X (for monotonic X data)
std::optional<double> curve.valueAt(double x) const;

// Nearest data point to X
std::optional<Point2D> curve.nearestPoint(double x) const;
```

## 4. VectorSeriesData lacks vector-based constructors

Currently you must either `pushBack()` one point at a time or use `setData(deque&&, deque&&)`. There's no constructor or method taking `std::vector<double>`, which is the most common container users will have.

**Suggested API:**
```cpp
// Constructor from vectors
VectorSeriesData(std::vector<double> x, std::vector<double> y);

// Set data from vectors (copies into internal deque)
void setData(const std::vector<double>& x, const std::vector<double>& y);
```

## 5. No curve data bounds accessor on PlotCurve

To get data bounds you must call `curve.data()->bounds()`. A convenience method on `PlotCurve` would be cleaner for the common case of checking what range a curve covers.

**Suggested API:**
```cpp
RectF curve.bounds() const; // delegates to data()->bounds()
```

## 6. Plot::setBackgroundColor vs Renderer::setClearColor confusion

In example 23, the clear color is set on `g_renderer.setClearColor()`, not on the `Plot`. The `Plot::setBackgroundColor()` method exists in the header but the actual background rendering appears to use the Renderer's clear color. Users would expect `plot.setBackgroundColor()` to be sufficient without also configuring the Renderer.

**Fix:** `Plot::render()` should call `setClearColor()` on the renderer it uses, or document clearly that the user must set the clear color on the Renderer separately.
