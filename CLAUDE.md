# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

**Splot** is a high-performance 2D plotting library being developed to replace Qwt in PlotJuggler. The library must handle **millions of data points at 50 Hz** with GPU acceleration and WebAssembly support.

### Key Requirements

- **Performance**: Millions of points per curve, 50 Hz refresh, streaming data
- **Platforms**: Linux, macOS, Windows, WebAssembly
- **Qt Independence**: Core is Qt-free; Qt is one possible backend
- **Technology**: C++17/20, CMake, Conan

## Architecture Decisions

### Rendering Backend: Sokol

The project uses **Sokol** (https://github.com/floooh/sokol) as the graphics abstraction layer:
- `sokol_gfx.h` - GPU rendering (OpenGL 3.3, WebGL2, Metal, D3D11)
- `sokol_app.h` - Window/context/input
- `sokol_fontstash.h` - Text rendering (uses stb_truetype)

**Why Sokol**: WASM-first design, minimal footprint, simple API, single-header integration.

### Core Optimization Techniques

Based on Datoviz analysis (see `RESEARCH.md` Appendix A), implement:

1. **Min-Max Tree Decimation** - Reduce millions of points to ~2000 vertical lines (one per pixel column)
2. **Fragment Shader Antialiasing** - Analytical AA via distance functions, 100× faster than MSAA
3. **SDF Markers** - Shapes computed in fragment shader, 4 vertices per marker
4. **Dirty Tracking** - Only upload changed data ranges to GPU
5. **Batch Rendering** - One draw call per visual type

### Dependency Stack

| Component | Library |
|-----------|---------|
| Graphics | Sokol |
| Text | sokol_fontstash.h |
| Font parsing | stb_truetype |
| Math | cglm (or custom) |

**Rejected**: NanoVG, Skia, ImPlot (see `RESEARCH.md` Appendix D), bgfx (more complex than needed, see `RESEARCH.md` Final Recommendation)

### Coding Guidelines

**PIMPL Pattern**: Use the PIMPL (Pointer to Implementation) idiom when practical to:
- Keep dependencies private and out of public headers
- Improve ABI compatibility for library consumers
- Reduce compile times by hiding implementation details

Example:
```cpp
// splot/renderer.h (public header)
class Renderer {
public:
    Renderer();
    ~Renderer();
    void draw();
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// renderer.cpp (implementation)
struct Renderer::Impl {
    sg_pipeline pipeline;  // Sokol types hidden from users
    // ...
};
```

**When to use PIMPL:**
- Public API classes (Renderer, PlotCurve, etc.)
- Classes with complex dependencies (Sokol, platform-specific code)

**When NOT to use PIMPL:**
- Internal implementation classes
- Performance-critical hot paths (PIMPL adds indirection)
- Simple value types

**Implementation Location**: Prefer putting method implementations in `.cpp` files rather than headers:
- Header-only is acceptable for one-liner methods or templates
- For everything else, use `.cpp` files to reduce compile times and avoid multiple definition issues
- Exception: Performance-critical code called thousands of times per second may benefit from inlining

**Naming Conventions**: Follow these patterns consistently:

| Category | Convention | Examples |
|----------|------------|----------|
| Dimension parameters | `canvas_width`, `canvas_height` | `draw(canvas_width, canvas_height)` |
| Plot classes | Prefix with `Plot` | `PlotArea`, `PlotAxis`, `PlotGrid`, `PlotZoomer` |
| Boolean setters | `setXEnabled(bool)` | `setDecimationEnabled(true)` |
| Boolean getters | `isXEnabled()` | `isDecimationEnabled()` |
| Property getters | No `get` prefix | `width()`, `height()`, `xMin()` |
| Scissor clipping | `applyPlotAreaClip()`, `clearPlotAreaClip()` | Clips to PlotArea region |

**Terminology:**
- **Canvas**: The entire rendering surface (full window dimensions)
- **PlotArea**: The region where data is drawn (canvas minus margins)

## Build Commands

Quick reference for building and testing (see `BUILD.md` for full details):

```bash
# Native build (Linux/macOS/Windows)
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build . -j$(nproc)
ctest --output-on-failure

# Run example
./examples/01_window

# WASM build (requires Emscripten)
# If emcmake is not found, Emscripten needs to be activated:
# source ~/emsdk/emsdk_env.sh  # Or wherever emsdk is installed

mkdir build-wasm && cd build-wasm
emcmake cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j$(nproc)

# Serve WASM examples locally
cd examples
python3 -m http.server 8080
# Open in browser: http://localhost:8080/09_zoom.html
# (Replace 09_zoom.html with the example you want to test)
```

**WASM Build Notes:**
- Emscripten generates `.html`, `.js`, and `.wasm` files for each example
- The `.html` file loads the `.js` which loads the `.wasm` module
- Must be served via HTTP (not `file://`) due to CORS restrictions
- All Splot features work identically in WASM (same Sokol backend)
- Keyboard shortcuts use semantic key abstraction (layout-independent)

### Build Type Policy

**ALWAYS use `RelWithDebInfo` as the default build type** unless the user explicitly requests otherwise.

| Build Type | When to Use |
|------------|-------------|
| `RelWithDebInfo` | **Default**. Optimized code + debug symbols. Use for development, benchmarking, and profiling. |
| `Release` | Final builds, WASM production. No debug symbols. |
| `Debug` | Only when stepping through code with a debugger. **Never for benchmarking.** |

**Why this matters for benchmarking:**
- Debug builds disable optimizations (-O0), making performance measurements **meaningless**
- Debug builds include iterator checks, bounds checking, and other overhead
- A function taking 14% in Debug might take only 2% in Release (7× difference observed)
- `RelWithDebInfo` gives accurate performance + usable stack traces in `perf`

**Before any profiling or benchmarking, verify the build type:**
```bash
grep "CMAKE_BUILD_TYPE" CMakeCache.txt
```

## Key Documentation

- `BUILD.md` - Complete build instructions for all platforms
- `PLOT_REQUIREMENTS.md` - Full feature requirements (derived from Qwt usage in PlotJuggler)
- `RESEARCH.md` - Backend research, Datoviz analysis, dependency decisions
- `IMPLEMENTATION_PLAN.md` - Detailed milestone plan with tasks and acceptance criteria
- `docs/TESTING.md` - How to write and run unit tests and visual regression tests

## Implementation Phases

1. **Foundation**: Sokol integration, line rendering with fragment shader AA, Min-Max Tree
2. **Core Visuals**: SDF markers, text, axis system, grid
3. **Interaction**: Pan/zoom, mouse tracking, rectangle zoom
4. **Polish**: Legend, export (PNG/SVG), Qt backend
5. **Optimization**: Streaming support, dirty tracking, multi-curve batching

## Milestone Requirements

Each milestone must include (when applicable):

| Deliverable | Description |
|-------------|-------------|
| **Documentation** | Update RESEARCH.md, PLOT_REQUIREMENTS.md, or add implementation notes. Mark completed items, document deviations from plan. |
| **Examples** | Runnable demos in `examples/` that exercise the new functionality. Must compile and run on at least one platform. |
| **Benchmarks** | Performance measurements in `benchmarks/`. Track points rendered, frame time, memory usage. Compare against targets (1M points @ 50Hz). |
| **WASM Verification** | Build and test the WASM version. A milestone is **not complete** until examples work in the browser. Use `scripts/screenshot.js` to capture and verify. |
| **Cleanup** | Remove dead code, TODOs addressed or documented, consistent formatting, no compiler warnings. |

### Benchmark Targets

| Metric | Target |
|--------|--------|
| Points per curve | 1,000,000+ |
| Frame time | <20ms (50 Hz) |
| Zoom/pan latency | <20ms |
| WASM bundle size | Minimize (Sokol helps here) |

## Workflow Rules

### Commit Process

When the user says "commit", do NOT commit directly. Instead:

1. **Spawn a code-review agent** to review all staged/unstaged changes
2. The reviewer checks: code quality, consistency with architecture, no regressions, documentation updated
3. **Only commit if the reviewer approves**
4. If the reviewer finds issues, fix them first, then re-review

---

## Meta-Optimization: Effective Claude Code Usage

Best practices for working efficiently on this project with Claude Code.

### Planning First

- **Always plan before coding**. Use plan mode (shift+tab twice) for complex tasks
- Time invested in planning saves ~3x in follow-up corrections
- For multi-step milestones, create a checklist with TodoWrite before starting

### Context Management

- **One chat ≈ one task**. Use `/clear` between different tasks
- Monitor context with `/context` command - don't wait until hitting 0%
- Use `/compact` strategically to preserve important context
- Delegate exploratory work to subagents to preserve main context

### Parallel Development with Git Worktrees

For working on multiple milestones simultaneously:

```bash
# Create isolated worktrees for parallel Claude sessions
git worktree add ../splot-m1.3-lines m1.3-line-rendering
git worktree add ../splot-m1.4-minmax m1.4-minmax-tree

# Each worktree gets its own Claude Code session
# Changes don't interfere with each other
```

**When to parallelize:**
- Independent milestones (e.g., M1.3 Line Rendering + M1.4 MinMax Tree)
- Writing code + writing tests (separate agents)
- Implementation + documentation

**When NOT to parallelize:**
- Tasks with dependencies (e.g., M2.2 depends on M1.3)
- Shared files that would cause merge conflicts

### Subagent Strategy

Use subagents to preserve main context:

| Task Type | Subagent? | Reason |
|-----------|-----------|--------|
| Code exploration | ✅ Yes | Keeps exploration out of main context |
| Code review | ✅ Yes | Independent verification |
| Research/web search | ✅ Yes | Large context, single result needed |
| Implementation | ❌ No | Needs full project context |
| Debugging | ❌ No | Iterative, needs history |

**Example subagent delegation:**
```
"Use a subagent to research WebGL2 line rendering techniques and summarize the best approach"
"Spawn a code-review subagent to verify the MinMaxTree implementation is correct"
```

### Testing Principles

**NEVER add workarounds in tests.** If a test reveals a bug, fix the bug in the library. Tests should exercise the library's public API as a user would. Workarounds in tests:
- Hide real bugs from users
- Create divergence between test code and real usage
- Make tests unreliable indicators of library quality

If a component doesn't work correctly, fix the component - don't hack the test to make it pass.

### Bug Fix Workflow

When a bug is detected, **always reproduce it with a failing test BEFORE fixing it**:

1. **Write a test that exposes the bug** . Does it FAIL? Is the test meaningful?
2. **Verify the test fails** - Run it and confirm it reproduces the issue
3. **Fix the bug** - Modify the library code
4. **Verify the test passes** - The same test must now PASS

This ensures:
- The bug is objectively demonstrated (not just assumed)
- The fix actually addresses the root cause
- The bug can never silently regress in the future

### Test-Driven Development

For this project, TDD is especially valuable:

1. **Write benchmark first** - Define performance target (e.g., 1M points < 20ms)
2. **Write failing test** - Test the interface before implementation
3. **Implement** - Let Claude write code to pass tests
4. **Verify behavior, not code** - Trust tests over code review

### Verification Strategy

| Component | Verification Method |
|-----------|-------------------|
| Rendering | Visual inspection (screenshot comparison) |
| Performance | Benchmark suite (automated) |
| Data structures | Unit tests |
| Interaction | Manual testing + integration tests |

### WASM Visual Testing with Puppeteer

Use Puppeteer for automated screenshot testing of WASM examples. This captures browser console errors and WebGL issues that wouldn't appear in command-line builds.

**Setup:**
```bash
npm install  # Puppeteer is a dev dependency
```

**Take a screenshot:**
```bash
# Start server in one terminal
cd build-wasm/examples && python3 -m http.server 8080

# Take screenshot in another terminal
node scripts/screenshot.js http://localhost:8080/02_triangle.html /tmp/screenshot.png
```

**What it captures:**
- Screenshot of the rendered page
- Browser console logs (errors, warnings, info)
- WebGL shader compilation errors
- JavaScript exceptions

**Common WASM issues detected this way:**
- `#version directive must occur on the first line` - GLES3 shaders can't have leading newlines
- `Failed to compile shader` - Check console for GLSL syntax errors
- Blank screen with correct background - Shader compiled but pipeline/binding issue

**Shader gotcha for GLES3/WebGL2:**
```cpp
// WRONG - has leading newline before #version
static const char* shader = R"(
#version 300 es
...
)";

// CORRECT - #version on first line
static const char* shader = R"(#version 300 es
...
)";
```

### Visual Regression Testing

Visual regression tests compare rendered output against reference images using SSIM (Structural Similarity Index). They live in `tests/visual/`.

**Directory Structure:**
```
tests/visual/
├── test_visual_*.cpp      # Test executables
├── CMakeLists.txt         # Build configuration
├── visual_regression_runner.cpp  # Test runner
└── ...

tests/data/visual/
├── config/                # Test configuration JSON files
│   └── *.json
└── reference/             # Reference images (committed to git)
    └── *.png
```

**Creating a New Visual Test:**

1. **Create the test file** (`tests/visual/test_visual_<name>.cpp`):
```cpp
// Follow existing tests as templates (test_visual_text.cpp, test_visual_axes.cpp)
// Key pattern:
void renderTestPattern(int canvas_width, int canvas_height) {
    // Set up PlotArea
    g_state.plot_area.setCanvasSize(canvas_width, canvas_height);
    g_state.plot_area.setMargins(...);

    g_state.line_renderer.beginBatch();

    // IMPORTANT: Call beginFrame before ANY text rendering
    g_state.text_renderer.beginFrame(canvas_width, canvas_height);

    // Render your components...

    g_state.line_renderer.draw(canvas_width, canvas_height);
    g_state.text_renderer.flush(canvas_width, canvas_height);
}
```

2. **Add to CMakeLists.txt**:
```cmake
add_visual_test(<name>)  # Creates test_visual_<name> target
```

3. **Create config JSON** (`tests/data/visual/config/<name>.json`):
```json
{
    "name": "<name>",
    "description": "What this test verifies",
    "executable": "test_visual_<name>",
    "output": "<name>.png",
    "reference": "<name>.png",
    "resolution": {
        "width": 1920,
        "height": 1080
    },
    "ssim_threshold": 0.99
}
```

4. **Generate reference image**:
```bash
./tests/visual/test_visual_<name> -o tests/data/visual/reference/<name>.png
```

5. **Run tests**:
```bash
./tests/visual/visual_regression_tests
```

**Critical TextRenderer Pattern:**

Always call `beginFrame()` before any text rendering:
```cpp
// WRONG - text will render at wrong positions or not at all
text_renderer.drawText(...);
text_renderer.flush(width, height);

// CORRECT - projection matrix must be set first
text_renderer.beginFrame(width, height);  // Sets up projection
text_renderer.drawText(...);              // Queue text
text_renderer.flush(width, height);       // Render to screen
```

**Resolution:** Use 1920x1080 for HD-quality reference images that catch subtle rendering issues.

**SSIM Thresholds:**
- `0.99` - Standard threshold, allows minor antialiasing differences
- `0.93` - Decimation quality test (compares decimated vs RAW ground truth)
- `1.0` - Exact match required (rarely used)

**Decimation Visual Test — Special Policy:**

The `test_visual_decimation` reference image is generated using `--raw` mode (renders ALL data points without decimation). This RAW rendering is the **ground truth**. The test then renders the same data with MinMax/M4 decimation and compares against it.

- **Reference must NEVER be regenerated** unless the test data or layout changes
- **SSIM decrease = decimation quality regression** — fix the algorithm, not the reference
- To regenerate (ONLY if test data/layout changes):
  ```bash
  ./tests/visual/test_visual_decimation --raw -o tests/data/visual/reference/decimation.png
  ```

### Built-in Commands

| Command | When to Use |
|---------|-------------|
| `/clear` | Between tasks, after completing a milestone |
| `/compact` | When context is filling up mid-task |
| `/context` | Check remaining context capacity |
| `TodoWrite` | Track multi-step tasks, don't lose items |

### Project Commands (in `.claude/commands/`)

| Command | Purpose |
|---------|---------|
| `/project:start-milestone M1.3` | Set up branch, create task checklist, verify prerequisites |
| `/project:complete-milestone M1.3` | Verify deliverables, run tests, prepare for commit |
| `/project:parallel-work M1.3 M1.4` | Create git worktrees for parallel Claude sessions |
| `/project:run-benchmarks` | Run benchmarks, compare against targets |
| `/project:explore-codebase "query"` | Delegate exploration to subagent (preserves context) |

### Session Naming

When resuming sessions, use descriptive names:
- `splot-m1.3-line-aa` (milestone + feature)
- `splot-debug-webgl-artifacts` (purpose)
- `splot-benchmark-optimization` (activity)

## Reference Code

The `datoviz-analysis/` directory contains a cloned copy of Datoviz for studying high-performance GPU visualization techniques. Key files:
- `src/alloc.c` - Slab allocator pattern
- `src/scene/dual.c` - CPU-GPU sync with dirty tracking
- `include/datoviz/scene/glsl/antialias.glsl` - Fragment shader AA
- `include/datoviz/scene/glsl/markers.glsl` - SDF marker shapes
