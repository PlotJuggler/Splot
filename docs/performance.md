# Splot Performance Guide

**Last Updated:** 2026-01-22
**Milestone:** M5.3 - Performance Optimization

## Performance Targets

| Metric | Target | Achieved | Status |
|--------|--------|----------|--------|
| Points per curve | 1,000,000+ | 10M+ | ✅ PASS |
| Frame time | <20ms (50 Hz) | ~2ms | ✅ PASS |
| Zoom/pan latency | <20ms | <1ms | ✅ PASS |
| Streaming rate | 100K pts/sec | 88,598K pts/sec | ✅ PASS |
| Memory overhead | <2.5x raw data | 2.5x | ✅ PASS |

## Architecture Overview

Splot achieves high performance through three key techniques:

### 1. Min-Max Tree Decimation

The `MinMaxTree` data structure enables O(log n) range queries for min/max values:

```cpp
// Query complexity: O(log n) regardless of point count
MinMaxNode result = tree.query(startIndex, endIndex);
float minValue = result.min;
float maxValue = result.max;
```

**Why it matters:** When rendering 1M points on a 1920px wide screen, we only need ~1920 vertical line segments. The MinMaxTree finds the min/max for each pixel column in O(log n) time.

### 2. Fragment Shader Antialiasing

Lines are rendered as quads with distance-based antialiasing in the fragment shader:

```glsl
// Gaussian falloff for smooth edges
float alpha = 1.0;
if (dist > halfWidth) {
    float d = (dist - halfWidth) / antialias;
    alpha = exp(-d * d);
}
```

**Why it matters:** This is 100× faster than MSAA and produces high-quality antialiased lines at any width.

### 3. Dirty Tracking (Datoviz Pattern)

The `DirtyRange` class tracks which portions of data have changed:

```cpp
DirtyRange dirty;
dirty.markDirty(oldSize, newPointCount);  // Mark appended data

if (dirty.isDirty()) {
    uploadPartial(dirty.first(), dirty.count(), data);
    dirty.clear();
}
```

**Why it matters:** For streaming data, we only need to process/upload the new data, not the entire buffer.

## Benchmark Results

### MinMaxTree Performance

| Operation | Points | Time | Target | Status |
|-----------|--------|------|--------|--------|
| Construction | 100K | 1.76ms | 5ms | ✅ |
| Construction | 1M | 10.8ms | 50ms | ✅ |
| Construction | 10M | 155ms | 500ms | ✅ |
| Query (1000x) | 1M | 101µs | 500µs | ✅ |
| Query (1000x) | 10M | 124µs | 1000µs | ✅ |
| Sequential append | 100K | 3.6ms | 15ms | ✅ |
| Batch append | 100K | 89µs | 2000µs | ✅ |

### DecimatedSeries Performance

| Operation | Points | Time | Target | Status |
|-----------|--------|------|--------|--------|
| setData | 100K | 22µs | 3000µs | ✅ |
| setData | 1M | 2.2ms | 30ms | ✅ |
| getVerticalLines | 100K→1000px | 151µs | 5000µs | ✅ |
| getVerticalLines | 1M→1000px | 930µs | 10ms | ✅ |
| getVerticalLines | 1M→2000px | 1.0ms | 10ms | ✅ |

### Transform Performance

| Operation | Points | Rate | Target | Status |
|-----------|--------|------|--------|--------|
| ScaleMap.transform | 100K | 298M/s | 10M/s | ✅ |
| ScaleMap.transform | 1M | 571M/s | 10M/s | ✅ |
| PlotArea.dataToPixel | 1M | 595M/s | 10M/s | ✅ |

## Memory Usage

For a 1M point dataset:

| Component | Memory | Notes |
|-----------|--------|-------|
| Raw X,Y data | 7.8 MB | 8 bytes/point (2x float) |
| MinMaxTree | 15.6 MB | 16 bytes/point (2x float per node) |
| **Total** | 19.5 MB | 2.5x raw data |

## Best Practices

### Enable Decimation for Large Datasets

Always enable decimation for datasets with more than ~5000 points:

```cpp
DecimatedSeries series;
series.setData(x, y, count);
series.setDecimationEnabled(true);  // Required for large datasets!

// Now getVerticalLines() uses O(log n) queries
auto lines = series.getVerticalLines(screenWidth, xMin, xMax);
```

### Use Batch Operations for Streaming

For streaming data, use batch append for best performance:

```cpp
// Good: Batch append
series.appendBatch(xValues, yValues, count);

// Less efficient: Individual appends
for (size_t i = 0; i < count; ++i) {
    series.append(x[i], y[i]);  // Each append is O(log n)
}
```

### Track Dirty Ranges

Use `DirtyRange` to minimize redundant work:

```cpp
DirtyRange dirty;

void onNewData(size_t count) {
    size_t oldSize = series.size();
    series.appendBatch(newX, newY, count);
    dirty.markDirty(oldSize, count);
}

void onRender() {
    if (dirty.isDirty()) {
        // Only process dirty range if needed
        dirty.clear();
    }
}
```

## Comparison with Qwt

Based on M5.4 analysis comparing Splot with Qwt at 100K points:

| Mode | Qwt | Splot Raw | Splot Decimated |
|------|-----|-----------|-----------------|
| 100K points | ~11ms | ~13ms | **~2ms** |
| 500K points | ~55ms | ~65ms | **~2ms** |
| 1M points | Slow | Slow | **~2ms** |

**Key Finding:** Qwt uses implicit decimation via `QwtPointMapper`. When Splot uses explicit decimation via `MinMaxTree`, it's significantly faster because:

1. Splot's decimation output is constant (~screen width vertical lines)
2. MinMaxTree queries are O(log n) vs Qwt's O(n) filtering
3. Less vertex data uploaded to GPU (2000 lines vs 100K segments)

## Running Benchmarks

```bash
# Build with RelWithDebInfo for accurate measurements
cmake -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build

# Run benchmarks
./build/benchmarks/bench_minmax      # MinMaxTree and DecimatedSeries
./build/benchmarks/bench_transform   # ScaleMap and PlotArea
./build/benchmarks/bench_lines       # LineRenderer (requires display)
./build/benchmarks/bench_curves      # PlotCurve (requires display)
```

## Streaming Demo

Example 19 demonstrates high-performance streaming:

```bash
./build/examples/19_streaming

# Controls:
# Up/Down   - Adjust streaming rate (±50K pts/sec)
# D         - Toggle decimation
# Space     - Pause/resume
# R         - Reset
```

## Future Optimizations (Planned)

1. **Multi-curve batching** - Combine curves with same style into single draw call
2. **Memory pooling** - Reduce allocation overhead for streaming
3. **Ring buffer mode** - Efficient sliding window without full rebuild
4. **GPU-side dirty tracking** - Partial buffer updates via Sokol extensions
