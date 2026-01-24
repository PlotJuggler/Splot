# Testing Guide

This document describes how to write and run tests in the Splot project. It covers unit tests (GTest) and visual regression tests (SSIM image comparison).

## Directory Structure

```
tests/
├── CMakeLists.txt                  # Unit test targets
├── sokol_impl_stub.cpp             # Sokol symbols for tests needing GPU types
├── test_*.cpp                      # Unit test files
│
├── visual/
│   ├── CMakeLists.txt              # Visual test targets (add_visual_test helper)
│   ├── test_visual_*.cpp           # Visual test executables
│   ├── visual_regression_runner.cpp
│   ├── image_compare.h/cpp         # SSIM comparison library
│   └── html_report.h/cpp           # HTML report with embedded images
│
└── data/
    └── visual/
        ├── config/                 # JSON configs per visual test
        │   └── <name>.json
        └── reference/              # Reference PNGs (committed to git)
            └── <name>.png
```

## Running Tests

```bash
# Build first
cd build
cmake --build . -j$(nproc)

# Run all tests (unit + visual)
ctest --output-on-failure

# Run a specific unit test
./tests/test_m4_decimation

# Run visual regression tests
./tests/visual/visual_regression_tests

# Visual tests with options
./tests/visual/visual_regression_tests --verbose
./tests/visual/visual_regression_tests --filter lines
./tests/visual/visual_regression_tests --update-baseline
```

---

## Unit Tests

### Framework

Google Test v1.14.0, fetched via CMake's `FetchContent`. Tests are auto-discovered with `gtest_discover_tests()`.

### Two Categories

**1. Simple tests** (no GPU dependencies):

These test pure logic — algorithms, value types, coordinate math. They link only against `splot` and `GTest::gtest_main`.

```cmake
# tests/CMakeLists.txt
add_executable(test_my_feature test_my_feature.cpp)
target_link_libraries(test_my_feature PRIVATE GTest::gtest_main splot)
gtest_discover_tests(test_my_feature)
```

Existing examples: `test_m4_decimation`, `test_scale_map`, `test_color`, `test_point`, `test_scale_engine`, `test_tick_label_formatter`, `test_plot_magnifier`, `test_plot_panner`.

**2. Sokol-linked tests** (reference GPU types without running GPU):

These test classes whose headers transitively include Sokol types (e.g., `PlotLegend`, `PlotMarker`, `PlotText`, `PlotExporter`, `Plot`, `PlotCurve`). They need `sokol_impl_stub.cpp` to satisfy linker symbols.

```cmake
# tests/CMakeLists.txt
add_executable(test_my_component test_my_component.cpp sokol_impl_stub.cpp)
target_link_libraries(test_my_component PRIVATE GTest::gtest_main splot ${SOKOL_PLATFORM_LIBS})
target_include_directories(test_my_component PRIVATE ${sokol_SOURCE_DIR})
gtest_discover_tests(test_my_component)
```

Existing examples: `test_plot_legend`, `test_plot_marker`, `test_plot_text`, `test_plot_exporter`, `test_plot`, `test_streaming_decimation`.

**How to choose:** If `#include`-ing your class's header pulls in any Sokol type (even transitively), you need the stub.

### Writing a Unit Test

```cpp
#include <gtest/gtest.h>
#include <splot/my_class.h>

using namespace splot;

// =============================================================================
// Section: Construction and Defaults
// =============================================================================

TEST(MyClass, DefaultConstruction) {
  MyClass obj;
  EXPECT_GT(obj.size(), 0);
}

// =============================================================================
// Section: Core Behavior
// =============================================================================

TEST(MyClass, ComputesCorrectResult) {
  // Arrange
  std::vector<float> input = { 1.0F, 2.0F, 3.0F };

  // Act
  auto result = MyClass::compute(input.data(), input.size());

  // Assert
  ASSERT_EQ(result.size(), 2U);
  EXPECT_FLOAT_EQ(result[0].value, 1.5F);
  EXPECT_NEAR(result[1].value, 2.5, 0.001);
}

// =============================================================================
// Section: Edge Cases
// =============================================================================

TEST(MyClass, HandlesEmptyInput) {
  auto result = MyClass::compute(nullptr, 0);
  EXPECT_TRUE(result.empty());
}
```

### Assertion Reference

| Assertion | Use Case |
|-----------|----------|
| `EXPECT_EQ(a, b)` | Integer/pointer equality |
| `EXPECT_FLOAT_EQ(a, b)` | Float equality (4 ULPs tolerance) |
| `EXPECT_NEAR(a, b, eps)` | Float with explicit tolerance |
| `EXPECT_TRUE(x)` / `EXPECT_FALSE(x)` | Boolean conditions |
| `EXPECT_LT`, `EXPECT_LE`, `EXPECT_GT`, `EXPECT_GE` | Ordered comparisons |
| `EXPECT_THROW(expr, ExType)` | Exception checking |
| `ASSERT_*` variants | Fatal — stops test on failure |

