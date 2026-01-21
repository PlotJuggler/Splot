# Min-Max Tree Decimation

This document describes the Min-Max decimation system implemented in Splot for efficiently rendering large time series datasets.

## Overview

When plotting millions of data points, rendering every point is wasteful because:
1. Most points overlap within a single pixel column
2. GPU bandwidth becomes a bottleneck
3. Frame rates drop below interactive levels

The solution is **decimation**: reducing the data to one min-max vertical line per pixel column. This preserves the visual appearance while dramatically reducing rendering work.

## Performance

Based on benchmarks with the M1.4 implementation:

| Metric | Measured | Target |
|--------|----------|--------|
| Query 10M points | 599μs | <1ms |
| getVerticalLines 1M pts | 517μs | <16ms |
| Streaming rate | 29M pts/sec | 100K pts/sec |
| Memory overhead | 2.5x | <2.5x |

Key insight from KDAB: A naive O(n) approach on 300K points took 2+ seconds. With Min-Max Tree, query time dropped to ~3ms.

## Data Structures

### MinMaxTree

An array-based segment tree for O(log n) range min-max queries.

```
Memory Layout (bottom-up segment tree):
Index:   [0]   [1]   [2]   [3]   ...   [N-1]   [N]   [N+1] ... [2N-1]
        unused root   L1    R1   ... internal leaf0 leaf1 ... leafN-1

Navigation: parent = i >> 1, left = i << 1, right = (i << 1) | 1
```

**Key Properties:**
- Leaves at indices `[N, 2N-1]` where N is capacity (power of 2)
- Internal nodes at `[1, N-1]`
- Index 0 unused (simplifies math)
- Each node stores `{float min, float max}`

**Operations:**

| Operation | Complexity | Description |
|-----------|------------|-------------|
| `query(left, right)` | O(log n) | Get min/max for range [left, right) |
| `append(y)` | O(log n) amortized | Add single value |
| `appendBatch(y[], count)` | O(k + log n) | Add multiple values |

### DecimatedSeries

Wrapper combining optional MinMaxTree with raw X,Y data for time series.

```cpp
class DecimatedSeries {
    std::vector<float> xValues_;  // Sorted X values (always stored)
    std::vector<float> yValues_;  // Y values (always stored)
    std::unique_ptr<MinMaxTree> yTree_;  // Min-max tree (optional, built on demand)
    bool decimationEnabled_ = false;
};
```

**By default, decimation is disabled** and only raw data is stored (8N bytes).
Call `setDecimationEnabled(true)` to build the Min-Max tree for O(log n) queries (adds 16N bytes).

**Key Methods:**

```cpp
// Control decimation mode
void setDecimationEnabled(bool enabled);  // Build or destroy the tree
bool isDecimationEnabled() const;     // Check current mode

// Get vertical lines for rendering
std::vector<VerticalLine> getVerticalLines(
    size_t pixelCount,  // Number of vertical lines to generate
    float xMin,         // Left edge of visible range
    float xMax          // Right edge of visible range
);

// Raw data access
float getX(size_t index) const;
float getY(size_t index) const;
```

Returns one `VerticalLine{x, y_min, y_max}` per pixel column in the visible range.

## Algorithm

### Query Algorithm (Bottom-Up)

```
QUERY(left, right):
    result = identity {+INF, -INF}
    l = left + N   // Convert to leaf index
    r = right + N

    while l < r:
        if l is right child:
            result = combine(result, nodes[l])
            l++
        if r is right child:
            r--
            result = combine(result, nodes[r])
        l >>= 1  // Move to parent
        r >>= 1

    return result
```

### Decimation Process

1. For each pixel column:
   - Calculate X range: `[xMin + pixel*pixelWidth, xMin + (pixel+1)*pixelWidth]`
   - Binary search to find data indices in this range
   - Query MinMaxTree for min/max in index range
   - Create VerticalLine with center X and min/max Y

2. Render vertical lines instead of individual points

## Usage

### Basic Usage (Without Decimation)

