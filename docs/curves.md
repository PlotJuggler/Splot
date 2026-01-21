# Curve Rendering

This document describes the curve rendering system in Splot, including `PlotCurve`, curve styles, markers, and decimation.

## Overview

Splot provides six curve rendering styles for displaying data series:

| Style | Description | Use Case |
|-------|-------------|----------|
| **Lines** | Connected line segments | Time series, continuous data |
| **Dots** | Markers only | Scatter plots, discrete points |
| **LinesAndDots** | Lines with markers at data points | Highlighting individual samples |
| **Steps** | Horizontal then vertical (staircase) | Sample-and-hold data |
| **StepsInverted** | Vertical then horizontal | Event timelines |
| **Sticks** | Vertical lines from baseline | Bar charts, impulse responses |

## PlotCurve API

`PlotCurve` is the main user-facing class for rendering data series.

### Basic Usage

```cpp
#include <splot/plot_curve.h>
#include <splot/plot_series_data.h>

// Create data
std::vector<double> x = {0, 1, 2, 3, 4, 5};
std::vector<double> y = {0, 1, 4, 9, 16, 25};
auto data = std::make_unique<splot::VectorSeriesData>(x, y);

// Create curve
splot::PlotCurve curve(std::move(data));
curve.setStyle(splot::CurveStyleType::Lines);
curve.setColor(0.2F, 0.6F, 1.0F);  // Blue
curve.setLineWidth(2.0F);

// Render (in frame loop)
curve.render(plotArea, lineRenderer, markerRenderer);
```

### Curve Methods

| Method | Description |
|--------|-------------|
| `setStyle(CurveStyleType)` | Set rendering style |
| `style()` | Get current style |
| `setColor(r, g, b)` | Set RGB color (0-1 range) |
| `setColor(r, g, b, a)` | Set RGBA color with alpha |
| `setLineWidth(width)` | Set line width in pixels (1-10) |
| `setMarkerSize(size)` | Set marker size in pixels (4-20) |
| `setMarkerShape(shape)` | Set marker shape |
| `setVisible(visible)` | Show/hide curve |
| `isVisible()` | Check visibility |
| `setBaseline(y)` | Set baseline for Sticks style |
| `data()` | Access underlying data series |
| `invalidate()` | Mark data as changed (rebuilds decimation) |

## Curve Styles

### Lines

Connected line segments between consecutive data points.

```cpp
curve.setStyle(splot::CurveStyleType::Lines);
curve.setLineWidth(2.0F);  // 2-pixel wide lines
```

Best for: Time series, continuous measurements, waveforms.

### Dots

Markers rendered at each data point (no connecting lines).

```cpp
curve.setStyle(splot::CurveStyleType::Dots);
curve.setMarkerSize(8.0F);
curve.setMarkerShape(splot::MarkerShape::Circle);
```

Best for: Scatter plots, sampled data, point clouds.

### LinesAndDots

Combination of lines and markers.

```cpp
curve.setStyle(splot::CurveStyleType::LinesAndDots);
curve.setLineWidth(1.5F);
curve.setMarkerSize(6.0F);
```

Best for: Highlighting individual samples in a continuous series.

### Steps

Staircase pattern: horizontal segment at Y₀, then vertical to Y₁.

```
    ┌───
    │
────┘
```

```cpp
curve.setStyle(splot::CurveStyleType::Steps);
```

Best for: Sample-and-hold signals, digital values, quantized data.

### StepsInverted

Inverted staircase: vertical segment to Y₁, then horizontal.

```
────┐
    │
    └───
```

```cpp
curve.setStyle(splot::CurveStyleType::StepsInverted);
```

Best for: Event timelines, state transitions.

### Sticks

Vertical lines from baseline (default Y=0) to each data point.

```
│   │
│ │ │
│ │ │ │
──────────
```

```cpp
curve.setStyle(splot::CurveStyleType::Sticks);
curve.setBaseline(0.0);  // Lines from Y=0
```

Best for: Impulse responses, histogram-like displays, bar charts.

## CurveAttributes

Visual attributes are stored in `CurveAttributes`:

```cpp
struct CurveAttributes {
    float r, g, b, alpha;           // Color (0-1 range)
    float line_width;               // Line width in pixels
    float marker_size;              // Marker size in pixels
    MarkerShape marker_shape;       // Marker shape
    bool visible;                   // Visibility flag
    double baseline;                // Baseline for Sticks
};
```

## Marker Shapes

Six SDF-based marker shapes are available:

| Shape | Enum Value | Visual |
|-------|------------|--------|
| Circle | `MarkerShape::Circle` | ● |
| Square | `MarkerShape::Square` | ■ |
| Diamond | `MarkerShape::Diamond` | ◆ |
| Triangle | `MarkerShape::Triangle` | ▲ |
| Cross | `MarkerShape::Cross` | × |
| Plus | `MarkerShape::Plus` | + |

### MarkerRenderer

Markers use GPU-accelerated SDF (Signed Distance Field) rendering:

```cpp
splot::MarkerRenderer markerRenderer;
markerRenderer.init();

markerRenderer.beginBatch();
markerRenderer.addMarker(x, y, size, r, g, b, a, shape);
// ... add more markers ...
markerRenderer.draw(fbWidth, fbHeight);
```

Features:
- Fragment shader antialiasing (smooth edges at any size)
- Single draw call for all markers in batch
- Supports 2-20 pixel sizes

## Decimation

For large datasets (>2× pixel width), automatic Min-Max decimation is applied:

1. **When triggered**: Point count > 2 × plot width in pixels
2. **Algorithm**: For each pixel column, renders min and max Y values as a vertical line
3. **Result**: ~2000 vertical lines regardless of original point count

This enables 1M+ points at 50fps.

### Manual Invalidation

When data changes, call `invalidate()` to rebuild the decimation tree:

```cpp
// After modifying underlying data
curve.invalidate();
```

## Data Sources

`PlotCurve` accepts any `PlotSeriesData` implementation:

### VectorSeriesData

Owns the data in `std::vector`:

```cpp
std::vector<double> x = {...};
std::vector<double> y = {...};
auto data = std::make_unique<splot::VectorSeriesData>(x, y);
```

### Custom Data Sources

Implement the `PlotSeriesData` interface:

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

## Performance

| Metric | Target | Achieved |
|--------|--------|----------|
| Points (Lines) | 1M @ 50fps | ✓ |
| Points (Dots) | 100K @ 50fps | ✓ |
| Decimation build | <1ms for 1M points | ✓ |

## Example

See `examples/06_curves.cpp` for a demo showing all 6 curve styles in a grid layout:

```bash
./examples/06_curves
```

Controls:
- **Escape**: Quit
