# Splot Production Readiness Plan

**Date:** 2026-01-23
**Goal:** Make Splot production-ready with comprehensive testing, documentation, and API simplification

---

## Phase 1: Test Coverage Analysis

### Components WITH Tests (17/37 = 46%)

| Component | Test File | Coverage Notes |
|-----------|-----------|----------------|
| ✅ color | test_color.cpp | rgb8(), fromHex(), rgba8() |
| ✅ decimated_series | test_decimated_series.cpp | Basic functionality |
| ✅ m4_tree | test_m4_tree.cpp | M4 algorithm |
| ✅ minmax_tree | test_minmax_tree.cpp | Min-max decimation |
| ✅ plot_area | test_plot_area.cpp | Coordinate transforms |
| ✅ plot_exporter | test_plot_exporter.cpp | PNG/JPEG export |
| ✅ plot_legend | test_plot_legend.cpp | Legend rendering |
| ✅ plot_magnifier | test_plot_magnifier.cpp | Zoom interactions |
| ✅ plot_marker | test_plot_marker.cpp | Marker rendering |
| ✅ plot_panner | test_plot_panner.cpp | Pan interactions |
| ✅ plot_text | test_plot_text.cpp | Text rendering |
| ✅ point | test_point.cpp | Point2D/2F/2I operations |
| ✅ scale_engine | test_scale_engine.cpp | Tick generation |
| ✅ scale_map | test_scale_map.cpp | Coordinate mapping |
| ✅ tick_label_formatter | test_tick_label_formatter.cpp | Label formatting |
| ✅ Visual axes | test_visual_axes.cpp | Axis rendering |
| ✅ Visual curves | test_visual_curves.cpp | Curve styles |

### Components WITHOUT Tests (20/37 = 54%)

| Component | Priority | Risk Level | Notes |
|-----------|----------|------------|-------|
| ❌ curve_attributes | **HIGH** | MEDIUM | Used by PlotCurve, needs validation |
| ❌ curve_style | **HIGH** | MEDIUM | Critical for rendering |
| ❌ curve_tracker | MEDIUM | LOW | Interactive feature |
| ❌ dirty_range | **HIGH** | **HIGH** | Performance-critical, edge cases |
| ❌ input_events | MEDIUM | MEDIUM | User interactions |
| ❌ input_handler | MEDIUM | MEDIUM | Event handling |
| ❌ legend_item | LOW | LOW | Covered by plot_legend |
| ❌ line_renderer | **HIGH** | **HIGH** | Core rendering, batching limits |
| ❌ marker_renderer | **HIGH** | **HIGH** | Core rendering, index limits |
| ❌ plot_axis | **HIGH** | MEDIUM | Visual tests only |
| ❌ plot_curve | **CRITICAL** | **HIGH** | Main API, no unit tests! |
| ❌ plot_grid | MEDIUM | LOW | Visual tests only |
| ❌ plot_series_data | **HIGH** | MEDIUM | Data container |
| ❌ plot_zoomer | **HIGH** | MEDIUM | Rectangle zoom |
| ❌ range | MEDIUM | LOW | Simple struct |
| ❌ rect | MEDIUM | LOW | Simple struct |
| ❌ renderer | LOW | LOW | Integration layer |
| ❌ screenshot | LOW | LOW | Utility |
| ❌ sokol_adapter | LOW | LOW | Wrapper |
| ❌ streaming_buffer | **HIGH** | **HIGH** | Performance-critical |
| ❌ text_renderer | **HIGH** | MEDIUM | Core rendering |

---

## Phase 2: Critical Missing Tests (Priority Order)

### 1. PlotCurve Tests (CRITICAL - Main User API)

**File:** `tests/test_plot_curve.cpp`

**Test Categories:**
```cpp
// Data management
TEST(PlotCurveTest, SetDataBasic)
TEST(PlotCurveTest, SetDataEmpty)
TEST(PlotCurveTest, SetDataSinglePoint)
TEST(PlotCurveTest, SetDataNullPointer)
TEST(PlotCurveTest, ClearData)
TEST(PlotCurveTest, DataBounds)

// Styling
TEST(PlotCurveTest, DefaultColor)
TEST(PlotCurveTest, SetColor)
TEST(PlotCurveTest, SetLineWidth)
TEST(PlotCurveTest, SetLineWidthNegative)
TEST(PlotCurveTest, SetLineWidthZero)
TEST(PlotCurveTest, SetCurveStyle)
TEST(PlotCurveTest, SetMarkerStyle)

// Decimation
TEST(PlotCurveTest, DecimationEnabled)
TEST(PlotCurveTest, DecimationDisabled)
TEST(PlotCurveTest, DecimationThreshold)

// Visibility
TEST(PlotCurveTest, DefaultVisible)
TEST(PlotCurveTest, SetVisible)
TEST(PlotCurveTest, ToggleVisibility)
```

