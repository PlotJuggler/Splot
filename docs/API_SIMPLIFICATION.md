# Splot API Simplification Analysis

**Date:** 2026-01-23
**Goal:** Make Splot as easy to use as Qwt while maintaining its performance advantages

## Current State: API Complexity Comparison

### Qwt API (Simple, High-Level)

**Setup:**
```cpp
// 1. Create plot
QwtPlot plot;

// 2. Create and configure curve
QwtPlotCurve* curve = new QwtPlotCurve();
curve->setPen(QPen(QColor(51, 153, 230), 2.0));
curve->setRenderHint(QwtPlotItem::RenderAntialiased, true);
curve->attach(&plot);

// 3. Set data
curve->setSamples(x_data.data(), y_data.data(), size);

// 4. Display
plot.replot();
```

**Lines of code:** ~7
**Concepts user must understand:** Curves, colors, data arrays
**What user doesn't need to know:** Rendering pipeline, batching, coordinates

---

### Splot API (Complex, Low-Level)

**Setup:**
```cpp
// 1. Create widget
splot::QSplotWidget widget;

// 2. Configure plot area
widget.plotArea().setXRange(splot::RangeD(0.0, x_max));
widget.plotArea().setYRange(splot::RangeD(-2.0, 2.0));
widget.plotArea().setMargins(60, 20, 20, 40);

// 3. Create axes manually
auto left_axis = std::make_unique<splot::PlotAxis>(
    splot::AxisPosition::LEFT, &widget.plotArea().yScaleMap());
auto bottom_axis = std::make_unique<splot::PlotAxis>(
    splot::AxisPosition::BOTTOM, &widget.plotArea().xScaleMap());

// 4. Create grid manually
auto grid = std::make_unique<splot::PlotGrid>(
    &widget.plotArea().xScaleMap(), &widget.plotArea().yScaleMap());

// 5. Set up render callback
widget.setRenderCallback([&](splot::PlotArea& area,
                             splot::LineRenderer& lines,
                             splot::TextRenderer& text,
                             splot::MarkerRenderer& markers,
                             int width, int height) {
    area.setCanvasSize(width, height);

    // Render axes
    lines.beginBatch();
    left_axis->render(lines, text, area, width, height);
    bottom_axis->render(lines, text, area, width, height);
    lines.draw(width, height);

    // Apply scissor clipping
    sg_apply_scissor_rect(area.left(), area.top(),
                         area.width(), area.height(), true);

    // Render grid
    lines.beginBatch();
    grid->render(lines, area, width, height);
    lines.draw(width, height);

    // Render curve
    lines.beginBatch();
    for (size_t i = 0; i + 1 < x_data.size(); ++i) {
        auto px0 = static_cast<float>(area.dataToPixelX(x_data[i]));
        auto py0 = static_cast<float>(area.dataToPixelY(y_data[i]));
        auto px1 = static_cast<float>(area.dataToPixelX(x_data[i + 1]));
        auto py1 = static_cast<float>(area.dataToPixelY(y_data[i + 1]));

        float ndcX0 = (px0 / width) * 2.0f - 1.0f;
        float ndcY0 = 1.0f - (py0 / height) * 2.0f;
        float ndcX1 = (px1 / width) * 2.0f - 1.0f;
        float ndcY1 = 1.0f - (py1 / height) * 2.0f;

        lines.addSegment(ndcX0, ndcY0, ndcX1, ndcY1,
                        splot::Color::rgb8(51, 153, 230), 2.0f);
    }
    lines.draw(width, height);

    // Clear scissor
    sg_apply_scissor_rect(0, 0, width, height, true);

    // Flush text
    text.flush(width, height);
});

// 6. Display
widget.repaint();
```

**Lines of code:** ~60+
**Concepts user must understand:**
- Render callbacks
- Batching (beginBatch/draw/flush)
- NDC coordinates (-1 to 1)
- Scissor rectangles
- PlotArea vs Canvas coordinates
- Manual axis/grid instantiation
- ScaleMap references
- Coordinate transformations

---

## Problems Identified

### 1. **Too Many Concepts**
Users need to understand the GPU rendering pipeline to draw a simple line chart.

### 2. **No Default Behavior**
Everything is manual:
- Axes aren't created by default
- Grids aren't created by default
- No default margins or ranges

### 3. **Manual Render Pipeline**
Users must:
- Manage batching manually
- Apply scissor rects manually
- Transform coordinates manually
- Flush text manually

### 4. **Low-Level Coordinate Systems**
Users exposed to:
- Data coordinates
- Pixel coordinates
- NDC coordinates

### 5. **No Curve Abstraction**
No high-level "Curve" object - user manually renders segments.

### 6. **Verbose Data Updates**
Updating curve data requires re-rendering entire callback.

---

## Proposed Solution: High-Level API Layer

### Design Principles

1. **Sensible Defaults** - Plot should "just work" out of the box
2. **Progressive Disclosure** - Simple tasks simple, complex tasks possible
3. **Hide Implementation** - User shouldn't know about batching, NDC, etc.
4. **Familiar API** - Match Qwt/Matplotlib patterns where possible

### Proposed High-Level API

```cpp
#include <splot/plot.h>

// 1. Create plot (axes and grid created automatically)
splot::Plot plot;

// 2. Add curve
auto* curve = plot.addCurve();
curve->setData(x_data, y_data);
curve->setColor(splot::Color::rgb8(51, 153, 230));
curve->setLineWidth(2.0);
curve->setStyle(splot::CurveStyle::Lines);

// 3. Configure plot (optional)
plot.setTitle("My Plot");
plot.setXAxisLabel("Time (s)");
plot.setYAxisLabel("Value");
plot.setBackgroundColor(splot::Color::white());

// 4. Auto-scale or set range
plot.autoScale();  // or plot.setXRange(0, 10);

// 5. Display (for Qt)
splot::QSplotWidget widget(&plot);
widget.show();

// Updating data
curve->setData(new_x, new_y);
widget.update();  // triggers re-render automatically
```