Use `EXPECT_*` by default. Use `ASSERT_*` only when subsequent assertions depend on the check (e.g., `ASSERT_EQ(vec.size(), 3U)` before accessing `vec[2]`).

### Conventions

- **File naming**: `test_<feature>.cpp` (matches the class/module being tested)
- **Test suite name**: PascalCase matching the class (`TEST(PlotArea, ...)`), or descriptive (`TEST(M4Decimation, ...)`)
- **Section comments**: Use `// ===...` banners to group related tests
- **Arrange-Act-Assert**: Follow the AAA pattern within each test
- **Document expectations**: Add comments showing expected calculations when the logic isn't obvious

---

## Visual Regression Tests

Visual tests render scenes offscreen, export PNGs, and compare against reference images using SSIM.

### Pipeline

```
JSON config → Runner discovers test
                ↓
           Executes test_visual_* binary (renders to PNG)
                ↓
           Loads reference PNG from tests/data/visual/reference/
                ↓
           Compares via SSIM (Structural Similarity Index)
                ↓
           Generates HTML report with pass/fail, scores, diff images
```

### Creating a New Visual Test

#### Step 1: Write the test executable

Create `tests/visual/test_visual_<name>.cpp`:

```cpp
// CLI11 before Sokol (avoids macro conflicts)
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#include <CLI11.hpp>
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include <cstdio>
#include <string>

#define SOKOL_IMPL
#define SOKOL_NO_ENTRY
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include "splot/color.h"
#include "splot/line_renderer.h"
#include "splot/plot_exporter.h"
#include "splot/renderer.h"
// ... other splot headers as needed

namespace {

struct TestState {
  splot::Renderer renderer;
  splot::LineRenderer line_renderer;
  splot::PlotExporter exporter;
  // Add other renderers/components as needed

  std::string output_path;
  int export_width = 1920;
  int export_height = 1080;
  int frame_count = 0;
  bool done = false;
};

TestState g_state;

void renderTestPattern(int canvas_width, int canvas_height) {
  g_state.line_renderer.beginBatch();

  // --- Render your test scene here ---
  // Use splot components to draw the pattern being tested

  g_state.line_renderer.draw(canvas_width, canvas_height);
}

void init() {
  sg_desc desc = {};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  g_state.renderer.init();
  g_state.line_renderer.init();
  g_state.exporter.setBackgroundColor(splot::Color::white());
}

void frame() {
  g_state.renderer.setClearColor(splot::Color::white());
  g_state.renderer.beginFrame();
  renderTestPattern(sapp_width(), sapp_height());
  g_state.renderer.endFrame();

  // Export after 2 frames (ensures rendering pipeline is flushed)
  ++g_state.frame_count;
  if (g_state.frame_count == 2 && !g_state.done) {
    g_state.done = true;

    bool success = g_state.exporter.exportPNG(
        g_state.output_path, g_state.export_width,
        g_state.export_height, renderTestPattern);

    if (success) {
      std::printf("Exported: %s\n", g_state.output_path.c_str());
    } else {
      std::fprintf(stderr, "Failed to export: %s\n", g_state.output_path.c_str());
    }

    sapp_quit();
  }
}

void cleanup() {
  g_state.line_renderer.shutdown();
  g_state.renderer.shutdown();
  sg_shutdown();
}

void event(const sapp_event* /*e*/) {}

}  // namespace

int main(int argc, char* argv[]) {
  CLI::App app{ "Visual test: <description>" };

  app.add_option("-o,--output", g_state.output_path, "Output PNG path")->required();
  app.add_option("-w,--width", g_state.export_width, "Export width")->default_val(1920);
  app.add_option("--height", g_state.export_height, "Export height")->default_val(1080);

  try {
    app.parse(argc, argv);
  } catch (const CLI::ParseError& e) {
    return app.exit(e);
  }

  sapp_desc desc = {};
  desc.init_cb = init;
  desc.frame_cb = frame;
  desc.cleanup_cb = cleanup;
  desc.event_cb = event;
  desc.width = 800;
  desc.height = 600;
  desc.window_title = "Visual Test: <Name>";
  desc.high_dpi = true;
  desc.logger.func = slog_func;

  sapp_run(&desc);
  return g_state.done ? 0 : 1;
}
```

#### Step 2: Register in CMakeLists.txt

Add one line to `tests/visual/CMakeLists.txt`:

```cmake
add_visual_test(<name>)
```

This creates a `test_visual_<name>` executable linked against `splot`, `splot_image_compare`, `nlohmann_json`, Sokol, CLI11, and platform libs.

#### Step 3: Create the config JSON

Create `tests/data/visual/config/<name>.json`:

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

#### Step 4: Generate the reference image

```bash
cd build
cmake --build . -j$(nproc)
./tests/visual/test_visual_<name> -o ../tests/data/visual/reference/<name>.png
```

Or use the runner's baseline mode:

```bash
./tests/visual/visual_regression_tests --update-baseline --filter <name>
```

#### Step 5: Commit the reference image

Reference images are committed to git. They form the ground truth for regression detection.

### TextRenderer in Visual Tests

