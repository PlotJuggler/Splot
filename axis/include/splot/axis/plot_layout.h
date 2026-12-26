// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QRect>
#include <QSize>

#include "splot/axis/axis_metrics.h"
#include "splot/axis/scale_map.h"

namespace splot {

struct LayoutOptions {
  /// The canvas ends at the ends of the scales. Otherwise it extends a few pixels beyond them.
  bool align_canvas_to_scales = true;
  /// Keep, at both ends of the X axis, the room its widest label would take there, so that a
  /// scrolling plot does not resize its canvas whenever a label reaches an end.
  bool reserve_x_label_overhang = true;
  int canvas_frame = 1;  ///< Width of the frame inside the canvas rectangle.

  [[nodiscard]] bool operator==(const LayoutOptions& other) const {
    return align_canvas_to_scales == other.align_canvas_to_scales &&
           reserve_x_label_overhang == other.reserve_x_label_overhang &&
           canvas_frame == other.canvas_frame;
  }
};

struct PlotGeometry {
  QRect canvas;
  QRect x_axis;
  QRect y_axis;
  ScaleMap x_map;  ///< Relative to the top left corner of the canvas, as y_map.
  ScaleMap y_map;
  /// Where the ticks are, relative to the top left corner of x_axis: on the grid lines of x_map,
  /// except that ticks never share less than 10 pixels, whatever the canvas has.
  ScaleMap x_axis_map;
  ScaleMap y_axis_map;
};

/// Places the canvas, the bottom X axis and the left Y axis in a rectangle, where a QwtPlot 6.3
/// puts them.
///
/// The room at the ends of an axis depends on where its labels are, and their place on that room,
/// so the layout is repeated from the previous geometry until it settles: set what changed, call
/// settle(), read geometry().
///
/// Guaranteed after settle(): every option, rectangle and axis set before is in effect, and setting
/// the same ones again, followed by settle(), changes nothing. Not guaranteed: that two objects
/// with the same settings but another past agree. Some settings have more than one settled layout,
/// some pixels apart, and the earlier geometries pick one. In rare ones, mostly plots hardly larger
/// than their axes, a QwtPlot alternates between layouts without end; settle() stops at one of
/// them. A new object always gives the same result.
class PlotLayout {
public:
  PlotLayout();

  void setOptions(const LayoutOptions& options);

  /// `rect` is the plot without its contents margins.
  void setRect(const QRect& rect);

  /// Also adapts the room at the ends of the axes once to their current labels, as one
  /// QwtPlot::updateAxes() does. To follow a program that calls that several times per change, call
  /// this as often. The side of an axis is that of the argument, whatever its `side` says.
  void setAxes(const AxisMetrics& x, const AxisMetrics& y);

  /// Both axes are visible at first. A hidden one takes no room and keeps its rectangle; its map
  /// then spans the canvas.
  void setAxisVisible(AxisSide side, bool visible);

  /// One pass. Returns true when another one is needed. QwtPlot makes one pass per resize event,
  /// per replot() and per turn of the event loop, so it can show the passes in between.
  bool update();

  /// Repeats both until nothing moves, as repeated replot() calls on a QwtPlot do. `axis_updates`
  /// is how often such a replot() updates the axes: 1 in QwtPlot, 2 in PlotJuggler's. It can matter
  /// only where there is more than one settled layout.
  void settle(int axis_updates = 1);

  [[nodiscard]] PlotGeometry geometry() const;

private:
  struct BorderDist {
    int start = 0;  ///< Left or top.
    int end = 0;
  };

  struct Axis {
    AxisMetrics metrics;
    bool visible = true;
    QRect rect = QRect(0, 0, 100, 30);
    BorderDist border;
    BorderDist min_border;
    ScaleMap map;  ///< Relative to `rect`.
  };

  [[nodiscard]] static BorderDist borderHint(const Axis& axis);
  static void updateMap(Axis& axis);
  [[nodiscard]] static int thickness(const Axis& axis);
  void refreshBorder(Axis& axis);
  /// False when they are the ones it has.
  bool setMetrics(Axis& axis, AxisMetrics metrics);
  void setAxisRect(Axis& axis, const QRect& rect);
  void reserveLabelOverhang();

  LayoutOptions options_;
  QRect rect_;
  QRect canvas_;
  Axis x_;
  Axis y_;
  bool dirty_ = false;    ///< Another pass is needed.
  bool settled_ = false;  ///< Nothing has changed since settle().
};

}  // namespace splot