**Edge Cases:**
- Empty data arrays
- Single point
- Null pointers
- Very large datasets (10M+ points)
- NaN/Inf values
- Negative line widths

---

### 2. LineRenderer Tests (HIGH - Core Rendering)

**File:** `tests/test_line_renderer.cpp`

**Test Categories:**
```cpp
// Batching limits
TEST(LineRendererTest, MaxSegmentsLimit)  // 150,000
TEST(LineRendererTest, BatchOverflow)
TEST(LineRendererTest, MultipleDrawCalls)

// Segment rendering
TEST(LineRendererTest, AddSegmentBasic)
TEST(LineRendererTest, AddSegmentZeroLength)
TEST(LineRendererTest, AddSegmentNaN)
TEST(LineRendererTest, AddSegmentInvalidColor)

// Caps
TEST(LineRendererTest, LineCapNoCap)
TEST(LineRendererTest, LineCapRound)
TEST(LineRendererTest, LineCapSquare)
TEST(LineRendererTest, LineCapButt)

// Edge cases
TEST(LineRendererTest, EmptyBatch)
TEST(LineRendererTest, SingleSegment)
TEST(LineRendererTest, ExtremeCoordinates)  // -1e10 to 1e10
```

**Edge Cases:**
- Exceeding MAX_SEGMENTS (150K limit)
- Zero-length segments
- NaN/Inf coordinates
- Out-of-bounds NDC coordinates

---

### 3. MarkerRenderer Tests (HIGH - Core Rendering)

**File:** `tests/test_marker_renderer.cpp`

**Test Categories:**
```cpp
// Index buffer limits
TEST(MarkerRendererTest, MaxMarkersLimit)  // 16,384 with uint16
TEST(MarkerRendererTest, MarkerOverflow)
TEST(MarkerRendererTest, LargeMarkerBatch)

// Marker types
TEST(MarkerRendererTest, CircleMarker)
TEST(MarkerRendererTest, SquareMarker)
TEST(MarkerRendererTest, TriangleMarker)
TEST(MarkerRendererTest, DiamondMarker)
TEST(MarkerRendererTest, CrossMarker)
TEST(MarkerRendererTest, XMarker)

// Edge cases
TEST(MarkerRendererTest, ZeroSizeMarker)
TEST(MarkerRendererTest, NegativeSizeMarker)
TEST(MarkerRendererTest, ExtremelyLargeMarker)
TEST(MarkerRendererTest, MarkerAtNaN)
```

**Edge Cases:**
- Exceeding index buffer limit (16,384 markers)
- Zero/negative marker sizes
- Invalid marker types
- NaN positions

---

### 4. DirtyRange Tests (HIGH - Performance Critical)

**File:** `tests/test_dirty_range.cpp`

**Test Categories:**
```cpp
// Basic operations
TEST(DirtyRangeTest, DefaultClean)
TEST(DirtyRangeTest, MarkDirty)
TEST(DirtyRangeTest, MarkClean)
TEST(DirtyRangeTest, MarkDirtyRange)

// Range merging
TEST(DirtyRangeTest, MergeAdjacentRanges)
TEST(DirtyRangeTest, MergeOverlappingRanges)
TEST(DirtyRangeTest, MergeDisjointRanges)

// Edge cases
TEST(DirtyRangeTest, ZeroLengthRange)
TEST(DirtyRangeTest, SingleElementRange)
TEST(DirtyRangeTest, FullBufferDirty)
TEST(DirtyRangeTest, MultipleMarksDirty)
TEST(DirtyRangeTest, MarkCleanNonDirtyRange)
```

**Edge Cases:**
- Empty ranges
- Overlapping dirty regions
- Full buffer dirty
- Mark clean when already clean

---

### 5. StreamingBuffer Tests (HIGH - Performance Critical)

**File:** `tests/test_streaming_buffer.cpp`

