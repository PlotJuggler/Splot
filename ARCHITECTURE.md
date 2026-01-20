# Splot Architecture

This document describes the current software architecture. Updated as the project evolves.

**Last Updated:** M1.2 - Basic Rendering Pipeline

---

## Directory Structure

```
splot/
├── include/splot/       # Public headers
│   ├── splot.h          # Version info
│   └── renderer.h       # Core renderer class
├── src/                 # Implementation files
│   └── renderer.cpp     # Renderer implementation
├── examples/            # Runnable demos
│   ├── 01_window.cpp    # Basic window
│   ├── 02_triangle.cpp  # Colored triangles
│   └── qt/              # Qt6 integration examples
│       ├── splot_widget.h/.cpp  # QOpenGLWidget wrapper
│       └── main.cpp     # Qt application demo
├── external/            # Third-party code
│   └── glad/            # GLAD OpenGL loader (for Qt)
├── benchmarks/          # Performance tests
│   └── bench_draw_calls.cpp
├── tests/               # Unit tests
│   └── test_placeholder.cpp
├── docs/                # Documentation
│   └── rendering.md     # Rendering pipeline docs
└── third_party/         # (via FetchContent)
```

## Dependencies

| Dependency | Version | Purpose | Integration |
|------------|---------|---------|-------------|
| Sokol | master | Graphics abstraction | FetchContent |
| cglm | 0.9.4 | Math library | FetchContent |
| GoogleTest | 1.14.0 | Testing | FetchContent |
| GLAD | 0.1.36 | OpenGL loader (Qt only) | Generated in external/ |
| Qt6 | 6.x | GUI framework (optional) | System package |

## Component Diagram

```
┌─────────────────────────────────────────────────────────────┐
│                        Application                          │
│  (examples/02_triangle.cpp)                                 │
└─────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌─────────────────────────────────────────────────────────────┐
│                      splot::Renderer                        │
│  ┌─────────────┐  ┌──────────────┐  ┌──────────────┐       │
│  │ Clear Color │  │ Draw Calls   │  │ Viewport     │       │
│  │ Management  │  │ (Triangles)  │  │ / Scissor    │       │
│  └─────────────┘  └──────────────┘  └──────────────┘       │
│                              │                              │
│  ┌─────────────────────────────────────────────────┐       │
│  │                  Impl (PIMPL)                    │       │
│  │  - Pipeline (shaders)                           │       │
│  │  - Vertex buffer (stream)                       │       │
│  │  - Pass action (clear)                          │       │
│  │  - Staged vertices (CPU batch)                  │       │
│  └─────────────────────────────────────────────────┘       │
└─────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌─────────────────────────────────────────────────────────────┐
│                         Sokol                               │
│  ┌──────────┐  ┌──────────┐  ┌──────────┐  ┌──────────┐    │
│  │ sokol_gfx│  │sokol_app │  │sokol_glue│  │ sokol_log│    │
│  └──────────┘  └──────────┘  └──────────┘  └──────────┘    │
└─────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌─────────────────────────────────────────────────────────────┐
│                    Platform Backend                         │
│  ┌──────────┐  ┌──────────┐  ┌──────────┐  ┌──────────┐    │
│  │ OpenGL   │  │  Metal   │  │  D3D11   │  │  WebGL2  │    │
│  │ (Linux)  │  │ (macOS)  │  │(Windows) │  │  (WASM)  │    │
│  └──────────┘  └──────────┘  └──────────┘  └──────────┘    │
└─────────────────────────────────────────────────────────────┘
```

## Qt6 Integration Architecture

When embedding Splot in Qt6 via `QOpenGLWidget`:

```
┌─────────────────────────────────────────────────────────────┐
│                    Qt Application                           │
│  (examples/qt/main.cpp)                                     │
└─────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌─────────────────────────────────────────────────────────────┐
│                     SplotWidget                             │
│  (QOpenGLWidget subclass)                                   │
│                                                             │
│  ┌─────────────────────────────────────────────────────┐   │
│  │ initializeGL():                                      │   │
│  │   1. gladLoadGL() - Load GL functions via GLAD       │   │
│  │   2. sg_setup() - Initialize Sokol                   │   │
│  │   3. Create pipeline, buffers                        │   │
│  ├─────────────────────────────────────────────────────┤   │
│  │ paintGL():                                           │   │
│  │   1. sg_begin_pass() with Qt's framebuffer (id=0)    │   │
│  │   2. Draw commands                                   │   │
│  │   3. sg_end_pass(), sg_commit()                      │   │
│  └─────────────────────────────────────────────────────┘   │
└─────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌─────────────────────────────────────────────────────────────┐
│                   GLAD + Sokol                              │
│  ┌────────────────────┐  ┌────────────────────────┐        │
│  │ GLAD (glad.h)      │  │ Sokol (sokol_gfx.h)    │        │
│  │ - GL function      │  │ - SOKOL_EXTERNAL_GL    │        │
│  │   pointers         │  │ - Uses GLAD functions  │        │
│  └────────────────────┘  └────────────────────────┘        │
└─────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌─────────────────────────────────────────────────────────────┐
│                 Qt's OpenGL Context                         │
│  (Managed by QOpenGLWidget)                                 │
└─────────────────────────────────────────────────────────────┘
```