```cpp
#include <splot/decimated_series.h>

// Create series - decimation is OFF by default
splot::DecimatedSeries series;

// Load data
std::vector<float> x = {...};  // Time values
std::vector<float> y = {...};  // Data values
series.setData(x.data(), y.data(), x.size());

// Access raw data
for (size_t i = 0; i < series.size(); ++i) {
    float xi = series.getX(i);
    float yi = series.getY(i);
}

// Get vertical lines (uses linear scan per pixel - O(n) total)
auto lines = series.getVerticalLines(1000, series.xMin(), series.xMax());
```

### With Decimation (High Performance)

```cpp
splot::DecimatedSeries series;
series.setData(x.data(), y.data(), x.size());

// Enable decimation for O(log n) queries
series.setDecimationEnabled(true);

// Get decimated lines (uses tree queries - O(pixels * log n))
auto lines = series.getVerticalLines(1000, series.xMin(), series.xMax());

// Render lines
for (const auto& line : lines) {
    drawVerticalLine(line.x, line.y_min, line.y_max);
}

// Disable decimation to save memory when not needed
series.setDecimationEnabled(false);
```

### Streaming Data

```cpp
// Enable decimation before streaming for optimal query performance
series.setDecimationEnabled(true);

// Append single points (tree updated automatically)
series.append(newX, newY);

// Or batch append for better performance
series.appendBatch(xBatch.data(), yBatch.data(), batchSize);
```

### Querying Data Bounds

```cpp
float xMin = series.xMin();
float xMax = series.xMax();
// Uses tree query if enabled, otherwise linear scan
float yMin = series.yMin();
float yMax = series.yMax();
```

## Memory Analysis

For N data points:

### Decimation Disabled (Default)

| Component | Size | Notes |
|-----------|------|-------|
| xValues_ | 4N bytes | std::vector<float> |
| yValues_ | 4N bytes | std::vector<float> |
| **Total** | **8N bytes** | 1x (raw data only) |

For 1M points: ~8 MB

### Decimation Enabled

| Component | Size | Notes |
|-----------|------|-------|
| xValues_ | 4N bytes | std::vector<float> |
| yValues_ | 4N bytes | std::vector<float> |
| MinMaxTree | 16N bytes | 2N nodes × 8 bytes (min, max) |
| **Total** | **24N bytes** | 3x raw |
| **Overhead** | **+2x** | vs disabled mode |

For 1M points: ~24 MB

### When to Enable Decimation

| Scenario | Recommendation |
|----------|----------------|
| Few points (<10K) | Keep disabled - linear scan is fast enough |
| Many points (>100K) | Enable for interactive frame rates |
| Memory constrained | Keep disabled, accept slower queries |
| Streaming at high rate | Enable before streaming starts |

## Integration with LineRenderer

```cpp
// Setup (once, or when data changes significantly)
series.setDecimationEnabled(true);  // Enable for large datasets

// In frame callback
lineRenderer.beginBatch();

auto lines = series.getVerticalLines(canvas_width, visibleXMin, visibleXMax);

for (const auto& line : lines) {
    // Convert to normalized device coordinates
    float screen_x = mapToNDC(line.x);
    float screen_y_min = mapToNDC(line.y_min);
    float screen_y_max = mapToNDC(line.y_max);

    lineRenderer.addSegment(screen_x, screen_y_min, screen_x, screen_y_max,
                           color.r, color.g, color.b, 1.0f, lineWidth);
}

lineRenderer.draw(fbWidth, fbHeight);
```

## Example

See `examples/04_decimation.cpp` for a complete working example that:
- Generates 100K-10M points
- Demonstrates decimation vs raw rendering
- Shows real-time performance comparison
- Supports interactive controls (point count, toggle decimation)

## Benchmarks

Run `benchmarks/bench_minmax` to verify performance on your system:

```bash
cd build
./benchmarks/bench_minmax
```

Expected output shows PASS/FAIL for each performance target.

## References

- KDAB: "Efficient Time Series Visualization" - describes Min-Max approach
- Datoviz: High-performance GPU visualization (see `datoviz-analysis/`)
- Original segment tree algorithm: competitive programming resources
