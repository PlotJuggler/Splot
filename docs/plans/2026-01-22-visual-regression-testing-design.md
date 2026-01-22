# Visual Regression Testing Design

**Date:** 2026-01-22
**Milestone:** M5.6
**Status:** Approved

## Overview

Implement an automated visual regression testing system that compares rendered output against reference images to detect unintended visual changes.

## Design Decisions

| Decision | Choice | Rationale |
|----------|--------|-----------|
| Platform | Native only | Faster, deterministic, CI-friendly. Same Sokol backend as WASM. |
| Test structure | Dedicated test executables | Self-contained, reproducible state, tests specific edge cases |
| Configuration | JSON files | Flexibility to adjust parameters without recompiling |
| Comparison | Hybrid (pixel-diff + SSIM) | Fast exact match with tolerant fallback, visual diff for debugging |
| Test runner | C++ executable | No external dependencies, single binary, CTest integration |
| Reference images | Committed to repo | Simple workflow, ~2-3MB total acceptable |
| Baseline updates | `--update-baseline` flag | Easy workflow for intentional visual changes |

## Architecture

```
tests/
├── visual/
│   ├── visual_regression_runner.cpp  # Main test runner
│   ├── image_compare.h               # SSIM comparison
│   ├── image_compare.cpp
│   ├── html_report.h                 # Report generator
│   ├── html_report.cpp
│   ├── test_visual_lines.cpp         # Dedicated test executables
│   ├── test_visual_curves.cpp
│   ├── ...
│   └── CMakeLists.txt
└── data/
    └── visual/
        ├── config/
        │   ├── lines.json            # Test configuration
        │   ├── curves.json
        │   └── ...
        └── reference/
            ├── lines.png             # Reference images
            ├── curves.png
            └── ...
```

## Test Runner

### Command-Line Interface

```bash
# Run all visual tests
./visual_regression_tests

# Update baseline images after intentional changes
./visual_regression_tests --update-baseline

# Run specific test only
./visual_regression_tests --filter lines

# Custom output directory for report
./visual_regression_tests --output-dir /tmp/visual_report
```

### Exit Codes

| Code | Meaning |
|------|---------|
| 0 | All tests passed |
| 1 | One or more tests failed |
| 2 | Configuration or runtime error |

### CTest Integration

```cmake
add_test(NAME visual_regression
         COMMAND visual_regression_tests
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
```

## Image Comparison Algorithm

### Hybrid Approach

1. **Fast path:** Pixel-perfect comparison (byte-by-byte)
   - If match: PASS
   - If mismatch: Continue to SSIM

2. **SSIM calculation:** Structural Similarity Index
   - Score range: 0.0 (completely different) to 1.0 (identical)
   - Default threshold: 0.99 (configurable per test)
   - If SSIM >= threshold: PASS
   - If SSIM < threshold: FAIL

3. **Diff image generation:** For failures
   - Red pixels: Actual differs from reference
   - Green tint: Reference image
   - Output: `<test>_diff.png`

### SSIM Implementation

Simple grayscale SSIM (~50 lines C++):
- Convert both images to grayscale
- Compute mean, variance, covariance over sliding window
- SSIM = (2*μx*μy + C1)(2*σxy + C2) / (μx² + μy² + C1)(σx² + σy² + C2)

## JSON Configuration Format

```json
{
  "name": "lines",
  "description": "Line rendering with various widths and cap styles",
  "executable": "test_visual_lines",
  "output": "lines.png",
  "reference": "lines.png",
  "resolution": {
    "width": 800,
    "height": 600
  },
  "ssim_threshold": 0.99,
  "parameters": {
    "line_widths": [1, 2, 3, 5, 10],
    "cap_styles": ["none", "round", "square", "butt"],
    "colors": ["#FF0000", "#00FF00", "#0000FF"]
  }
}
```

## HTML Report

Single HTML file with embedded images (base64) for portability.

### Structure

```html
<!DOCTYPE html>
<html>
<head>
  <title>Visual Regression Report - 2026-01-22 14:30:00</title>
  <style>/* Embedded CSS */</style>
</head>
<body>
  <h1>Visual Regression Report</h1>
  <div class="summary">
    <span class="passed">7 passed</span>
    <span class="failed">1 failed</span>
  </div>

  <!-- Failed tests shown first -->
  <section class="test failed">
    <h2>test_visual_grid</h2>
    <div class="images">
      <div class="image-container">
        <h3>Reference</h3>
        <img src="data:image/png;base64,..." />
      </div>
      <div class="image-container">
        <h3>Actual</h3>
        <img src="data:image/png;base64,..." />
      </div>
      <div class="image-container">
        <h3>Diff</h3>
        <img src="data:image/png;base64,..." />
      </div>
    </div>
    <p>SSIM: 0.9234 (threshold: 0.99)</p>
  </section>

  <!-- Passed tests collapsed by default -->
  <details>
    <summary>Passed Tests (7)</summary>
    ...
  </details>
</body>
</html>
```

## Initial Test Suite

| Test | Feature | What it verifies |
|------|---------|------------------|
| `test_visual_lines` | Line rendering (M1.3) | Line widths 1-10px, all cap styles, colors, antialiasing |
| `test_visual_curves` | Curve styles (M2.2) | Lines, Dots, LinesAndDots, Steps, StepsInverted, Sticks |
| `test_visual_axes` | Axis system (M2.3) | Left/right/top/bottom axes, tick marks, labels |
| `test_visual_grid` | Grid lines (M2.4) | Solid, dashed, dotted; major/minor; colors |
| `test_visual_markers` | Markers (M4.2) | All 6 marker shapes, sizes, colors, HLine/VLine |
| `test_visual_legend` | Legend (M4.1) | Positions, multi-curve, visibility toggle state |
| `test_visual_text` | Text annotations (M4.2) | Alignments, baselines, backgrounds |
| `test_visual_decimation` | Min-Max decimation (M1.4) | Same visual at 1K vs 1M points |

## CI Integration

### GitHub Actions

```yaml
- name: Run visual regression tests
  run: |
    cd build
    ./tests/visual_regression_tests

- name: Upload visual report
  if: always()
  uses: actions/upload-artifact@v4
  with:
    name: visual-regression-report
    path: build/visual_report/
    retention-days: 14
```

## Implementation Tasks

1. **Infrastructure**
   - [ ] Create `tests/visual/` directory structure
   - [ ] Implement SSIM comparison in `image_compare.h/cpp`
   - [ ] Implement HTML report generator
   - [ ] Create `visual_regression_runner.cpp`
   - [ ] CMake integration with CTest

2. **Test Executables**
   - [ ] `test_visual_lines.cpp`
   - [ ] `test_visual_curves.cpp`
   - [ ] `test_visual_axes.cpp`
   - [ ] `test_visual_grid.cpp`
   - [ ] `test_visual_markers.cpp`
   - [ ] `test_visual_legend.cpp`
   - [ ] `test_visual_text.cpp`
   - [ ] `test_visual_decimation.cpp`

3. **Configuration & Data**
   - [ ] JSON configs for each test
   - [ ] Generate initial reference images
   - [ ] CI workflow updates

## Acceptance Criteria

- [ ] `ctest` runs visual tests alongside unit tests
- [ ] Pixel-perfect matches pass instantly
- [ ] SSIM fallback handles minor antialiasing differences
- [ ] HTML report generated with side-by-side comparison for failures
- [ ] `--update-baseline` regenerates reference images
- [ ] CI uploads report as artifact on every run
- [ ] All 8 initial tests have reference images committed
