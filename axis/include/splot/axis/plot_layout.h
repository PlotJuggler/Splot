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
};

/// Places the canvas, the bottom X axis and the left Y axis in a rectangle, where a QwtPlot 6.3
/// puts them.
///
/// The room at the ends of an axis depends on where its labels are, and their place on that room,
/// so the layout is repeated from the previous geometry until it settles: set what changed, call
/// settle(), read geometry(). The result can depend by some pixels on the earlier geometries; use a
/// new object where that must not happen.
class PlotLayout {
public:
  PlotLayout();

  void setOptions(const LayoutOptions& options);

  /// `rect` is the plot without its contents margins.
  void setRect(const QRect& rect);

  void setAxes(const AxisMetrics& x, const AxisMetrics& y);

  /// One pass. Returns true when another one is needed. QwtPlot makes one pass per resize event,
  /// per replot() and per turn of the event loop, so it can show the passes in between.
  bool update();

  void settle();

  [[nodiscard]] PlotGeometry geometry() const;

private:
  struct BorderDist {
    int start = 0;  ///< Left or top.
    int end = 0;
  };

  struct Axis {
    AxisMetrics metrics;
    QRect rect = QRect(0, 0, 100, 30);
    BorderDist border;
    BorderDist min_border;
    ScaleMap map;  ///< Relative to `rect`.
  };

  [[nodiscard]] static BorderDist borderHint(const Axis& axis);
  static void updateMap(Axis& axis);
  void refreshBorder(Axis& axis);
  void setMetrics(Axis& axis, const AxisMetrics& metrics);
  void setAxisRect(Axis& axis, const QRect& rect);
  void reserveLabelOverhang();

  LayoutOptions options_;
  QRect rect_;
  QRect canvas_;
  Axis x_;
  Axis y_;
  bool dirty_ = false;
};

}  // namespace splot