**Test Categories:**
```cpp
// Growth strategy
TEST(StreamingBufferTest, GeometricGrowth)
TEST(StreamingBufferTest, InitialCapacity)
TEST(StreamingBufferTest, GrowthOnAppend)

// Append operations
TEST(StreamingBufferTest, AppendSingleElement)
TEST(StreamingBufferTest, AppendBatch)
TEST(StreamingBufferTest, AppendTriggeringReallocation)

// Dirty tracking
TEST(StreamingBufferTest, AppendMarksDirty)
TEST(StreamingBufferTest, PartialUploadDirty)
TEST(StreamingBufferTest, FullUpload)

// Edge cases
TEST(StreamingBufferTest, AppendEmptyBatch)
TEST(StreamingBufferTest, AppendExtremelyLarge)
TEST(StreamingBufferTest, MultipleReallocations)
```

**Edge Cases:**
- Geometric growth edge cases
- Large batch appends (> current capacity)
- Memory reallocation behavior

---

### 6. TextRenderer Tests (HIGH - Core Rendering)

**File:** `tests/test_text_renderer.cpp`

**Test Categories:**
```cpp
// Text rendering
TEST(TextRendererTest, DrawTextBasic)
TEST(TextRendererTest, DrawTextEmpty)
TEST(TextRendererTest, DrawTextUnicode)
TEST(TextRendererTest, DrawTextMultiline)

// Alignment
TEST(TextRendererTest, AlignmentLeft)
TEST(TextRendererTest, AlignmentCenter)
TEST(TextRendererTest, AlignmentRight)
TEST(TextRendererTest, BaselineTop)
TEST(TextRendererTest, BaselineMiddle)
TEST(TextRendererTest, BaselineBottom)

// Edge cases
TEST(TextRendererTest, TextAtNaN)
TEST(TextRendererTest, ExtremelyLongText)
TEST(TextRendererTest, ZeroSizeFont)
TEST(TextRendererTest, NegativePosition)
```

**Edge Cases:**
- Empty strings
- Very long strings (1000+ chars)
- Unicode characters
- Invalid alignments

---

### 7. Range and Rect Tests (MEDIUM - Data Structures)

**File:** `tests/test_range.cpp`
**File:** `tests/test_rect.cpp`

**Test Categories:**
```cpp
// Range
TEST(RangeTest, DefaultConstructor)
TEST(RangeTest, Span)
TEST(RangeTest, Center)
TEST(RangeTest, Contains)
TEST(RangeTest, Overlaps)
TEST(RangeTest, Intersection)
TEST(RangeTest, WithPadding)
TEST(RangeTest, InvalidRange)  // min > max

// Rect
TEST(RectTest, DefaultConstructor)
TEST(RectTest, FromCoords)
TEST(RectTest, Contains)
TEST(RectTest, Intersects)
TEST(RectTest, Intersected)
TEST(RectTest, NegativeDimensions)
TEST(RectTest, ZeroArea)
```

---

### 8. PlotZoomer Tests (HIGH - User Interaction)

**File:** `tests/test_plot_zoomer.cpp`

**Test Categories:**
```cpp
// Zoom operations
TEST(PlotZoomerTest, StartZoom)
TEST(PlotZoomerTest, UpdateZoom)
TEST(PlotZoomerTest, EndZoom)
TEST(PlotZoomerTest, CancelZoom)

// Zoom stack
TEST(PlotZoomerTest, ZoomIn)
TEST(PlotZoomerTest, ZoomOut)
TEST(PlotZoomerTest, ZoomHome)
TEST(PlotZoomerTest, MultipleZoomLevels)

// Edge cases
TEST(PlotZoomerTest, ZeroSizeRect)
TEST(PlotZoomerTest, NegativeRect)
TEST(PlotZoomerTest, ZoomOutBeyondBase)
```

---

## Phase 3: Corner Case Categories

### Data Edge Cases

**Category 1: Empty/Null Data**
- Empty arrays
- Null pointers
- Zero-length datasets

**Category 2: Single Elements**
- Single point curves
- Single tick mark
- Single character text

**Category 3: Extreme Values**
- Very large numbers (1e100)
- Very small numbers (1e-100)
- NaN and Inf
- Negative zeros

**Category 4: Large Datasets**
- 10M+ points
- 1M+ text labels
- Exceeding buffer limits

### Interaction Edge Cases

**Category 1: Rapid Events**
- Mouse move spam (1000 events/sec)
- Rapid zoom in/out
- Pan while zooming

**Category 2: Invalid Sequences**
- End without start
- Double start
- Cancel non-existent operation

**Category 3: Boundary Conditions**
- Zoom beyond data bounds
- Pan beyond limits
- Negative zoom factors

