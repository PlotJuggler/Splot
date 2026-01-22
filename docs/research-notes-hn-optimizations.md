# Research Notes: HN Thread Optimization Analysis

**Thread:** https://news.ycombinator.com/item?id=46706528
**Date:** 2026-01-22

## Key Libraries Mentioned

| Library | Rendering | Large Data Approach |
|---------|-----------|---------------------|
| uPlot | Canvas 2D | M4 decimation (first/min/max/last per pixel) |
| d3fc | WebGL | SDF-based line rendering, no built-in decimation |
| Plotly | WebGL | Claims 10M+ points |
| Highcharts | SVG/Canvas | Performance limitations noted |

## Key Optimization Techniques Discovered

### 1. M4 Algorithm (uPlot) ⭐ IMPORTANT
**Source:** leeoniya (uPlot maintainer)
**Link:** https://github.com/leeoniya/uPlot/issues/1119

Per pixel column, store 4 values:
1. **First Y** - value entering the pixel column
2. **Min Y** - minimum value in the column
3. **Max Y** - maximum value in the column
4. **Last Y** - value exiting the pixel column

Then draw 4 connected line segments: first→min→max→last (or appropriate order based on data direction).

**Why better than min/max only:**
- Smooth connections between adjacent pixels
- Preserves entry/exit points for visual continuity
- No data loss - all extremes represented

**Splot comparison:** Currently stores only (x, y_min, y_max). Missing first/last.

### 2. On-the-fly Decimation (uPlot)
**File:** `/tmp/uplot-analysis/src/paths/linear.js`

```javascript
// Trigger decimation when points >= 4x pixels
const decimate = idx1 - idx0 >= xDim * 4;
```

uPlot does decimation during render, single O(n) pass through data.
Splot uses pre-built MinMaxTree with O(log n) queries.

**Trade-offs:**
- uPlot: Simpler, no extra memory, but O(n) per frame
- Splot: O(n) build once, O(log n) queries, but 2.5x memory

### 3. Adaptive Sampling (olau - original Flot maintainer)
> "You can sample adaptively by checking whether the next point makes a meaningfully visible difference measured in pixels compared to its neighbours."

Skip points that would render to same pixel as previous point.

### 4. Mip-mapping (olau)
Pre-compute multiple zoom levels to reduce data transfer when zoomed out.
Similar to image mipmaps - store decimated versions at different scales.

### 5. LTTB Algorithm Concerns (leeoniya)
**LTTB = Largest Triangle Three Buckets**

leeoniya warned: "sampling has a risk of eliminating important peaks"

LTTB selects "most visually significant" point per bucket, but can miss exact peaks/valleys. M4/min-max is safer for data integrity.

### 6. Columnar Data Layout (leeoniya)
> "data format...necessitates the allocation of millions of tiny arrays. i would suggest switching to a columnar data layout."

Splot already uses columnar layout (separate x[], y[] arrays). ✅

### 7. Idle CPU Usage (leeoniya)
> "when doing nothing / idle, there is significant cpu being used, while canvas-based solutions will use zero cpu when the chart is not actively being updated."

WebGL solutions may have continuous GPU activity. Canvas 2D only redraws when needed.

## d3fc WebGL Approach

**File:** `/tmp/d3fc-analysis/packages/d3fc-webgl/src/series/line.js`

Uses SDF (Signed Distance Function) for line rendering:
- Line segments rendered as quads (4 vertices per segment)
- Fragment shader uses SDF for antialiasing
- Similar to Splot's approach

No built-in decimation - relies on raw WebGL power.

## Splot vs. Competitors Summary

| Feature | Splot | uPlot | d3fc |
|---------|-------|-------|------|
| Rendering | Sokol (GL/WebGL/Metal) | Canvas 2D | WebGL |
| Decimation | MinMaxTree (min/max) | M4 (first/min/max/last) | None |
| Query complexity | O(log n) | O(n) per frame | O(n) |
| Memory overhead | 2.5x | 1x | 1x |
| Antialiasing | Fragment shader SDF | Canvas native | Fragment shader SDF |

## Potential Improvements for Splot

### High Priority
1. **Add M4 support** - Store first/last in addition to min/max
   - Better visual fidelity
   - Smoother pixel-to-pixel connections

### Medium Priority
2. **Adaptive point skipping** - Skip points that map to same pixel
   - Already implicit with MinMaxTree queries
   - Could optimize rendering loop

