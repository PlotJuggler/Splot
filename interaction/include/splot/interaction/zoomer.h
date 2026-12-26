// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QList>
#include <QPen>
#include <QPointer>
#include <QPolygon>
#include <QRectF>
#include <QSizeF>
#include <QString>

#include <array>

#include "splot/interaction/canvas_tool.h"

namespace splot {

class RubberBandOverlay;

/// Zooms into a rectangle drawn with the mouse, and keeps the visited rectangles in a stack whose
/// first entry is the zoom base.
///
/// Keys, without modifiers: minus and plus walk the stack, Escape goes to the base or abandons the
/// selection, Return starts and ends a selection at the cursor, and the arrows move the cursor.
///
/// Rectangles in plot coordinates are normalized: top() is the lower Y bound.
class Zoomer : public CanvasTool {
  Q_OBJECT

public:
  enum RubberBand { NoRubberBand, RectRubberBand };

  /// Named after Qwt's patterns; only the ones a zoomer reacts to.
  enum MousePatternCode {
    MouseSelect1,  ///< Press starts a selection. Left button.
    MouseSelect2,  ///< Release goes to the zoom base. Right button.
    MouseSelect3,  ///< Release goes one rectangle back. Middle button.
    MouseSelect6,  ///< Release goes one rectangle forward. Middle button with Shift.
    MousePatternCount
  };

  /// The current ranges become the zoom base.
  explicit Zoomer(PlotView* view);
  ~Zoomer() override;

  /// The modifiers must match exactly. Qt::NoButton switches a pattern off. The release of any
  /// button that matches none of the patterns 2, 3 and 6 ends the selection.
  void setMousePattern(MousePatternCode code, Qt::MouseButton button,
                       Qt::KeyboardModifiers modifiers = Qt::NoModifier);

  /// Takes effect the next time the selection changes.
  void setRubberBand(RubberBand band);
  void setRubberBandPen(const QPen& pen);

  /// The tracker is the cursor position in plot coordinates, "x, y", written next to the cursor in
  /// the font of the canvas while a selection is drawn. On by default.
  void setTrackerEnabled(bool on);
  [[nodiscard]] bool isTrackerEnabled() const {
    return tracker_enabled_;
  }
  /// The colour of the text; Qt::NoPen hides it.
  void setTrackerPen(const QPen& pen);

  /// Clears the stack; the current ranges become its base. `do_replot` replots before, for a view
  /// with pending ranges.
  void setZoomBase(bool do_replot = true);
  [[nodiscard]] QRectF zoomBase() const;

  [[nodiscard]] const QList<QRectF>& zoomStack() const {
    return stack_;
  }
  [[nodiscard]] qsizetype zoomRectIndex() const {
    return index_;
  }

  /// Drops the rectangles after the current one, pushes `rect` and shows it.
  virtual void zoom(const QRectF& rect);
  /// Moves by `offset` in the stack, limited to its ends; 0 goes to the base.
  void zoom(int offset);

signals:
  /// The view shows `rect` after zoom(); not emitted when nothing changed.
  void zoomed(const QRectF& rect);

protected:
  [[nodiscard]] bool mouseMatch(MousePatternCode code, const QMouseEvent* event) const;

  /// The current ranges of the view.
  [[nodiscard]] QRectF scaleRect() const;
  [[nodiscard]] QRectF invTransform(const QRect& rect) const;

  /// The text of the tracker, and its place in the canvas: empty while there is nothing to show.
  [[nodiscard]] QString trackerText() const;
  [[nodiscard]] QRect trackerRect() const;

  /// Checks a finished selection, whose first and last point are opposite corners, and may change
  /// it. The default rejects less than 2 x 2 pixels and grows the others to 11 x 11.
  virtual bool accept(QPolygon& selection) const;

  /// A smaller selection is grown to it, and a view this small starts no selection. Default: the
  /// zoom base / 1e5.
  [[nodiscard]] virtual QSizeF minZoomSize() const;

  bool eventFilter(QObject* object, QEvent* event) override;
  void enabledChanged() override;
  void widgetMousePressEvent(QMouseEvent* event) override;
  void widgetMouseMoveEvent(QMouseEvent* event) override;
  void widgetMouseReleaseEvent(QMouseEvent* event) override;
  void widgetWheelEvent(QWheelEvent* event) override;
  void widgetKeyPressEvent(QKeyEvent* event) override;

private:
  class TrackerOverlay;

  struct MousePattern {
    Qt::MouseButton button = Qt::NoButton;
    Qt::KeyboardModifiers modifiers;
  };

  void press(const QPoint& pos);
  void moveTo(const QPoint& pos);
  void release();
  void finish(bool ok);
  void rescale();
  void updateRubberBand();
  void updateTracker();
  void updateOverlays();

  std::array<MousePattern, MousePatternCount> patterns_;
  RubberBand rubber_band_ = RectRubberBand;
  QPen pen_;
  QList<QRectF> stack_;
  qsizetype index_ = 0;

  bool pressed_ = false;  ///< Between press and release, also when the press started no selection.
  bool active_ = false;   ///< A selection is being drawn.
  QPolygon points_;       ///< Its first and its current corner.
  bool canvas_tracking_ = false;  ///< Mouse tracking of the canvas before the selection.
  QPointer<RubberBandOverlay> overlay_;

  bool tracker_enabled_ = true;
  QPen tracker_pen_;
  QPoint tracker_pos_;  ///< In the canvas; negative while the cursor is outside or unknown.
  QPointer<TrackerOverlay> tracker_;
};

}  // namespace splot
