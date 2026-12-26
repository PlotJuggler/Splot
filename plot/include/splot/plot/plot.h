// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QWidget>

#include <array>

#include "splot/axis/plot_layout.h"
#include "splot/axis/scale_div.h"
#include "splot/axis/scale_map.h"
#include "splot/axis/tick_label.h"
#include "splot/axis/time_scale_engine.h"
#include "splot/interaction/plot_view.h"
#include "splot/plot/axis_widget.h"

namespace splot {

/// A canvas with a bottom X and a left Y axis, placed inside the contents margins.
///
/// It draws no data: the canvas does, from what the owner gives it, division() and scaleMap().
///
/// replot() does four things, always in this order:
///  1. updateAxes(): the range set for Y becomes its division, and divisionChanged(Y_AXIS) follows
///     if it is another one; then the same for X. At the notification of Y, X still has the old
///     division.
///  2. The layout is settled, and axes and canvas have their final geometry.
///  3. beforeCanvasPaint().
///  4. The canvas drops what it has painted and schedules a paint event.
///
/// Not the class of the same name in "splot/plot.h" (the Sokol library): one program must not use
/// both.
class Plot : public QWidget, public PlotView {
  Q_OBJECT

public:
  explicit Plot(QWidget* parent = nullptr);
  /// Deletes the canvas, with the tools that are its children, while the view they use still
  /// exists.
  ~Plot() override;

  /// Takes effect in updateAxes() or replot(). v1 > v2 inverts the axis.
  void setRange(Axis axis, double v1, double v2) override;
  /// `step` is the distance of the major ticks; 0 lets the scale engine choose.
  void setRange(Axis axis, double v1, double v2, double step);

  /// Ticks on clock and calendar boundaries with timeTickLabel(), as its format says; SECONDS, the
  /// default, is a plain number axis. Replaces the labels of axisWidget(). Takes effect as
  /// setRange().
  void setTimeFormat(Axis axis, TimeLabelFormat format);

  /// The range and the ticks on display, without a pending range.
  [[nodiscard]] const ScaleDiv& division(Axis axis) const;

  /// From division() to pixels of the canvas.
  [[nodiscard]] ScaleMap scaleMap(Axis axis) const override;

  /// For the font, the labels and the title of the axis, and for event filters.
  [[nodiscard]] AxisWidget* axisWidget(Axis axis) const;

  /// Both are visible at first.
  void setAxisVisible(Axis axis, bool visible);

  /// LayoutOptions::canvas_frame is ignored: the frame is the left contents margin of the canvas.
  void setLayoutOptions(const LayoutOptions& options);

  /// A RasterCanvas at first. Owned by the plot: only setCanvas() may replace it.
  [[nodiscard]] QWidget* canvas() const override;

  /// Takes `canvas`, not null, and deletes the old one. If it has a slot "replot()", replot() calls
  /// that one; otherwise update().
  void setCanvas(QWidget* canvas);

  /// Off at first. When on, setRange() and setTimeFormat() replot.
  [[nodiscard]] bool autoReplot() const override;
  void setAutoReplot(bool on) override;

  /// Step 1 of replot() alone.
  void updateAxes();

  /// One pass of the layout, as after a resize; where that does not settle it, the event loop or
  /// the next replot() does the rest. The canvas is painted again if its maps changed.
  void updateLayout();

  void replot() override;

signals:
  void divisionChanged(splot::PlotView::Axis axis);

protected:
  /// Step 3 of replot(). Ranges set here wait for the next one.
  virtual void beforeCanvasPaint() {
  }

  bool event(QEvent* event) override;
  void resizeEvent(QResizeEvent* event) override;

private:
  struct AxisState {
    AxisWidget* widget = nullptr;
    TimeScaleEngine engine{ TimeLabelFormat::SECONDS };
    double v1 = 0.0;
    double v2 = 1.0;
    double step = 0.0;
    bool pending = true;  ///< The division is not that of the members above.
  };

  /// Hands the layout what can have changed since the last one.
  void prepareLayout();
  /// True when the maps of the canvas changed.
  bool applyLayout();
  void repaintCanvas();

  std::array<AxisState, 2> axes_;  ///< By PlotView::Axis.
  QWidget* canvas_ = nullptr;
  LayoutOptions options_;
  PlotLayout layout_;
  PlotGeometry geometry_;
  bool auto_replot_ = false;
};

}  // namespace splot
