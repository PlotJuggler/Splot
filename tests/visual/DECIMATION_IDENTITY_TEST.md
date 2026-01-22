# Decimation Identity Visual Test

This test verifies that M4 decimation produces **pixel-perfect identical** output to raw rendering.

## Problem

When toggling between sampling ON and sampling OFF, the rendered curve can shift by sub-pixel amounts. This test catches such regressions.

## Test Setup

- **10,000 data points** (enough to trigger decimation)
- **View range**: X[409000, 415500], Y[-2.5, 2.5] (matching the reported issue)
- **Resolution**: 1920x1080
- **Line width**: 1.0
- **Background**: #1a1a2e (dark theme)
- **Line color**: #4a9eff (blue)

## Running the Test

### Method 1: Automated Script (Linux with scrot)

```bash
cd build
./scripts/run_decimation_identity_test.sh
```

This script will:
1. Run the test in RAW mode and capture screenshot
2. Run the test in DECIMATION mode and capture screenshot
3. Compare the two using ImageMagick's `compare` tool
4. Report PASS (0 different pixels) or FAIL (N different pixels)

**Requirements:**
- `scrot` for screenshot capture: `sudo apt install scrot`
- ImageMagick for comparison: `sudo apt install imagemagick`

### Method 2: Manual Testing

1. **Generate reference (RAW):**
   ```bash
   cd build/tests/visual
   TEST_MODE=raw ./test_visual_decimation_identity
   ```
   - Take screenshot and save as `raw.png`
   - Close the window

2. **Generate decimation output:**
   ```bash
   TEST_MODE=decimation ./test_visual_decimation_identity
   ```
   - Take screenshot and save as `decimation.png`
   - Close the window

3. **Compare screenshots:**
   ```bash
   compare -metric AE raw.png decimation.png diff.png
   ```
   - If output is `0`: **TEST PASSED** ✓
   - If output is `> 0`: **TEST FAILED** ✗

4. **Visual inspection:**
   ```bash
   display raw.png decimation.png diff.png
   ```
   - `raw.png`: Reference (no decimation)
   - `decimation.png`: M4 decimated output
   - `diff.png`: Highlighted differences (should be solid black if identical)

## Expected Result

The comparison should output **exactly 0 different pixels**. Even a single pixel difference indicates a bug in the decimation algorithm.

## What This Test Catches

- Sub-pixel shifts when switching between raw and decimated rendering
- X-coordinate positioning errors (e.g., using pixel center vs actual data X)
- Y-coordinate calculation errors
- Line endpoint mismatches
- Any visual artifacts introduced by decimation

## Implementation Details

The test uses:
- Same rendering code path as the main application
- M4 decimation algorithm (4 values per pixel: first, min, max, last)
- No anti-aliasing differences (line width = 1.0)
- No margins (full canvas for pixel-perfect comparison)

## Current Status

**As of 2026-01-22:** The test currently **FAILS** - there is a sub-pixel shift between raw and decimated rendering. This is a known bug being fixed.

## Debugging Failed Tests

If the test fails, check:

1. **X positioning**: Are decimated lines using `xValues_[pixel_start_idx]` (actual data X) or `pixel_x_min + pixel_width * 0.5F` (pixel center)?

2. **Y positioning**: Are min/max/first/last Y values correctly transformed to pixel coordinates?

3. **Line connections**: Are connecting segments between pixel columns using the correct endpoints?

4. **Data range**: Is the visible range correctly computed?

5. **Pixel boundaries**: Are pixel bucket boundaries calculated consistently?

To debug visually:
```bash
# Overlay the difference image on the reference
composite diff.png raw.png -compose multiply overlay.png
display overlay.png
```