**Key Points:**
- GLAD must be included BEFORE any Qt headers (Qt pulls in GL headers)
- Use `SOKOL_EXTERNAL_GL_LOADER` to tell Sokol we provide GL functions
- Qt's slots keyword conflicts with Sokol - use `#undef slots` workaround
- Framebuffer ID 0 = Qt's default framebuffer

## Classes

### splot::Renderer

**File:** `include/splot/renderer.h`, `src/renderer.cpp`

**Purpose:** Core rendering abstraction wrapping Sokol GFX.

**Pattern:** PIMPL (Pointer to Implementation)

**Public API:**
```cpp
class Renderer {
    void init();
    void shutdown();
    bool isInitialized() const;

    void setClearColor(const Color& color);
    Color clearColor() const;

    void beginFrame();
    void endFrame();

    void setViewport(const Viewport& viewport);
    void setScissor(const Viewport& scissor);

    void drawTriangles(const Vertex* vertices, uint32_t count);

    int framebufferWidth() const;
    int framebufferHeight() const;
};
```

**Internal State (Impl):**
- `sg_pipeline` - Compiled shader program
- `sg_buffer` - Stream vertex buffer (65K vertices)
- `sg_pass_action` - Frame clear settings
- `std::vector<Vertex>` - CPU-side vertex batch

### splot::Vertex

**File:** `include/splot/renderer.h`

```cpp
struct Vertex {
    float x, y;       // Position in NDC [-1, 1]
    float r, g, b, a; // Color [0, 1]
};
```

### splot::Color

**File:** `include/splot/renderer.h`

```cpp
struct Color {
    float r, g, b, a;
    static Color rgb(float r, float g, float b);
    static Color rgba(float r, float g, float b, float a);
    // Predefined: black(), white(), red(), green(), blue(), darkGray()
};
```

### splot::Viewport

**File:** `include/splot/renderer.h`

```cpp
struct Viewport {
    int x, y, width, height;
};
```

## Data Flow

### Frame Rendering

```
1. renderer.beginFrame()
   └─> sg_begin_pass() with clear color

2. renderer.drawTriangles(vertices, count)
   └─> Append to stagedVertices vector

3. renderer.endFrame()
   ├─> sg_update_buffer() with stagedVertices
   ├─> sg_apply_pipeline()
   ├─> sg_apply_bindings()
   ├─> sg_draw()
   ├─> sg_end_pass()
   └─> sg_commit()
```

### Buffer Update Strategy

- **Current:** Full buffer update per frame via `sg_update_buffer()`
- **Capacity:** 65,536 vertices (configurable `MAX_VERTICES`)
- **Usage:** `stream_update` - optimized for frequent full updates

## Shader Pipeline

| Stage | Backend | Language |
|-------|---------|----------|
| Vertex | OpenGL | GLSL 330 |
| Vertex | WebGL2 | GLSL ES 300 |
| Vertex | Metal | MSL |
| Vertex | D3D11 | HLSL (vs_4_0) |
| Fragment | (same per backend) |

Vertex attributes:
- `location=0`: position (vec2)
- `location=1`: color (vec4)

## Build Configuration

### CMake Targets

| Target | Type | Description |
|--------|------|-------------|
| `splot` | STATIC | Core library |
| `01_window` | EXECUTABLE | Window example |
| `02_triangle` | EXECUTABLE | Triangle example |
| `qt_splot_widget` | EXECUTABLE | Qt6 integration example (optional) |
| `glad` | STATIC | GLAD OpenGL loader (Qt only) |
| `bench_draw_calls` | EXECUTABLE | Performance benchmark |
| `test_placeholder` | EXECUTABLE | Test infrastructure |

### Backend Selection

Set automatically by CMake based on platform:

| Platform | Define | Backend |
|----------|--------|---------|
| Linux | `SOKOL_GLCORE` | OpenGL 3.3 |
| macOS | `SOKOL_METAL` | Metal |
| Windows | `SOKOL_D3D11` | Direct3D 11 |
| Emscripten | `SOKOL_GLES3` | WebGL2 |

## Thread Safety

**Current:** Not thread-safe. All Renderer calls must be from the main thread (same thread as Sokol callbacks).

## Memory Management

- **GPU buffers:** Created in `init()`, destroyed in `shutdown()`
- **CPU vertex batch:** `std::vector` with reserved capacity, cleared each frame
- **No dynamic allocation during frame rendering** (after initial reservation)