3. **Mip-mapping** - Pre-compute decimated versions at zoom levels
   - Trade memory for faster zoom transitions
   - Useful for very large datasets (10M+)

### Lower Priority
4. **On-the-fly decimation mode** - For memory-constrained scenarios
   - Alternative to MinMaxTree
   - Single pass, no extra memory

## Scatter Plot Optimizations (From Web Research)

### Density-Based Approaches
1. **Density-based opacity** (regl-scatterplot)
   - Dynamically adjust opacity based on point density and zoom level
   - `opacityBy: 'density'` setting
   - Helps with overplotting without decimation

2. **KDE (Kernel Density Estimation)**
   - Aggregate points into density heatmap
   - Color encodes density instead of individual points
   - Used when individual points aren't meaningful

3. **Quadtree LOD** (Deepscatter - billion points)
   - Load points on demand based on zoom level
   - WebGL shaders for rendering millions of points
   - Progressive loading from quadtree structure

### References
- [regl-scatterplot](https://github.com/flekschas/regl-scatterplot) - WebGL scatter with density
- [Deepscatter](https://benschmidt.org/gaia/gaia.html) - Billion-point visualization
- [D3FC WebGL](https://blog.scottlogic.com/2020/05/01/rendering-one-million-points-with-d3.html)

## Current Splot Issues Found

### 1. No Marker Decimation ⚠️ CRITICAL
**File:** `src/curve_styles.cpp:94-95`
```cpp
// TODO: Sample/decimate for very large datasets
// For now, render all points
```

DotsStyle and LinesAndDotsStyle render ALL markers without decimation.
For 100K+ point scatter plots, this is extremely slow.

### 2. Marker Batch Size Limit
**File:** `src/marker_renderer.cpp:592`
```cpp
static constexpr uint32_t MAX_MARKERS = 65536 / 4;  // 16384 markers per batch
```

Uses uint16_t indices, limiting to 16K markers per draw call.
Large scatter plots need multiple batches.

### 3. No M4 (first/min/max/last) Support
Current MinMaxTree only stores min/max, not first/last values.
This affects visual quality of decimated lines.

## Benchmark TODO
- [ ] Line-with-points style (line width 1, point width 2)
- [ ] Scatter plots with decimation vs without
- [ ] Compare M4 vs current min/max visual quality
- [ ] Measure marker rendering at 100K, 500K, 1M points

---

## Deep Dive: Plotly WebGL Implementation

**Research Date:** 2026-01-22

### Performance Limits and Practical Constraints

- **Theoretical maximum**: Plotly can represent up to ~1 million points with WebGL-enabled traces
- **Practical optimum**: 100,000-200,000 data points is the sweet spot (GPU-dependent)
- **WebGL context limits**: Browsers limit to 8-16 WebGL contexts per page
- **Beyond 10 million points**: Unusable without downsampling

### Decimation Approach: MinMaxLTTB Algorithm

Plotly delegates downsampling to **plotly-resampler** library.

**MinMaxLTTB Algorithm Details:**
- **Default output target**: 1,000 data points for display (regardless of input size)
- **Two-stage process**:
  1. **MinMax Preselection**: Divides data into buckets and extracts vertical extrema (min/max)
  2. **LTTB Application**: Applies Largest-Triangle-Three-Buckets to preserve visual shape

**Performance:**
- 10x faster than standard LTTB
- 30x faster with parallelization
- Maintains linear O(N) time complexity

### Rendering Framework: regl

Plotly uses **regl** (Functional WebGL) for line rendering:
- Efficient state tracking between draw calls
- Batch rendering of similar commands
- Command compilation optimization
- Uses **regl-gpu-lines** for production-quality screen-projected lines

### Key Architectural Difference from Splot

| Aspect | Plotly | Splot |
|--------|--------|-------|
| Decimation | External library (plotly-resampler) | Integrated MinMaxTree |
| Display target | ~1,000 points | ~screen_width vertical lines |
| Streaming | Resamples on each pan/zoom | O(log n) range queries |

**Implication**: Splot's integrated decimation may handle interactive streaming better for real-time 50 Hz data.

---

## Deep Dive: M4 vs Min-Max Visual Quality

**Research Date:** 2026-01-22

### M4 Technical Specification

M4 aggregation divides time series into equidistant buckets (1 bucket per pixel column) and extracts 4 points per bucket:

1. **First**: Initial point in time bucket (min(t), y_first)
2. **Min**: Minimum y-value (t_min, min(y))
3. **Max**: Maximum y-value (t_max, max(y))
4. **Last**: Final point in time bucket (max(t), y_last)

**Complexity**: O(n) to compute, same as min-max

### Why M4 Produces Better Visual Results

**1. False Pixels and Missing Pixels Problem**

Min-max aggregation has two visual artifacts:
- **Missing pixels (E1)**: Pixels that should be rendered are omitted
- **False pixels (E2)**: Pixels that shouldn't appear are incorrectly included

This occurs because line rasterization (Bresenham) requires temporal ordering.

**Example**: Data goes 100 → 50 → 100 within a single pixel column.
- Min-max selects only (50, 100) but loses sequence information
- Next column also has max=100
- Renderer might draw horizontal line between maxes - INCORRECT
- Actual data had volatility that's now hidden

**2. The Ordering Problem**

Min-max destroys temporal ordering:
- You don't know if max occurred before or after min
- Line drawing algorithms assume chronological order
- Creates interpolated lines that cross through data space incorrectly

**M4 solution**: first/last points preserve chronological sequence even after selecting extrema.

**3. Research Evidence**

From M4 paper (Jugel et al., 2014, VLDB):
- Min-max produces approximately **30 false pixels per visualization**
- RDP (Ramer-Douglas-Peucker) produces 39 false pixels
- PAA (Piecewise Aggregate Approximation) produces over 100 false pixels
- **M4 produces 0 false pixels** - error-free visualization

### Performance Trade-offs: 2 vs 4 Values Per Bucket

| Aspect | Min-Max (2 values) | M4 (4 values) |
|--------|-------------------|---------------|
| Storage | 0.1% of original | 0.2% of original |
| Visual accuracy | Has artifacts | Error-free |
| Implementation | Simpler | Slightly more complex |
| Query performance | O(log n) | O(log n) |

For 500-pixel chart with 1M data points:
- Original: 1,000,000 points
- Min-max: ~1,000 points (2 per pixel)
- M4: ~2,000 points (4 per pixel)
- **Trade-off**: 2x more points for error-free visualization

### ag-grid Implementation Evidence

- Reduces 100 data points to 18 drawing operations
- Achieves 60fps with 1+ million data points
- Pre-computes M4 at different zoom levels (mip-mapping)
- Visual output "nearly indistinguishable" from unoptimized

### Modern Evolution: OM3

OM3 (2023) improves on M4:
- Multi-level hierarchical coefficient tree
- Eliminates M4's minor redundancy
- Progressive visualization
- 1,000x faster than state-of-the-art on billion-record datasets

However, M4 remains the practical choice for most applications due to simpler implementation.

---

## Conclusions and Recommendations

### High-Priority Improvements for Splot

1. **M4 Support in MinMaxTree** (HIGH)
   - Extend MinMaxNode to store {first, min, max, last}
   - Eliminates false pixel artifacts
   - 2x storage cost but error-free visualization
   - Critical for professional data visualization

2. **Marker Decimation** (HIGH/CRITICAL)
   - Current: DotsStyle renders ALL points without decimation
   - Needed: Spatial decimation for scatter plots
   - Options: Grid-based binning, density-based opacity, quadtree LOD

3. **Mip-mapping for Zoom Levels** (MEDIUM)
   - Pre-compute M4 aggregations at multiple scales
   - Faster zoom transitions
   - ag-grid approach: halve buckets iteratively

### Lower Priority

4. **32-bit Indices for Markers** (LOW)
   - Current limit: 16K markers per batch
   - Change to uint32 for 1M+ markers per batch
   - Minor performance impact

5. **MinMaxLTTB Hybrid** (RESEARCH)
   - MinMax preselection + LTTB for scatter plots
   - 10-30x faster than pure LTTB
   - Better for non-time-series scatter data

### Sources

- [M4 VLDB Paper](http://www.vldb.org/pvldb/vol7/p797-jugel.pdf)
- [ag-grid M4 Blog](https://blog.ag-grid.com/optimizing-large-data-set-visualisations-with-the-m4-algorithm/)
- [Observable M4 Demo](https://observablehq.com/@uwdata/m4-scalable-time-series-visualization)
- [plotly-resampler GitHub](https://github.com/predict-idlab/plotly-resampler)
- [MinMaxLTTB Paper](https://ar5iv.labs.arxiv.org/html/2305.00332)
- [Plotly regl](https://github.com/plotly/regl)
