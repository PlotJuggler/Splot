// SPDX-License-Identifier: Apache-2.0
#include "splot/interaction/zoomer.h"

#include <QCursor>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QWheelEvent>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <utility>

namespace splot {
namespace {

constexpr int MIN_SELECTION = 2;     // Pixels: less is a click.
constexpr int GROWN_SELECTION = 11;  // Pixels.
constexpr double MAX_ZOOM = 10e4;    // Zoom base / smallest view.
constexpr int AUTO_REPEAT_STEP = 5;  // Pixels per arrow key while it is held.
constexpr int TRACKER_MARGIN = 5;    // Pixels from the text to the cursor and to the canvas edges.
constexpr QPoint NOWHERE(-1, -1);

QRect selectionRect(const QPolygon& points) {
  return QRect(points.first(), points.last()).normalized();
}

/// Moves the mouse cursor, limited to the contents of the canvas.
void moveCursor(const QWidget* canvas, const QPoint& step) {
  const QRect area = canvas->contentsRect();
  const QPoint pos = canvas->mapFromGlobal(QCursor::pos()) + step;
  // Not std::clamp: the area may be empty.
  const QPoint bounded(std::min(std::max(pos.x(), area.left()), area.right()),
                       std::min(std::max(pos.y(), area.top()), area.bottom()));
  QCursor::setPos(canvas->mapToGlobal(bounded));
}

}  // namespace

class RubberBandOverlay : public QWidget {
public:
  explicit RubberBandOverlay(QWidget* canvas) : QWidget(canvas) {
    setObjectName(QStringLiteral("splotRubberBand"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    resize(canvas->size());
  }

  void setBand(const QRect& band, const QPen& pen) {
    const QRegion before = outline();
    band_ = band;
    pen_ = pen;
    // Only the outline: the canvas below is painted again wherever this widget is.
    update(before + outline());
  }

protected:
  void paintEvent(QPaintEvent* /*event*/) override {
    QPainter painter(this);
    painter.setClipRect(parentWidget()->contentsRect());
    painter.setPen(pen_);
    painter.drawRect(band_);
  }

private:
  [[nodiscard]] QRegion outline() const {
    const int margin = pen_.width() + 1;
    return QRegion(band_.adjusted(-margin, -margin, margin, margin)) -
           QRegion(band_.adjusted(margin, margin, -margin, -margin));
  }

  QRect band_;
  QPen pen_;
};

/// Asks the zoomer when it paints: the ranges below the cursor may have changed since the last
/// move.
class Zoomer::TrackerOverlay : public QWidget {
public:
  explicit TrackerOverlay(const Zoomer* zoomer) : QWidget(zoomer->canvas()), zoomer_(zoomer) {
    setObjectName(QStringLiteral("splotTracker"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
  }

  void refresh() {
    resize(parentWidget()->size());
    const QRect rect = zoomer_->trackerRect();
    update(painted_.united(rect));
    painted_ = rect;
  }

protected:
  void paintEvent(QPaintEvent* /*event*/) override {
    const QRect rect = zoomer_->trackerRect();
    painted_ = painted_.united(rect);
    QPainter painter(this);
    painter.setClipRect(rect.intersected(parentWidget()->contentsRect()));
    painter.setPen(zoomer_->tracker_pen_);
    painter.drawText(rect, Qt::AlignCenter, zoomer_->trackerText());
  }

private:
  const Zoomer* zoomer_;
  QRect painted_;
};

Zoomer::Zoomer(PlotView* view) : CanvasTool(view), stack_{ scaleRect() }, tracker_pos_(NOWHERE) {
  patterns_[MouseSelect1] = { Qt::LeftButton, Qt::NoModifier };
  patterns_[MouseSelect2] = { Qt::RightButton, Qt::NoModifier };
  patterns_[MouseSelect3] = { Qt::MiddleButton, Qt::NoModifier };
  patterns_[MouseSelect6] = { Qt::MiddleButton, Qt::ShiftModifier };
  acceptFocus();
}

Zoomer::~Zoomer() {
  delete overlay_;
  delete tracker_;
}

void Zoomer::setMousePattern(MousePatternCode code, Qt::MouseButton button,
                             Qt::KeyboardModifiers modifiers) {
  patterns_.at(code) = { button, modifiers };
}

void Zoomer::setRubberBand(RubberBand band) {
  rubber_band_ = band;
}

void Zoomer::setRubberBandPen(const QPen& pen) {
  if (pen != pen_) {
    pen_ = pen;
    updateRubberBand();
  }
}

void Zoomer::setTrackerEnabled(bool on) {
  tracker_enabled_ = on;
  updateTracker();
}

void Zoomer::setTrackerPen(const QPen& pen) {
  tracker_pen_ = pen;
  updateTracker();
}

void Zoomer::setZoomBase(bool do_replot) {
  if (do_replot) {
    view()->replot();
  }
  stack_ = { scaleRect() };
  index_ = 0;
}

QRectF Zoomer::zoomBase() const {
  return stack_.first();
}

void Zoomer::zoom(const QRectF& rect) {
  const QRectF target = rect.normalized();
  if (target == stack_[index_]) {
    return;
  }
  ++index_;
  stack_.resize(index_);
  stack_.append(target);
  rescale();
  emit zoomed(target);
}

void Zoomer::zoom(int offset) {
  const qsizetype target =
      offset == 0 ? 0 : std::clamp<qsizetype>(index_ + offset, 0, stack_.size() - 1);
  if (target == index_) {
    return;
  }
  index_ = target;
  const QRectF rect = stack_[index_];  // a slot may replace the stack
  rescale();
  emit zoomed(rect);
}

bool Zoomer::mouseMatch(MousePatternCode code, const QMouseEvent* event) const {
  const MousePattern& pattern = patterns_.at(code);
  return event->button() == pattern.button && event->modifiers() == pattern.modifiers;
}

QRectF Zoomer::scaleRect() const {
  const ScaleMap x = view()->scaleMap(PlotView::X_AXIS);
  const ScaleMap y = view()->scaleMap(PlotView::Y_AXIS);
  return QRectF(x.s1(), y.s1(), x.s2() - x.s1(), y.s2() - y.s1()).normalized();
}

QRectF Zoomer::invTransform(const QRect& rect) const {
  const ScaleMap x = view()->scaleMap(PlotView::X_AXIS);
  const ScaleMap y = view()->scaleMap(PlotView::Y_AXIS);
  const double x1 = x.invTransform(rect.left());
  const double y1 = y.invTransform(rect.top());
  return QRectF(x1, y1, x.invTransform(rect.right()) - x1, y.invTransform(rect.bottom()) - y1)
      .normalized();
}

QString Zoomer::trackerText() const {
  const double x = view()->scaleMap(PlotView::X_AXIS).invTransform(tracker_pos_.x());
  const double y = view()->scaleMap(PlotView::Y_AXIS).invTransform(tracker_pos_.y());
  return QString::number(x, 'f', 4) + QStringLiteral(", ") + QString::number(y, 'f', 4);
}

QRect Zoomer::trackerRect() const {
  if (!tracker_enabled_ || !active_ || tracker_pos_.x() < 0 || tracker_pos_.y() < 0) {
    return {};
  }
  const QSizeF text = QFontMetricsF(canvas()->font()).size(0, trackerText());
  const QSize size(int(std::ceil(text.width())), int(std::ceil(text.height())));
  // Outside the rubber band: on the far side of the cursor, seen from the first corner.
  const bool has_band = rubber_band_ != NoRubberBand;
  const bool left = has_band && tracker_pos_.x() < points_.first().x();
  const bool below = has_band && tracker_pos_.y() > points_.first().y();
  const int x = tracker_pos_.x() + (left ? -size.width() - TRACKER_MARGIN : TRACKER_MARGIN);
  const int y = tracker_pos_.y() + (below ? TRACKER_MARGIN : -size.height() - TRACKER_MARGIN);
  // In a canvas too small for the text, its beginning shows.
  const QRect area = canvas()->contentsRect().adjusted(TRACKER_MARGIN, TRACKER_MARGIN,
                                                       -TRACKER_MARGIN, -TRACKER_MARGIN);
  const QPoint corner(std::max(std::min(x, area.right() + 1 - size.width()), area.left()),
                      std::max(std::min(y, area.bottom() + 1 - size.height()), area.top()));
  return { corner, size };
}

bool Zoomer::accept(QPolygon& selection) const {
  if (selection.size() < 2) {
    return false;
  }
  QRect rect = selectionRect(selection);
  if (rect.width() < MIN_SELECTION && rect.height() < MIN_SELECTION) {
    return false;
  }
  const QPoint center = rect.center();
  rect.setSize(rect.size().expandedTo({ GROWN_SELECTION, GROWN_SELECTION }));
  rect.moveCenter(center);
  selection = QPolygon({ rect.topLeft(), rect.bottomRight() });
  return true;
}

QSizeF Zoomer::minZoomSize() const {
  return { zoomBase().width() / MAX_ZOOM, zoomBase().height() / MAX_ZOOM };
}

bool Zoomer::eventFilter(QObject* object, QEvent* event) {
  if (event->type() == QEvent::Resize && object == canvas()) {
    // The canvas also resizes during a drag, when new tick labels change the width of an axis: the
    // selection keeps its place in the plot.
    const auto* resize = static_cast<QResizeEvent*>(event);
    if (RubberBandOverlay* overlay = overlay_; overlay != nullptr) {
      overlay->resize(resize->size());
    }
    if (!resize->oldSize().isEmpty()) {
      const double x_ratio = double(resize->size().width()) / resize->oldSize().width();
      const double y_ratio = double(resize->size().height()) / resize->oldSize().height();
      for (QPoint& point : points_) {
        point = { qRound(point.x() * x_ratio), qRound(point.y() * y_ratio) };
      }
    }
    updateOverlays();
  } else if (event->type() == QEvent::Leave && object == canvas()) {
    tracker_pos_ = NOWHERE;
    updateTracker();
  }
  return CanvasTool::eventFilter(object, event);
}

void Zoomer::enabledChanged() {
  updateOverlays();
}

void Zoomer::widgetMousePressEvent(QMouseEvent* event) {
  if (!pressed_ && mouseMatch(MouseSelect1, event)) {
    press(event->position().toPoint());
  }
}

void Zoomer::widgetMouseMoveEvent(QMouseEvent* event) {
  moveTo(event->position().toPoint());
}

void Zoomer::widgetWheelEvent(QWheelEvent* event) {
  moveTo(event->position().toPoint());
}

void Zoomer::widgetMouseReleaseEvent(QMouseEvent* event) {
  if (mouseMatch(MouseSelect2, event)) {
    zoom(0);
  } else if (mouseMatch(MouseSelect3, event)) {
    zoom(-1);
  } else if (mouseMatch(MouseSelect6, event)) {
    zoom(+1);
  } else {
    release();
  }
}

void Zoomer::widgetKeyPressEvent(QKeyEvent* event) {
  if (event->modifiers() != Qt::NoModifier) {
    return;
  }
  const int step = event->isAutoRepeat() ? AUTO_REPEAT_STEP : 1;
  switch (event->key()) {
    case Qt::Key_Minus:
      if (!active_) {
        zoom(-1);
      }
      break;
    case Qt::Key_Plus:
      if (!active_) {
        zoom(+1);
      }
      break;
    case Qt::Key_Escape:
      if (!active_) {
        zoom(0);
      }
      pressed_ = false;
      finish(false);
      break;
    case Qt::Key_Return:
      if (pressed_) {
        release();
      } else {
        press(canvas()->mapFromGlobal(QCursor::pos()));
      }
      break;
    case Qt::Key_Left:
      moveCursor(canvas(), { -step, 0 });
      break;
    case Qt::Key_Right:
      moveCursor(canvas(), { step, 0 });
      break;
    case Qt::Key_Up:
      moveCursor(canvas(), { 0, -step });
      break;
    case Qt::Key_Down:
      moveCursor(canvas(), { 0, step });
      break;
    default:
      break;
  }
}

void Zoomer::press(const QPoint& pos) {
  pressed_ = true;
  const QSizeF min_size = minZoomSize();
  const QSizeF size = stack_[index_].size() * 0.9999;  // A view at the minimum, after rounding.
  if (min_size.isValid() && min_size.width() >= size.width() &&
      min_size.height() >= size.height()) {
    return;
  }
  active_ = true;
  points_ = QPolygon({ pos, pos });
  if (tracker_pos_.x() < 0 || tracker_pos_.y() < 0) {
    tracker_pos_ = pos;
  }
  canvas_tracking_ = canvas()->hasMouseTracking();
  canvas()->setMouseTracking(true);  // A selection started with Return has no button down.
  updateOverlays();
}

void Zoomer::moveTo(const QPoint& pos) {
  const QPoint tracked = canvas()->contentsRect().contains(pos) ? pos : NOWHERE;
  if (tracker_pos_ != tracked) {
    tracker_pos_ = tracked;
    updateTracker();
  }
  if (active_ && points_.last() != pos) {
    points_.last() = pos;
    updateRubberBand();
  }
}

void Zoomer::release() {
  if (pressed_) {
    pressed_ = false;
    finish(true);
  }
}

void Zoomer::finish(bool ok) {
  if (!active_) {
    return;
  }
  active_ = false;
  tracker_pos_ = NOWHERE;
  canvas()->setMouseTracking(canvas_tracking_);
  const bool accepted = ok && accept(points_);
  updateOverlays();
  if (!accepted || points_.size() < 2) {
    return;
  }
  QRectF rect = invTransform(selectionRect(points_));
  const QSizeF min_size = minZoomSize();
  // Grown about its centre.
  if (min_size.width() > rect.width()) {
    const double left = 0.5 * (rect.left() + rect.right() - min_size.width());
    rect.setLeft(left);
    rect.setRight(left + min_size.width());
  }
  if (min_size.height() > rect.height()) {
    const double top = 0.5 * (rect.top() + rect.bottom() - min_size.height());
    rect.setTop(top);
    rect.setBottom(top + min_size.height());
  }
  zoom(rect);
}

void Zoomer::rescale() {
  const QRectF rect = stack_[index_];
  if (rect == scaleRect()) {
    return;
  }
  const auto oriented = [](const ScaleMap& map, double low, double high) {
    return map.s1() <= map.s2() ? std::pair(low, high) : std::pair(high, low);
  };
  const auto [x1, x2] = oriented(view()->scaleMap(PlotView::X_AXIS), rect.left(), rect.right());
  const auto [y1, y2] = oriented(view()->scaleMap(PlotView::Y_AXIS), rect.top(), rect.bottom());
  setRanges(x1, x2, y1, y2);
}

void Zoomer::updateRubberBand() {
  const bool show = active_ && isEnabled() && canvas()->isVisible() &&
                    rubber_band_ == RectRubberBand && pen_.style() != Qt::NoPen;
  if (!show) {
    delete overlay_;
    return;
  }
  RubberBandOverlay* overlay = overlay_;
  if (overlay == nullptr) {
    overlay = new RubberBandOverlay(canvas());
    overlay->show();
    overlay_ = overlay;
  }
  overlay->setBand(selectionRect(points_), pen_);
}

void Zoomer::updateTracker() {
  const bool show = isEnabled() && canvas()->isVisible() && tracker_pen_.style() != Qt::NoPen &&
                    !trackerRect().isEmpty();
  if (!show) {
    delete tracker_;
    return;
  }
  TrackerOverlay* tracker = tracker_;
  if (tracker == nullptr) {
    tracker = new TrackerOverlay(this);
    tracker->show();
    tracker_ = tracker;
  }
  tracker->refresh();
}

void Zoomer::updateOverlays() {
  updateRubberBand();
  updateTracker();
}

}  // namespace splot
