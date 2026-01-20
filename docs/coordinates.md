# Coordinate System and ScaleMap

This document describes the coordinate transformation system in Splot, including `ScaleMap` for linear transformations and `PlotArea` for canvas layout management.

## Overview

Splot uses a two-stage coordinate transformation:

1. **Data coordinates** → **Pixel coordinates** (via `ScaleMap`)
2. **Pixel coordinates** → **NDC** (Normalized Device Coordinates, for GPU rendering)

```
Data Space              Pixel Space              NDC Space
(0.0, 10.0) x      →   (60, 1240) pixels   →   (-1, +1)
(-1.0, 1.0) y      →   (40, 680) pixels    →   (-1, +1)
```

## ScaleMap

`ScaleMap` provides linear transformation between data and pixel coordinates.

### Basic Usage

```cpp
#include <splot/scale_map.h>

splot::ScaleMap map;
map.setDataRange(0.0, 100.0);    // Data goes from 0 to 100
map.setPixelRange(0.0, 800.0);   // Maps to 0-800 pixels

double pixel = map.transform(50.0);     // → 400.0
double data = map.invTransform(400.0);  // → 50.0
```

### Inverted Axes

For Y-axis with 0 at the bottom (screen coordinates have Y=0 at top):

```cpp
splot::ScaleMap yMap;
yMap.setDataRange(0.0, 100.0);
yMap.setPixelRange(0.0, 600.0);
yMap.setInverted(true);

// Now: data 0 → pixel 600 (bottom), data 100 → pixel 0 (top)
double py = yMap.transform(0.0);   // → 600.0
double py2 = yMap.transform(100.0); // → 0.0
```

### Properties

| Method | Description |
|--------|-------------|
| `dataMin()`, `dataMax()` | Get data range bounds |
| `pixelMin()`, `pixelMax()` | Get pixel range bounds |
| `dataRange()` | `dataMax - dataMin` |
| `pixelRange()` | `pixelMax - pixelMin` |
| `scale()` | Pixels per data unit (`pixelRange / dataRange`) |
| `isInverted()` | Check if axis is inverted |

## PlotArea

`PlotArea` manages the canvas layout (margins) and owns the X/Y `ScaleMap` instances.

### Layout

```
┌─────────────────────────────────────────────┐
│                 margin_top                  │
│     ┌───────────────────────────────┐       │
│     │                               │       │
│  m  │         PLOT AREA             │   m   │
│  a  │                               │   a   │
│  r  │   (where data is rendered)    │   r   │
│  g  │                               │   g   │
│  i  │                               │   i   │
│  n  │                               │   n   │
│  _  │                               │   _   │
│  l  │                               │   r   │
│  e  └───────────────────────────────┘   i   │
│  f                                      g   │
│  t          margin_bottom               h   │
│                                         t   │
└─────────────────────────────────────────────┘
      └─────────────────────────────┘
                 canvas_width
```

### Basic Usage

```cpp
#include <splot/plot_area.h>

splot::PlotArea area;
area.setCanvasSize(1280, 720);           // Total window size
area.setMargins(60, 40, 40, 60);         // left, right, top, bottom

// Set data ranges
area.setXRange(0.0, 10.0);
area.setYRange(-1.0, 1.0);

// Transform coordinates
double px = area.dataToPixelX(5.0);      // X data → pixel
double py = area.dataToPixelY(0.5);      // Y data → pixel
double dx = area.pixelToDataX(400.0);    // pixel → X data
double dy = area.pixelToDataY(300.0);    // pixel → Y data

// Check if point is inside plot area
if (area.contains(mouseX, mouseY)) {
    // Handle mouse interaction
}
```

### Auto-Scaling

Automatically set data ranges from data bounds:

```cpp
// With no padding
area.autoScale(xMin, xMax, yMin, yMax);

// With 5% padding on each side
area.autoScale(xMin, xMax, yMin, yMax, 0.05);
```

### Accessing ScaleMaps

For fine-grained control:

```cpp
splot::ScaleMap& xMap = area.xScaleMap();
splot::ScaleMap& yMap = area.yScaleMap();

// Toggle Y-axis inversion
yMap.setInverted(!yMap.isInverted());
```

### Properties

| Method | Description |
|--------|-------------|
| `canvasWidth()`, `canvasHeight()` | Total canvas size |
| `width()`, `height()` | Plot area size (canvas minus margins) |
| `left()`, `right()`, `top()`, `bottom()` | Plot area bounds in pixels |
| `marginLeft/Right/Top/Bottom()` | Margin sizes |

## Pixel to NDC Conversion

The GPU expects Normalized Device Coordinates (NDC: -1 to +1). Convert after PlotArea transformation:

```cpp
float pixelToNdcX(float px, int fbWidth) {
    return (px / fbWidth) * 2.0f - 1.0f;
}

float pixelToNdcY(float py, int fbHeight) {
    // Flip Y: pixel 0 at top → NDC +1
    return 1.0f - (py / fbHeight) * 2.0f;
}
```

## Performance

All transformations are simple linear operations:

| Operation | Throughput |
|-----------|------------|
| `ScaleMap.transform()` | ~500M/s |
| `ScaleMap.invTransform()` | ~500M/s |
| `PlotArea.dataToPixelX/Y()` | ~500M/s |

Target was 10M/s; achieved 50× margin.

## Example

See `examples/05_coordinates.cpp` for a complete interactive demo with:
- Mouse wheel zoom
- Click-drag pan
- Y-axis inversion toggle
- Crosshair cursor tracking

## Numerical Stability

ScaleMap handles extreme ranges correctly:
- Very small ranges (1e-15 scale)
- Very large ranges (1e15 scale)
- Round-trip accuracy: `invTransform(transform(x)) ≈ x` within floating-point precision
