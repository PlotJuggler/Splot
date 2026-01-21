# Interactive Plot Controls - M3.1/M3.2

This document describes the interactive controls implemented in Splot, covering the input abstraction layer, zoom functionality (M3.1), and pan functionality (M3.2).

## Architecture Overview

Splot's input system is designed to be **backend-agnostic**, working seamlessly with Sokol, Qt, and other UI frameworks.

### Component Hierarchy

```
┌─────────────────────────────────────────┐
│  Backend Events (Sokol, Qt, etc.)      │
└───────────────┬─────────────────────────┘
                │ Adapters convert to...
                ↓
┌─────────────────────────────────────────┐
│  splot::*Event (POD structs)            │
│  - ScrollEvent                          │
│  - MouseButtonEvent                     │
│  - MouseMoveEvent                       │
│  - KeyEvent                             │
└───────────────┬─────────────────────────┘
                │
                ↓
┌─────────────────────────────────────────┐
│  InputHandler (base class)              │
│  - onScroll()                           │
│  - onMouseButton()                      │
│  - onMouseMove()                        │
│  - onKey()                              │
└───────────────┬─────────────────────────┘
                │
                ↓
┌─────────────────────────────────────────┐
│  Concrete Handlers                      │
│  - PlotMagnifier (zoom)                 │
│  - PlotPanner (pan)                     │
│  - PlotZoomer (rect zoom) [future]      │
└─────────────────────────────────────────┘
```

## Core Components

### 1. Event Structures (`include/splot/input_events.h`)

Plain Old Data (POD) structures that represent input events in a backend-agnostic way:

```cpp
struct ScrollEvent {
  double x, y;           // Mouse position (pixels)
  double dx, dy;         // Scroll delta (dy > 0 = scroll up)
  uint64_t timestamp;    // Timestamp in milliseconds
};

struct MouseButtonEvent { /* ... */ };
struct MouseMoveEvent { /* ... */ };
struct KeyEvent { /* ... */ };
```

**Design rationale:**
- POD structs are trivially copyable (zero overhead)
- No virtuals or inheritance (simple and fast)
- Can be created from any backend without dependencies

### 2. InputHandler Base Class (`include/splot/input_handler.h`)

Abstract base class for all interaction handlers:

```cpp
class InputHandler {
public:
  virtual bool onScroll(const ScrollEvent& event);
  virtual bool onMouseButton(const MouseButtonEvent& event);
  virtual bool onMouseMove(const MouseMoveEvent& event);
  virtual bool onKey(const KeyEvent& event);
};
```

**Event propagation:**
- Return `true` to consume the event (stop propagation)
- Return `false` to allow other handlers to process it

### 3. Backend Adapters

#### Sokol Adapter (`include/splot/sokol_adapter.h`)

Converts `sapp_event*` to splot events:

```cpp
#include "splot/sokol_adapter.h"

// In your Sokol event callback:
case SAPP_EVENTTYPE_MOUSE_SCROLL: {
  splot::ScrollEvent evt = splot::adapters::fromSokol(e);
  magnifier.onScroll(evt);
  break;
}
```

#### Qt Adapter (`include/splot/qt_adapter.h`)

Converts `QWheelEvent*`, `QMouseEvent*`, etc. to splot events:

```cpp
#include "splot/qt_adapter.h"

void MyWidget::wheelEvent(QWheelEvent* event) {
  splot::ScrollEvent evt = splot::adapters::fromQt(event);
  magnifier_->onScroll(evt);
  event->accept();
}
```

## PlotMagnifier - Interactive Zoom

### Features

1. **Mouse Wheel Zoom** - Zoom in/out centered on cursor position
2. **Keyboard Zoom** - Layout-independent shortcuts
   - `Ctrl+Up Arrow` (zoom in), `Ctrl+Down Arrow` (zoom out) - works on all keyboard layouts
   - `Ctrl+Numpad+` / `Ctrl+Numpad-` - alternative for desktop keyboards with numpads