### Rendering Edge Cases

**Category 1: Coordinate Extremes**
- NDC out of bounds (-10 to 10)
- Pixel coordinates negative
- Data coordinates at limits

**Category 2: Buffer Limits**
- LineRenderer MAX_SEGMENTS
- MarkerRenderer index buffer
- Text renderer glyph cache

**Category 3: Visual Artifacts**
- Zero-width lines
- Invisible colors (alpha=0)
- Overlapping elements

---

## Phase 4: Documentation & Tutorials

### User Guide Structure

**File:** `docs/USER_GUIDE.md`

1. **Getting Started (5 minutes)**
   - Installation
   - First plot in 10 lines
   - Running examples

2. **Basic Concepts (10 minutes)**
   - Curves and data
   - Axes and ranges
   - Colors and styles

3. **Common Tasks (20 minutes)**
   - Multiple curves
   - Styling plots
   - Saving to file
   - Handling large datasets

4. **Interactive Features (15 minutes)**
   - Zoom and pan
   - Crosshair tracking
   - Legends

5. **Performance (10 minutes)**
   - Decimation explained
   - Streaming data
   - Best practices

### API Reference

**File:** `docs/API_REFERENCE.md`

- Class hierarchy
- Method documentation
- Code examples for each class
- Common patterns

### Tutorial Series

**File:** `docs/tutorials/01_basic_plot.md`
- Line plot in 10 lines
- Measure if API is simple enough

**File:** `docs/tutorials/02_multiple_curves.md`
- Adding multiple datasets
- Custom colors and styles

**File:** `docs/tutorials/03_large_datasets.md`
- 1M points with decimation
- Performance benchmarks

**File:** `docs/tutorials/04_real_time.md`
- Streaming data
- Animation loop

**File:** `docs/tutorials/05_qt_integration.md`
- Embedding in Qt applications
- Signal/slot integration

---

## Phase 5: API Simplification Implementation

Based on API_SIMPLIFICATION.md analysis:

### Milestone: High-Level Plot API

**Goal:** Reduce basic plot from 60 lines to 10 lines

**Tasks:**
1. Implement `splot::Plot` class
2. Implement `splot::PlotCurve` (high-level wrapper)
3. Update `QSplotWidget` to accept `Plot*`
4. Create simple examples
5. Benchmark for performance regression

**Success Criteria:**
- Basic plot in < 10 lines
- No performance regression
- All existing tests pass

---

## Phase 6: Stability Improvements

### Defensive Programming

**Add validation in all public APIs:**
```cpp
void PlotCurve::setData(const double* x, const double* y, size_t n) {
    if (!x || !y) {
        throw std::invalid_argument("Null data pointers");
    }
    if (n == 0) {
        clearData();
        return;
    }
    // ... rest of implementation
}
```

### Error Handling

**Current state:** Many functions assume valid input
**Target:** Validate all inputs, provide clear error messages

### Memory Safety

**Add RAII wrappers:**
- GPU buffer lifetime management
- Font resource cleanup
- Texture cleanup

---

## Success Metrics

### Test Coverage
- ✅ **Target:** 90%+ code coverage
- **Current:** ~50% (estimated)

### API Simplicity
- ✅ **Target:** Basic plot in < 10 lines
- **Current:** ~60 lines

### Documentation
- ✅ **Target:** Complete user guide + tutorials
- **Current:** Scattered README files

### Stability
- ✅ **Target:** 0 crashes in stress tests
- **Current:** Unknown

---

## Implementation Priority

### Week 1: Critical Tests
1. PlotCurve tests (CRITICAL)
2. LineRenderer tests (buffer limits)
3. MarkerRenderer tests (index limits)

### Week 2: Performance & Data
4. DirtyRange tests
5. StreamingBuffer tests
6. TextRenderer tests

### Week 3: User Guide
7. Write USER_GUIDE.md
8. Create tutorial series
9. Test tutorials with new users

### Week 4: API Simplification
10. Implement Plot class
11. Implement PlotCurve wrapper
12. Update examples

### Week 5: Polish
13. Remaining tests (Range, Rect, PlotZoomer)
14. API reference documentation
15. Stress testing

---

## Next Steps

**Immediate:**
1. Create test_plot_curve.cpp
2. Create test_line_renderer.cpp
3. Start USER_GUIDE.md

**This week:**
- Complete critical missing tests
- Write first tutorial
- Test if tutorial is simple enough

**Next week:**
- Implement Plot API
- More tutorials
- Stress testing