**Lines of code:** ~10
**Concepts user must understand:** Curves, colors, data arrays (same as Qwt!)

---

## Implementation Plan

### Phase 1: splot::Plot High-Level Class

**File:** `include/splot/plot.h`

```cpp
class Plot {
public:
    // Curve management
    PlotCurve* addCurve(const std::string& name = "");
    void removeCurve(PlotCurve* curve);
    std::vector<PlotCurve*> curves() const;

    // Axis configuration
    void setXAxisLabel(const std::string& label);
    void setYAxisLabel(const std::string& label);
    void setXRange(double min, double max);
    void setYRange(double min, double max);
    void setXRange(RangeD range);
    void setYRange(RangeD range);
    void autoScale(double padding = 0.05);

    // Visual configuration
    void setTitle(const std::string& title);
    void setBackgroundColor(const Color& color);
    void setMargins(int left, int top, int right, int bottom);

    // Grid and axes
    void setGridVisible(bool visible);
    void setAxesVisible(bool visible);
    void setGridStyle(GridStyle style);  // Solid, Dashed, Dotted

    // Legend
    void setLegendVisible(bool visible);
    void setLegendPosition(LegendPosition pos);

    // Internal (used by QSplotWidget)
    void render(PlotArea& area, LineRenderer& lines,
                TextRenderer& text, MarkerRenderer& markers,
                int width, int height);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
```

### Phase 2: splot::PlotCurve High-Level Class

**File:** `include/splot/plot_curve.h`

```cpp
class PlotCurve {
public:
    // Data
    void setData(const std::vector<double>& x, const std::vector<double>& y);
    void setData(const double* x, const double* y, size_t n);
    void appendData(double x, double y);
    void appendData(const double* x, const double* y, size_t n);
    void clearData();

    // Appearance
    void setColor(const Color& color);
    void setLineWidth(float width);
    void setStyle(CurveStyle style);  // Lines, Dots, LinesAndDots, etc.
    void setMarkerStyle(MarkerType type);
    void setMarkerSize(float size);

    // Decimation
    void setDecimationEnabled(bool enabled);
    void setDecimationThreshold(size_t threshold);

    // Metadata
    void setName(const std::string& name);
    std::string name() const;
    void setVisible(bool visible);
    bool isVisible() const;

    // Data bounds
    RectF dataBounds() const;

private:
    friend class Plot;
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
```

### Phase 3: Simplified QSplotWidget

**File:** `include/splot/qsplot_widget.h`

```cpp
class QSplotWidget : public QWidget {
public:
    // New simplified constructor
    explicit QSplotWidget(Plot* plot, QWidget* parent = nullptr);

    // Legacy low-level API still available
    QSplotWidget(QWidget* parent = nullptr);  // Current API

    // Access to plot (if using high-level API)
    Plot* plot() const;
    void setPlot(Plot* plot);

    // Interaction
    void setZoomEnabled(bool enabled);
    void setPanEnabled(bool enabled);

    // ... rest of current API unchanged ...
};
```

### Phase 4: Matplotlib-Style Free Functions (Optional)

For quick prototyping:

```cpp
namespace splot::pyplot {
    void plot(const std::vector<double>& y);
    void plot(const std::vector<double>& x, const std::vector<double>& y);
    void xlabel(const std::string& label);
    void ylabel(const std::string& label);
    void title(const std::string& title);
    void grid(bool on = true);
    void show();  // Creates QSplotWidget and displays
}

// Usage:
#include <splot/pyplot.h>
splot::pyplot::plot(x_data, y_data);
splot::pyplot::xlabel("Time");
splot::pyplot::ylabel("Value");
splot::pyplot::show();
```

---

## Migration Strategy

### Backward Compatibility

- Keep current low-level API unchanged
- Add high-level API as optional layer on top
- Users can choose their level of control

### Examples Update

Create parallel examples:

- `examples/simple/01_basic_plot.cpp` - High-level API
- `examples/simple/02_multiple_curves.cpp` - High-level API
- `examples/simple/03_styling.cpp` - High-level API
- Keep existing examples as `examples/advanced/`

### Documentation

- **Getting Started** - Show high-level API first
- **Advanced Usage** - Show low-level API for power users
- **Migration Guide** - Qwt → Splot conversion

---

## Benefits

### For New Users
✅ Can create a plot in 10 lines instead of 60
✅ Don't need to understand GPU rendering
✅ Familiar API (similar to Qwt/Matplotlib)
✅ Sensible defaults that "just work"

### For Power Users
✅ Can still use low-level API for maximum control
✅ Can mix high-level and low-level as needed
✅ No performance penalty (high-level wraps low-level)

### For PlotJuggler Integration
✅ Much easier to port from Qwt
✅ Fewer lines of code to maintain
✅ Clearer, more readable code

---

## Next Steps

1. **Create `splot::Plot` class** with basic curve management
2. **Create `splot::PlotCurve` class** with data/style management
3. **Update `QSplotWidget`** to accept `Plot*` constructor
4. **Create simple examples** demonstrating ease of use
5. **Benchmark** to ensure no performance regression
6. **Document** the new high-level API

---

## Success Criteria

A new user should be able to:

1. Create a simple line plot in **< 10 lines of code**
2. Understand the API without reading GPU docs
3. Port a Qwt plot with **1:1 line count** or better
4. Get sensible defaults without configuration

**Target:** Match or beat Qwt's ease of use while keeping Splot's performance.