When your visual test uses text rendering, you **must** call `beginFrame()` before any `drawText()` calls:

```cpp
void renderTestPattern(int canvas_width, int canvas_height) {
  g_state.line_renderer.beginBatch();

  // CRITICAL: Set up text projection before any text calls
  g_state.text_renderer.beginFrame(canvas_width, canvas_height);

  // Now text rendering works correctly
  g_state.text_renderer.drawText("Label", x, y, size, color);

  g_state.line_renderer.draw(canvas_width, canvas_height);
  g_state.text_renderer.flush(canvas_width, canvas_height);
}
```

Without `beginFrame()`, text renders at wrong positions or not at all.

### PlotArea in Visual Tests

Most visual tests use `PlotArea` to define the drawing region:

```cpp
void renderTestPattern(int canvas_width, int canvas_height) {
  g_state.plot_area.setCanvasSize(canvas_width, canvas_height);
  g_state.plot_area.setMargins(Margins{ 80, 40, 40, 60 });

  // Use plot_area for coordinate transforms and clipping
  // ...
}
```

### SSIM Thresholds

| Threshold | Use Case |
|-----------|----------|
| `0.99` | Standard — allows minor antialiasing/rounding differences across platforms |
| `0.93`–`0.95` | Decimation quality — compares algorithm output vs raw ground truth |
| `1.0` | Exact pixel match (rarely appropriate) |

Lower thresholds accommodate expected visual differences. If a test's SSIM drops below its threshold, it means a rendering regression occurred.

### Image Comparison Details

The `splot_image_compare` library (`image_compare.h`) provides:

- `Image::loadPNG(path)` — Load a reference image
- `compareImages(actual, reference, threshold)` — Hybrid comparison:
  1. Fast path: byte-for-byte pixel-perfect check
  2. If not identical: compute SSIM score
  3. Pass if `ssim >= threshold`
  4. Generate diff image (unchanged pixels dimmed, changed pixels in red)
- `calculateSSIM(img1, img2)` — Raw SSIM score (0.0 to 1.0)
- `generateDiffImage(actual, reference)` — Visual diff for debugging

### HTML Report

After running, the visual regression runner generates an HTML report containing:
- Pass/fail status per test
- SSIM score vs threshold
- Side-by-side comparison (reference / actual / diff)
- All images base64-encoded (single self-contained file)

### The Decimation Visual Test (Special Case)

The `test_visual_decimation` test compares **decimated rendering vs raw rendering**, not against a static reference. Its reference image is generated with `--raw` mode (all data points drawn without decimation).

Rules:
- **Never regenerate the reference** unless the test data or layout changes
- A drop in SSIM means the decimation algorithm regressed — fix the algorithm
- To regenerate (only if test data changes):
  ```bash
  ./tests/visual/test_visual_decimation --raw -o tests/data/visual/reference/decimation.png
  ```

---

## The Sokol Implementation Stub

`tests/sokol_impl_stub.cpp` provides Sokol GPU symbols without actually initializing graphics. It selects the correct backend per platform:

```cpp
#if defined(__linux__)
#define SOKOL_GLCORE
#elif defined(__APPLE__)
#define SOKOL_METAL
#elif defined(_WIN32)
#define SOKOL_D3D11
#endif

#define SOKOL_GFX_IMPL
#include "sokol_gfx.h"
```

On macOS, CMake compiles this as Objective-C++ (`OBJCXX`) for Metal compatibility.

**When to use it:** Any unit test whose includes transitively pull in Sokol types (e.g., tests for `PlotLegend`, `PlotCurve`, `PlotExporter`).

**When NOT needed:** Tests for pure-logic classes (`Color`, `ScaleMap`, `M4Decimation`, `Point2F`).

---

## Platform Notes

- Tests are **not built for Emscripten/WASM** (`if(SPLOT_BUILD_TESTS AND NOT EMSCRIPTEN)`)
- WASM verification uses Puppeteer screenshots instead (see CLAUDE.md)
- macOS tests use Objective-C++ for Metal backend compatibility
- Visual tests require a display server (X11/Wayland on Linux, or use `xvfb-run`)

---

## Checklist: Adding a New Test

### Unit Test

1. Create `tests/test_<feature>.cpp`
2. Add to `tests/CMakeLists.txt`:
   - Simple: link `GTest::gtest_main splot`
   - Sokol-dependent: also add `sokol_impl_stub.cpp`, `${SOKOL_PLATFORM_LIBS}`, sokol include dirs
3. Build and run: `ctest --output-on-failure -R test_<feature>`

### Visual Test

1. Create `tests/visual/test_visual_<name>.cpp` (follow template above)
2. Add `add_visual_test(<name>)` to `tests/visual/CMakeLists.txt`
3. Create `tests/data/visual/config/<name>.json` with resolution and SSIM threshold
4. Build, then generate reference: `./tests/visual/test_visual_<name> -o tests/data/visual/reference/<name>.png`
5. Commit the reference image
6. Verify: `./tests/visual/visual_regression_tests --filter <name>`