3. **Zoom Modes** - Both axes, X-axis only, Y-axis only
4. **Zoom Limits** - Prevent infinite zoom in/out

### Basic Usage

```cpp
#include "splot/plot_area.h"
#include "splot/plot_magnifier.h"
#include "splot/sokol_adapter.h"  // or qt_adapter.h

// Setup
splot::PlotArea plot_area;
plot_area.setCanvasSize(1280, 720);
plot_area.setXRange(0.0, 10.0);
plot_area.setYRange(-1.0, 1.0);

splot::PlotMagnifier magnifier(plot_area);

// In event handler:
case SAPP_EVENTTYPE_MOUSE_SCROLL: {
  splot::ScrollEvent evt = splot::adapters::fromSokol(e);
  magnifier.onScroll(evt);
  break;
}
```

### Configuration

```cpp
// Zoom factor (default: 0.1 = 10% per wheel notch)
magnifier.setZoomFactor(0.2);  // 20% zoom per notch

// Zoom modes
magnifier.setZoomMode(splot::ZoomMode::BOTH_AXES);  // Default
magnifier.setZoomMode(splot::ZoomMode::X_AXIS);     // X only
magnifier.setZoomMode(splot::ZoomMode::Y_AXIS);     // Y only

// Zoom limits
magnifier.setMinRange(0.001);   // Minimum data range
magnifier.setMaxRange(1e9);     // Maximum data range
```

### Zoom Algorithm

The zoom is **centered on the cursor position**. Here's how it works:

1. **Get cursor position in data coordinates**:
   ```cpp
   double center_x = plot_area.pixelToDataX(mouse_x);
   double center_y = plot_area.pixelToDataY(mouse_y);
   ```

2. **Calculate new range** (zoom in = 0.9×, zoom out = 1.1×):
   ```cpp
   double zoom_factor = (scroll_y > 0) ? 0.9 : 1.1;
   double new_range = old_range * zoom_factor;
   ```

3. **Keep cursor position fixed**:
   ```cpp
   // Cursor is at ratio = (center - min) / range
   double ratio = (center - old_min) / old_range;

   // New bounds keep cursor at same ratio
   double new_min = center - ratio * new_range;
   double new_max = new_min + new_range;
   ```

4. **Apply limits and update**:
   ```cpp
   new_range = clamp(new_range, min_range, max_range);
   plot_area.xScaleMap().setDataRange(new_min, new_max);
   ```

This ensures the point under the cursor stays fixed during zoom, which feels natural to users.

## Examples

### Example 09: Interactive Zoom (Sokol)

`examples/09_zoom.cpp` demonstrates PlotMagnifier with Sokol:

```bash
./examples/09_zoom
```

**Controls:**
- **Mouse wheel**: Zoom in/out centered on cursor
- **Ctrl+Up Arrow**: Zoom in at plot center (all keyboard layouts)
- **Ctrl+Down Arrow**: Zoom out at plot center (all keyboard layouts)
- **Ctrl+Numpad +/-**: Alternative zoom shortcuts
- **X**: Toggle X-axis only zoom
- **Y**: Toggle Y-axis only zoom
- **B**: Toggle both axes zoom
- **R**: Reset to auto-scale

### Qt Integration

`examples/qt/splot_widget.cpp` shows Qt integration:

```cpp
void SplotWidget::wheelEvent(QWheelEvent* event) {
  if (magnifier_) {
    splot::ScrollEvent evt = splot::adapters::fromQt(event);
    magnifier_->onScroll(evt);
    event->accept();
    update();  // Trigger repaint
  }
}
```

## Performance

From `benchmarks/bench_zoom.cpp`:

| Operation | Latency | Target | Status |
|-----------|---------|--------|--------|
| Mouse wheel zoom | 0.02 µs | < 20 ms | ✓ PASS |
| Zoom at random positions | 0.02 µs | < 20 ms | ✓ PASS |
| Zoom X-axis only | 0.02 µs | < 20 ms | ✓ PASS |
| Zoom Y-axis only | 0.01 µs | < 20 ms | ✓ PASS |
| Zoom with limits | 0.02 µs | < 20 ms | ✓ PASS |

