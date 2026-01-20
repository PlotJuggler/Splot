# Curve Rendering System Design (M2.2)

**Date:** 2026-01-20
**Milestone:** M2.2 - Curve Rendering
**Status:** Approved

## Overview

This document describes the design for the curve rendering system in Splot. The system must handle multiple curve styles (Lines, Dots, Steps, etc.) while efficiently rendering millions of data points using GPU-accelerated decimation.

## Architecture

The curve rendering system consists of four layers:

### 1. Data Layer - PlotSeriesData Interface

Abstract interface providing access to X/Y data without dictating storage:

```cpp
class PlotSeriesData {
public:
    virtual ~PlotSeriesData() = default;
    virtual size_t size() const = 0;
    virtual double xAt(size_t index) const = 0;
    virtual double yAt(size_t index) const = 0;
    virtual void bounds(double& xMin, double& xMax,
                       double& yMin, double& yMax) const = 0;
};
```

**Initial Implementation**: `VectorSeriesData` - owns `std::vector<double>` for x and y.

**Future Implementations**: `ReferenceSeriesData` (wraps external arrays), `StreamingSeriesData` (ring buffers), computed series, etc.

### 2. Decimation Layer - DecimatedSeries

Already implemented in M1.4. Wraps `PlotSeriesData` and uses `MinMaxTree` for efficient range queries. When rendering 1M points into 1920 pixels, queries ~1920 vertical ranges instead of processing all points.

**Strategy**: Lazy decimation with caching
- Build `MinMaxTree` on first render
- Mark dirty on data changes
- Rebuild only when needed
- Threshold: use decimation when `data.size() > plotArea.width() * 2`

### 3. Rendering Layer

Two specialized renderers:

**LineRenderer** (exists from M1.3):
- Handles line segments and line strips
- Fragment shader antialiasing
- Batched rendering (single draw call per batch)

**MarkerRenderer** (new in M2.2):
- Handles point markers using instanced quads
- SDF (Signed Distance Field) computation in fragment shader
- Resolution-independent, perfectly smooth markers
- Extensible to multiple shapes (circle, square, diamond, etc.)

#### MarkerRenderer Design

**Vertex Layout**:
```cpp
struct MarkerVertex {
    float x, y;          // Center position (NDC)
    float size;          // Marker size in pixels
    float r, g, b, a;    // Color
    float shape;         // Shape type (0=circle, 1=square, etc.)
};
```

**Fragment Shader SDF**:
```glsl
float sdf_circle(vec2 p, float radius) {
    return length(p) - radius;
}

float sdf_square(vec2 p, float size) {
    vec2 d = abs(p) - vec2(size);
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

// Antialiasing
float dist = sdf_circle(uv, 0.5);
float alpha = smoothstep(0.0, antialias, -dist);
```

**API**:
```cpp
class MarkerRenderer {
public:
    void init();
    void shutdown();
    void beginBatch();
    void addMarker(float x, float y, float size,
                   float r, float g, float b, float a,
                   MarkerShape shape);
    void draw(int fb_width, int fb_height);
};
```

Matches `LineRenderer` API pattern for consistency.

### 4. Curve Layer - PlotCurve

High-level API that combines data, decimation, and rendering.

**Public API**:
```cpp
class PlotCurve {
public:
    PlotCurve(std::unique_ptr<PlotSeriesData> data);

    void setStyle(CurveStyleType type);
    void setColor(float r, float g, float b);
    void setWidth(float width);
    void setVisible(bool visible);

    void render(const PlotArea& area,
                LineRenderer& lineRenderer,
                MarkerRenderer& markerRenderer);

    const PlotSeriesData& data() const;
};
```

**Internal Structure (PIMPL)**:
```cpp
struct PlotCurve::Impl {
    std::unique_ptr<PlotSeriesData> data_;
    std::unique_ptr<DecimatedSeries> decimated_;  // Lazy build
    std::unique_ptr<CurveStyle> style_;
    CurveAttributes attrs_;
    bool decimated_dirty_ = true;
};
```

## Curve Styles - Strategy Pattern

Each curve style implements the `CurveStyle` interface:

```cpp
class CurveStyle {
public:
    virtual ~CurveStyle() = default;
    virtual void render(const PlotSeriesData& data,
                       const DecimatedSeries* decimated,
                       const PlotArea& plotArea,
                       LineRenderer& lineRenderer,
                       MarkerRenderer& markerRenderer,
                       const CurveAttributes& attrs) = 0;
};
```

### Style Implementations

#### 1. LineStyle - Connected Line Segments

Most common style. Uses `LineRenderer::addLineStrip()`.

**With Decimation**: Query MinMaxTree for one vertical range per pixel column, render as vertical lines.

