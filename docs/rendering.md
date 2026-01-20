# Rendering Pipeline

This document describes Splot's GPU rendering architecture.

## Overview

Splot uses [Sokol](https://github.com/floooh/sokol) as the graphics abstraction layer, providing:

- **OpenGL 3.3** (Linux/Windows desktop)
- **Metal** (macOS)
- **Direct3D 11** (Windows)
- **WebGL2** (Browser via Emscripten)

## Renderer Class

The `Renderer` class (`include/splot/renderer.h`) wraps Sokol GFX with a simplified API for 2D plotting.

### Design Principles

1. **PIMPL Pattern** - Implementation details hidden from public API for ABI stability
2. **Stream Buffering** - Vertices accumulated in CPU buffer, flushed to GPU in batches
3. **Immediate Mode API** - Draw calls specify geometry directly (no retained objects)

### Usage

```cpp
#include "splot/renderer.h"

splot::Renderer renderer;

// In init callback
renderer.init();
renderer.setClearColor(splot::Color::darkGray());

// In frame callback
renderer.beginFrame();

splot::Vertex vertices[] = {
    {0.0f, 0.5f, 1.0f, 0.0f, 0.0f, 1.0f},   // x, y, r, g, b, a
    {0.5f, -0.5f, 0.0f, 1.0f, 0.0f, 1.0f},
    {-0.5f, -0.5f, 0.0f, 0.0f, 1.0f, 1.0f},
};
renderer.drawTriangles(vertices, 3);

renderer.endFrame();

// In cleanup callback
renderer.shutdown();
```

## Shader Pipeline

### Vertex Format

```cpp
struct Vertex {
    float x, y;       // Position in NDC [-1, 1]
    float r, g, b, a; // Color
};
```

### Shader Sources

Shaders are embedded as strings with preprocessor selection per backend:

| Backend | Shader Language | Selection |
|---------|-----------------|-----------|
| Desktop OpenGL | GLSL 330 | `SOKOL_GLCORE` |
| WebGL2 | GLSL ES 300 | `SOKOL_GLES3` |
| Metal | MSL | `SOKOL_METAL` |
| Direct3D 11 | HLSL | `SOKOL_D3D11` |

### Vertex Shader

```glsl
// GLSL 330 (desktop)
#version 330
layout(location=0) in vec2 position;
layout(location=1) in vec4 color;
out vec4 v_color;

void main() {
    gl_Position = vec4(position, 0.0, 1.0);
    v_color = color;
}
```

### Fragment Shader

```glsl
#version 330
in vec4 v_color;
out vec4 frag_color;

void main() {
    frag_color = v_color;
}
```

## Buffer Management

### Stream Buffer Strategy

The renderer uses a **stream buffer** for dynamic vertex data:

1. Vertices accumulated in CPU-side `std::vector`
2. Buffer updated with `sg_update_buffer()` before draw
3. Single draw call per flush
4. Maximum 65,536 vertices per buffer (configurable)

```cpp
sg_buffer_desc desc{};
desc.size = MAX_VERTICES * sizeof(Vertex);
desc.usage.vertex_buffer = true;
desc.usage.stream_update = true;  // Optimized for frequent updates
```

### Batching

Multiple `drawTriangles()` calls are automatically batched:

```cpp
renderer.drawTriangles(tri1, 3);  // Added to batch
renderer.drawTriangles(tri2, 3);  // Added to batch
renderer.endFrame();              // Single GPU upload + draw call
```

## Pipeline Configuration

### Blending

Alpha blending enabled for transparency:

```cpp
pip_desc.colors[0].blend.enabled = true;
pip_desc.colors[0].blend.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA;
pip_desc.colors[0].blend.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
```

### Viewport and Scissor

```cpp
renderer.setViewport({0, 0, width, height});
renderer.setScissor({x, y, w, h});  // Clip rendering to region
```

## Performance Targets

| Metric | Target | M1.2 Status |
|--------|--------|-------------|
| Triangles at 60fps | 10,000+ | Verified |
| Vertices per batch | 65,536 | Implemented |
| Draw calls per frame | 1 (batched) | Implemented |

## Future Optimizations (M1.3+)

1. **Instanced Rendering** - For line segments with width
2. **Persistent Mapped Buffers** - Reduce upload overhead
3. **Multiple Pipelines** - Different shaders for lines, points, etc.
4. **Dirty Region Tracking** - Only update changed data
