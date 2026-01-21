# M2.3 Axis System Design

**Date:** 2025-01-21
**Status:** Approved
**Milestone:** M2.3

## Overview

Implement an axis system for Splot with tick calculation, numeric labels, and rendering at four positions (left, right, top, bottom). Left and bottom axes enabled by default.

## Design Decisions

| Decision | Choice | Rationale |
|----------|--------|-----------|
| Text formatting | Abstract `TickLabelFormatter` base class | Allows future date/time or custom formatting |
| Tick calculation | "Nice numbers" algorithm | Industry standard, automatic human-friendly intervals |
| Customization | Minimal for M2.3 | Focus on correctness; styling deferred to post-M5.3 |
| Architecture | Separate `Axis` classes | Matches existing pattern (PlotCurve separate from PlotArea) |
| Text rendering | sokol_fontstash with embedded font | Works in WASM without file system |
| Default axes | Left + Bottom | Most common layout |
| Background | White | User preference for all examples |

## Component Architecture

```
┌─────────────────────────────────────────────────────┐
│                      Plot                           │
│  ┌──────────────────────────────────────────────┐  │
│  │                 PlotArea                      │  │
│  │   ┌─────────┐              ┌─────────┐       │  │
│  │   │ ScaleMap│ (X)          │ScaleMap │ (Y)   │  │
│  │   └────┬────┘              └────┬────┘       │  │
│  └────────┼────────────────────────┼────────────┘  │
│           │                        │               │
│     ┌─────▼─────┐            ┌─────▼─────┐        │
│     │   Axis    │ (bottom)   │   Axis    │ (left) │
│     │  ├─ScaleEngine         │  ├─ScaleEngine     │
│     │  ├─TickLabelFormatter  │  ├─TickLabelFormatter
│     │  └─render()            │  └─render()        │
│     └───────────┘            └───────────┘        │
└─────────────────────────────────────────────────────┘
```

## New Classes

### ScaleEngine

Calculates "nice" tick positions using Paul Heckbert's algorithm.

```cpp
class ScaleEngine {
public:
    struct TickResult {
        double majorInterval;
        double minorInterval;
        std::vector<double> majorTicks;
        std::vector<double> minorTicks;
    };

    TickResult calculate(double dataMin, double dataMax,
                         int targetMajorTicks = 5) const;
};
```

**Algorithm:**
1. Compute range = dataMax - dataMin
2. Find rough interval = range / targetMajorTicks
3. Round to nearest "nice" number (1, 2, 5 × 10^n)
4. Align first tick to multiple of interval
5. Generate tick positions within [dataMin, dataMax]

**Minor ticks:** Subdivide by 5 (for intervals 1, 5) or 4 (for interval 2).

### TickLabelFormatter

Abstract base for formatting tick values to text.

```cpp
class TickLabelFormatter {
public:
    virtual ~TickLabelFormatter() = default;
    virtual std::string format(double value) const = 0;
};

class NumericFormatter : public TickLabelFormatter {
public:
    std::string format(double value) const override;
};
```

**NumericFormatter rules:**
- Avoid trailing zeros: `1.50` → `1.5`
- Scientific notation when |value| < 0.001 or > 100000
- Consistent precision across all labels on same axis

### TextRenderer

Wrapper around sokol_fontstash for GPU text rendering.

```cpp
class TextRenderer {
public:
    void init();
    void shutdown();

    int loadFont(const char* name, const unsigned char* data, int size);

    void drawText(const char* text, float x, float y,
                  float fontSize, uint32_t color,
                  TextAlign align = TextAlign::Left);

    float textWidth(const char* text, float fontSize);

    void flush();
};
```

**Font strategy:** Embed a small default font (~50-100KB) as C array. No runtime file loading required.

### Axis

Combines engine + formatter, renders at one of four positions.