**Without Decimation**: Convert all points to NDC, render as connected line strip.

#### 2. DotsStyle - Markers Only

Uses `MarkerRenderer` to place a marker at each data point.

**With Decimation**: Sample points at pixel resolution to avoid overdraw.

**Without Decimation**: Render all points as markers.

#### 3. LinesAndDotsStyle

Combines `LineStyle` and `DotsStyle` - renders both lines and markers.

#### 4. StepsStyle - Staircase Pattern

Horizontal segment followed by vertical segment between each pair of points.

```
  (x0,y0) ----→ (x1,y0)
                   |
                   ↓
                (x1,y1)
```

Converts data into H+V line segments.

#### 5. StepsInvertedStyle

Vertical segment followed by horizontal segment (inverse of StepsStyle).

```
  (x0,y0)
     |
     ↓
  (x0,y1) ----→ (x1,y1)
```

#### 6. SticksStyle - Vertical Lines from Baseline

Vertical line from baseline (usually y=0) to each data point. Common for bar-like visualizations.

```
       |
       |
  _____|_____  (baseline)
       |
       |
```

## Performance Strategy

### Decimation Decision

On each render:
1. Check if data size > threshold (`plotArea.width() * 2`)
2. If yes and decimated tree exists → use decimated rendering
3. If yes but no tree → build tree (lazy), then use decimated rendering
4. If no → render full resolution

### Rendering Efficiency

- **Single draw call per renderer**: Batch all geometry before calling `draw()`
- **MinMaxTree performance**: Build ~30M pts/sec, query <1ms (from M1.4 benchmarks)
- **GPU batching**: All vertices uploaded once per frame
- **No CPU overdraw**: Decimation ensures we never process more points than pixels

### Memory

- MinMaxTree overhead: 2.5× raw data size (verified in M1.4)
- Lazy build: only pay cost for visible curves
- No cached NDC geometry (computed on-demand from data)

## Implementation Order

### Phase 1 - Core Infrastructure
1. Define interfaces (`PlotSeriesData`, `CurveStyle`) in headers
2. Implement `VectorSeriesData` (simple owned storage)
3. Implement `MarkerRenderer` with circle SDF
4. Implement `PlotCurve` with PIMPL

### Phase 2 - Basic Styles
1. `LineStyle` - Uses existing `LineRenderer`
2. `DotsStyle` - Tests `MarkerRenderer`
3. `LinesAndDotsStyle` - Combines both renderers

### Phase 3 - Advanced Styles
1. `StepsStyle` and `StepsInvertedStyle`
2. `SticksStyle`
3. Add more marker shapes to `MarkerRenderer` (square, diamond)

### Phase 4 - Optimization
1. Profile with 1M point benchmark
2. Optimize decimation threshold heuristics
3. Verify all styles meet 50fps @ 1M points target

## File Structure

```
include/splot/
  plot_series_data.h       // PlotSeriesData interface + VectorSeriesData
  curve_style.h            // CurveStyle interface + CurveStyleType enum
  plot_curve.h             // PlotCurve (PIMPL, public API)
  marker_renderer.h        // MarkerRenderer (PIMPL)
  curve_attributes.h       // Color, width, style settings

src/
  plot_series_data.cpp     // VectorSeriesData implementation
  marker_renderer.cpp      // Shader, vertex buffer, batching logic
  plot_curve.cpp           // PlotCurve::Impl, lazy decimation
  curve_styles.cpp         // All 6 style implementations in one file

examples/
  06_curves.cpp            // Demo all 6 styles side-by-side

benchmarks/
  bench_curves.cpp         // 100K, 1M points, all 6 styles
```

Keeping all style implementations in one compilation unit since they're small and closely related.

## Acceptance Criteria

From IMPLEMENTATION_PLAN.md:

- [ ] 1M points rendered at 50fps for Lines style
- [ ] All 6 curve styles implemented and tested
- [ ] Smooth dots at all sizes (2-20 pixels)
- [ ] Example demonstrates all styles working
- [ ] Benchmark verifies performance targets

## Design Decisions Summary

| Decision | Rationale |
|----------|-----------|
| Abstract `PlotSeriesData` interface | Flexibility for PlotJuggler's diverse data sources |
| Lazy decimation with caching | Avoids work for hidden curves, optimizes common case |
| Strategy pattern for styles | Clean separation, no branches in hot path, extensible |
| Separate `MarkerRenderer` | Proper foundation for M4.2 marker system |
| Simple Qt-like API | Familiar to PlotJuggler developers |
| Single file for styles | Small implementations, related functionality |

## Future Extensions

- Custom user-defined curve styles via plugin interface
- Filled curves (area under curve)
- Error bars and confidence intervals
- Color gradients along curve (per-vertex colors)
- Texture mapping for marker shapes