**Result**: Zoom latency is ~0.02 microseconds, which is **1,000,000× faster** than the 20ms target for 50 Hz responsiveness.

## Testing

Unit tests in `tests/test_plot_magnifier.cpp` verify:

- ✓ Zoom centered on cursor position
- ✓ Zoom factor (in vs. out)
- ✓ Zoom modes (both axes, X only, Y only)
- ✓ Min/max range limits
- ✓ Keyboard shortcuts (Ctrl+Plus/Minus)
- ✓ Event consumption

Run tests:
```bash
./tests/test_plot_magnifier
```

All 12 tests pass.

## PlotPanner - Interactive Pan (M3.2)

### Features

1. **Mouse Drag Pan** - Click and drag to pan the view
2. **Configurable Buttons** - Middle mouse (default), left, right, or modifier+button
3. **Pan Modes** - Both axes, X-axis only, Y-axis only
4. **Pan Limits** - Optional bounds to prevent over-panning

### Basic Usage

```cpp
#include "splot/plot_area.h"
#include "splot/plot_panner.h"
#include "splot/sokol_adapter.h"

// Setup
splot::PlotArea plot_area;
plot_area.setCanvasSize(1280, 720);
plot_area.setXRange(0.0, 10.0);
plot_area.setYRange(-1.0, 1.0);

splot::PlotPanner panner(plot_area);

// In event handler:
case SAPP_EVENTTYPE_MOUSE_DOWN:
case SAPP_EVENTTYPE_MOUSE_UP: {
  splot::MouseButtonEvent btn_evt = splot::adapters::mouseButtonFromSokol(e);
  panner.onMouseButton(btn_evt);
  break;
}

case SAPP_EVENTTYPE_MOUSE_MOVE: {
  splot::MouseMoveEvent move_evt = splot::adapters::mouseMoveFromSokol(e);
  panner.onMouseMove(move_evt);
  break;
}
```

### Configuration

```cpp
// Pan button (default: MIDDLE)
panner.setPanButton(splot::PanButton::MIDDLE);  // Default
panner.setPanButton(splot::PanButton::LEFT);    // Left mouse
panner.setPanButton(splot::PanButton::RIGHT);   // Right mouse
panner.setPanButton(splot::PanButton::CTRL_LEFT);   // Ctrl+Left

// Pan modes
panner.setPanMode(splot::PanMode::BOTH_AXES);  // Default
panner.setPanMode(splot::PanMode::X_AXIS);     // X only
panner.setPanMode(splot::PanMode::Y_AXIS);     // Y only

// Pan limits (optional)
panner.setLimits(0.0, 100.0, -10.0, 10.0);  // x_min, x_max, y_min, y_max
panner.setLimitsEnabled(true);

// Check state
if (panner.isPanning()) { /* ... */ }
```

### Pan Algorithm

The pan converts pixel movement to data coordinate movement:

1. **Track drag start position** when button is pressed
2. **Calculate pixel delta** on each mouse move:
   ```cpp
   double dx_px = current_x - start_x;
   double dy_px = current_y - start_y;
   ```
3. **Convert to data delta**:
   ```cpp
   double data_per_pixel = (data_max - data_min) / (pixel_max - pixel_min);
   double dx_data = -dx_px * data_per_pixel;  // Negate: drag right = view left
   ```
4. **Update data range**:
   ```cpp
   x_scale_map.setDataRange(old_min + dx_data, old_max + dx_data);
   ```
5. **Apply limits** if enabled (clamp to bounds)

### Example 10: Pan & Zoom Combined

`examples/10_pan.cpp` demonstrates PlotPanner with PlotMagnifier:

```bash
./examples/10_pan
```

