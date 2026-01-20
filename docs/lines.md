# Line Rendering in Splot

This document describes the antialiased line rendering implementation in Splot (Milestone M1.3).

## Overview

Splot renders high-quality antialiased lines using GPU-expanded quads and fragment shader distance-based antialiasing. This technique, inspired by [Datoviz](https://github.com/datoviz/datoviz), achieves smooth lines at any width without requiring expensive MSAA.

## Rendering Technique

### GPU-Expanded Quads

Each line segment is rendered as a quad (4 vertices, 6 indices):

```
     0 ---- 1
     |  /   |
     | /    |    Line direction →
     |/     |
     3 ---- 2
```

The vertex shader:
1. Transforms line endpoints from NDC to pixel space
2. Computes line direction and perpendicular vectors
3. Expands vertices outward by `linewidth/2 + antialias*1.5`
4. Extends along line direction for cap rendering
5. Converts back to NDC for rasterization

### Fragment Shader Antialiasing

The fragment shader computes the signed distance to the line center and applies a Gaussian falloff:

```glsl
float alpha = 1.0;
if (dist > halfWidth) {
    float d = (dist - halfWidth) / antialias;
    alpha = exp(-d * d);  // Gaussian falloff
}
```

This produces smooth edges that blend naturally, even at sub-pixel widths.

### Line Cap Styles

Four cap styles are supported:

| Cap | Description | Use Case |
|-----|-------------|----------|
| `NoCap` | Abrupt ending (no cap) | Connected polylines |
| `Round` | Circular caps | Default, natural look |
| `Square` | Extends past endpoint by half width | Technical drawings |
| `Butt` | Flat cap at exact endpoint | Precise positioning |

## API Usage

### Basic Example

```cpp
#include "splot/line_renderer.h"

splot::LineRenderer lineRenderer;

// In init:
lineRenderer.init();

// In frame:
lineRenderer.setLineCap(splot::LineCap::Round);
lineRenderer.beginBatch();

// Add individual segments
lineRenderer.addSegment(-0.5f, 0.0f, 0.5f, 0.0f,   // x0,y0 to x1,y1
                        1.0f, 0.0f, 0.0f, 1.0f,    // RGBA
                        3.0f);                       // width in pixels

// Or add a connected line strip
float points[] = { -0.8f, 0.0f, 0.0f, 0.3f, 0.8f, 0.0f };
lineRenderer.addLineStrip(points, 3, 0.0f, 1.0f, 0.0f, 1.0f, 2.0f);

// Draw all batched segments
lineRenderer.draw(framebufferWidth, framebufferHeight);

// In cleanup:
lineRenderer.shutdown();
```

### Configuration

```cpp
// Set cap style (default: NoCap for plotting)
lineRenderer.setLineCap(splot::LineCap::Round);  // Change if rounded ends needed

// Set antialiasing width in pixels (default: 1.5)
lineRenderer.setAntialias(1.5f);
```

## Performance

### Targets

| Metric | Target | Achieved |
|--------|--------|----------|
| 100K segments | 60 fps | 61 fps (16.36ms) |
| GPU memory | < 20MB for 100K | ~20MB |

### Memory Layout

Each line segment uses:
- 4 vertices × 44 bytes = 176 bytes
- 6 indices × 4 bytes = 24 bytes (uint32 for >65K vertices)
- Total: 200 bytes per segment

For 100K segments: ~20 MB vertex/index data.

### Optimizations

1. **Single draw call** - All segments batched together
2. **GPU expansion** - Quads computed in vertex shader, minimal CPU work
3. **Dynamic buffers** - Stream update without reallocation
4. **Early discard** - Fragments with alpha < 0.01 discarded

## Platform Support

The LineRenderer works across all Sokol backends:

| Platform | Backend | Tested |
|----------|---------|--------|
| Linux | OpenGL 3.3 Core | ✓ |
| macOS | Metal | Pending |
| Windows | Direct3D 11 | Pending |
| Web | WebGL2 (GLES3) | Pending |

## Examples

### 03_lines.cpp

Interactive demo showing:
- 6 sinusoidal curves at different widths and frequencies
- Animated time-series style visualization
- Line strip rendering

Controls:
- `Up/Down`: Change line width
- `Space`: Toggle animation
- `Escape`: Quit

### bench_lines.cpp

Performance benchmark:
- Tests 1K to 100K segments
- Displays frame time and FPS
- PASS/FAIL indicator for 60fps target

Controls:
- `1-4`: Set segment count (1K, 10K, 50K, 100K)
- `C`: Cycle cap styles
- `Space`: Toggle animation

## Technical Details

### Coordinate System

- Positions: Normalized Device Coordinates (NDC), range [-1, 1]
- Line width: Physical pixels
- Antialias width: Physical pixels (default 1.5)

### Shader Uniforms

The shader receives a single `vec4` uniform:
- `xy`: Framebuffer resolution in pixels
- `z`: Antialias width
- `w`: Line cap style (as float)

### Vertex Format

```cpp
struct LineVertex {  // 44 bytes
    float p0_x, p0_y;   // Start point (NDC)
    float p1_x, p1_y;   // End point (NDC)
    float r, g, b, a;   // Color
    float linewidth;    // Width in pixels
    float vertex_id;    // Corner ID (0-3)
};
```

## References

- [Datoviz antialias.glsl](https://github.com/datoviz/datoviz) - Original fragment shader AA technique
- [Nicolas P. Rougier - Antialiased 2D Grid, Pair, and Triplet Lines](http://jcgt.org/published/0002/02/08/) - Mathematical foundations