```cpp
enum class AxisPosition { Left, Right, Top, Bottom };

class Axis {
public:
    Axis(AxisPosition position, ScaleMap* scaleMap);

    void render(Renderer& renderer, const PlotArea& area);

    void setVisible(bool visible);
    bool isVisible() const;

    void setTickLabelFormatter(std::unique_ptr<TickLabelFormatter> fmt);

private:
    AxisPosition position_;
    ScaleMap* scaleMap_;
    ScaleEngine engine_;
    std::unique_ptr<TickLabelFormatter> formatter_;
    bool visible_ = true;
};
```

**Rendering logic:**
1. Get tick positions from ScaleEngine
2. Draw axis backbone line (along edge of plot area)
3. Draw major tick marks (perpendicular to axis)
4. Draw minor tick marks (shorter)
5. Draw tick labels (formatted values)

**Positioning:**
- Left: vertical at plotArea.left(), ticks extend left, labels left of ticks
- Bottom: horizontal at plotArea.bottom(), ticks extend down, labels below
- Right/Top: mirror of Left/Bottom

## Example: 07_axes.cpp

```cpp
#include <splot/splot.h>
#include <cmath>

splot::Renderer renderer;
splot::LineRenderer lineRenderer;
splot::PlotArea plotArea;
splot::Axis leftAxis(splot::AxisPosition::Left, &plotArea.yScaleMap());
splot::Axis bottomAxis(splot::AxisPosition::Bottom, &plotArea.xScaleMap());

void init() {
    renderer.init();
    lineRenderer.init();

    plotArea.setCanvasSize(800, 600);
    plotArea.setMargins(60, 40, 20, 20);  // left, bottom, right, top

    plotArea.xScaleMap().setDataRange(0.0, 10.0);
    plotArea.yScaleMap().setDataRange(-1.5, 1.5);
}

void frame() {
    renderer.beginFrame(800, 600);
    renderer.setClearColor(1.0f, 1.0f, 1.0f, 1.0f);  // white background

    leftAxis.render(renderer, plotArea);
    bottomAxis.render(renderer, plotArea);

    lineRenderer.beginBatch();
    for (int i = 0; i < 500; i++) {
        double x0 = i * 0.02, x1 = (i+1) * 0.02;
        double y0 = std::sin(x0), y1 = std::sin(x1);
        lineRenderer.addSegment(
            plotArea.dataToPixelX(x0), plotArea.dataToPixelY(y0),
            plotArea.dataToPixelX(x1), plotArea.dataToPixelY(y1),
            {1.0f, 0.5f, 0.0f, 1.0f}, 2.0f);
    }
    lineRenderer.draw(renderer, 800, 600);

    renderer.endFrame();
}
```

## Scope

**In scope (M2.3):**
- ScaleEngine with "nice numbers" algorithm
- NumericFormatter for tick labels
- TextRenderer with embedded font
- Axis class for 4 positions
- Major and minor tick marks
- Example 07_axes.cpp
- Unit tests for ScaleEngine
- WASM verification

**Deferred:**
- Date/time formatting (future TickLabelFormatter subclass)
- Axis titles
- Label rotation
- Styling options (colors, fonts, tick lengths)
- Grid lines (M2.4)

**Future milestone (post-M5.3):**
- Full axis customization API

## Files to Create/Modify

| File | Action |
|------|--------|
| `include/splot/scale_engine.h` | Create |
| `src/scale_engine.cpp` | Create |
| `include/splot/tick_label_formatter.h` | Create |
| `src/tick_label_formatter.cpp` | Create |
| `include/splot/text_renderer.h` | Create |
| `src/text_renderer.cpp` | Create |
| `include/splot/axis.h` | Create |
| `src/axis.cpp` | Create |
| `src/fonts/` | Create (embedded font data) |
| `examples/07_axes.cpp` | Create |
| `tests/test_scale_engine.cpp` | Create |
| `docs/axes.md` | Create |
| `CMakeLists.txt` | Update |
| `IMPLEMENTATION_PLAN.md` | Update status |