**Controls:**
- **Middle drag**: Pan the view
- **Mouse wheel**: Zoom in/out centered on cursor
- **L**: Toggle pan button (Middle vs Left)
- **P**: Toggle pan limits
- **X/Y/B**: Toggle zoom mode
- **R**: Reset to auto-scale

### Testing

Unit tests in `tests/test_plot_panner.cpp` verify:

- ✓ Pan right moves view left
- ✓ Pan down moves view (Y-axis change)
- ✓ Release stops pan
- ✓ Middle button default
- ✓ Configurable pan buttons
- ✓ Pan X-axis only
- ✓ Pan Y-axis only
- ✓ Pan limits prevent over-panning
- ✓ Event consumption
- ✓ Outside plot area check

Run tests:
```bash
./tests/test_plot_panner
```

All 15 tests pass.

## Future Enhancements (M3.3+)

- **PlotZoomer** - Rectangle zoom selection
- **PlotPicker** - Click to select data points
- **Touch gestures** - Pinch-to-zoom, two-finger pan
- **Inertial scrolling** - Momentum-based pan/zoom

## API Reference

### PlotMagnifier

```cpp
class PlotMagnifier : public InputHandler {
public:
  explicit PlotMagnifier(PlotArea& area);

  bool onScroll(const ScrollEvent& event) override;
  bool onKey(const KeyEvent& event) override;

  void setZoomFactor(double factor);
  void setZoomMode(ZoomMode mode);
  void setMinRange(double min_range);
  void setMaxRange(double max_range);
};
```

### ZoomMode

```cpp
enum class ZoomMode {
  BOTH_AXES,  // Zoom both X and Y (default)
  X_AXIS,     // Zoom X axis only
  Y_AXIS      // Zoom Y axis only
};
```

### PlotPanner

```cpp
class PlotPanner : public InputHandler {
public:
  explicit PlotPanner(PlotArea& area);

  bool onMouseButton(const MouseButtonEvent& event) override;
  bool onMouseMove(const MouseMoveEvent& event) override;

  bool isPanning() const;

  void setPanButton(PanButton button);
  void setPanMode(PanMode mode);
  void setLimits(double x_min, double x_max, double y_min, double y_max);
  void setLimitsEnabled(bool enabled);
  bool areLimitsEnabled() const;
};
```

### PanButton

```cpp
enum class PanButton {
  MIDDLE,     // Middle mouse button (default)
  LEFT,       // Left mouse button
  RIGHT,      // Right mouse button
  CTRL_LEFT,  // Ctrl + Left mouse button
  SHIFT_LEFT  // Shift + Left mouse button
};
```

### PanMode

```cpp
enum class PanMode {
  BOTH_AXES,  // Pan both X and Y (default)
  X_AXIS,     // Pan X axis only
  Y_AXIS      // Pan Y axis only
};
```

### Adapters

```cpp
namespace splot::adapters {
  // Sokol adapter
  ScrollEvent fromSokol(const sapp_event* e);
  MouseButtonEvent mouseButtonFromSokol(const sapp_event* e);
  MouseMoveEvent mouseMoveFromSokol(const sapp_event* e);
  KeyEvent keyFromSokol(const sapp_event* e);

  // Qt adapter
  ScrollEvent fromQt(const QWheelEvent* e);
  MouseButtonEvent mouseButtonFromQt(const QMouseEvent* e, bool pressed);
  MouseMoveEvent mouseMoveFromQt(const QMouseEvent* e);
  KeyEvent keyFromQt(const QKeyEvent* e, bool pressed);
}
```

## Design Philosophy

The input abstraction layer follows these principles:

1. **Backend-agnostic** - Works with Sokol, Qt, GLFW, SDL, etc.
2. **Zero-cost abstraction** - POD structs, inline conversions
3. **Composable** - Multiple handlers can process the same event
4. **Testable** - Handlers can be unit tested without GUI
5. **Reusable** - Write once, use in any backend

This enables Splot to:
- Work as a standalone library with Sokol
- Integrate into Qt applications (PlotJuggler)
- Support future backends (GLFW, SDL, web canvas, etc.)
