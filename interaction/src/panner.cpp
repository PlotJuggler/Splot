// SPDX-License-Identifier: Apache-2.0
#include "splot/interaction/panner.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>
#include <QStyleOption>
#include <QWidget>

#include <utility>

namespace splot {

/// Covers the contents of the canvas, not its frame, which stays in place.
class PannerOverlay : public QWidget {
public:
  PannerOverlay(QWidget* canvas, QPixmap picture)
    : QWidget(canvas), picture_(std::move(picture)), contents_(canvas->contentsRect()) {
    setObjectName(QStringLiteral("splotPannerOverlay"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setGeometry(contents_);
  }

  void setOffset(const QPoint& offset) {
    offset_ = offset;
    update();
  }
  [[nodiscard]] QPoint offset() const {
    return offset_;
  }

protected:
  void paintEvent(QPaintEvent* /*event*/) override {
    QPainter painter(this);
    painter.translate(-contents_.topLeft());

    // The strip that the picture leaves free.
    QWidget* canvas = parentWidget();
    const QPalette::ColorRole role =
        canvas->autoFillBackground() ? canvas->backgroundRole() : QPalette::Window;
    painter.fillRect(contents_, canvas->palette().brush(role));
    if (canvas->testAttribute(Qt::WA_StyledBackground)) {
      QStyleOption option;
      option.initFrom(canvas);
      canvas->style()->drawPrimitive(QStyle::PE_Widget, &option, &painter, canvas);
    }

    painter.setClipRect(contents_.translated(offset_));
    painter.drawPixmap(offset_, picture_);
  }

private:
  QPixmap picture_;
  QRect contents_;
  QPoint offset_;
};

Panner::Panner(PlotView* view) : CanvasTool(view) {
}

Panner::~Panner() {
  delete overlay_;
}

void Panner::setMouseButton(Qt::MouseButton button, Qt::KeyboardModifiers modifiers) {
  button_ = button;
  modifiers_ = modifiers;
}

void Panner::getMouseButton(Qt::MouseButton& button, Qt::KeyboardModifiers& modifiers) const {
  button = button_;
  modifiers = modifiers_;
}

void Panner::moveCanvas(int dx, int dy) {
  if (dx == 0 && dy == 0) {
    return;
  }
  const auto moved = [](const ScaleMap& map, int shift) {
    return std::pair(map.invTransform(map.transform(map.s1()) - shift),
                     map.invTransform(map.transform(map.s2()) - shift));
  };
  const auto [x1, x2] = moved(view()->scaleMap(PlotView::X_AXIS), dx);
  const auto [y1, y2] = moved(view()->scaleMap(PlotView::Y_AXIS), dy);
  setRanges(x1, x2, y1, y2);
}

QPixmap Panner::grab() const {
  QWidget* widget = canvas();
  const qreal ratio = widget->devicePixelRatio();
  QPixmap picture((QSizeF(widget->size()) * ratio).toSize());
  picture.setDevicePixelRatio(ratio);
  picture.fill(Qt::transparent);
  // Without the children: a rubber band must not move with the picture.
  widget->render(&picture, QPoint(), QRegion(), QWidget::DrawWindowBackground);
  return picture;
}

bool Panner::eventFilter(QObject* object, QEvent* event) {
  const PannerOverlay* overlay = overlay_;
  if (event->type() == QEvent::Paint && object == canvas() && overlay != nullptr &&
      overlay->isVisible()) {
    return true;  // The canvas is covered: do not draw it for every step of the drag.
  }
  return CanvasTool::eventFilter(object, event);
}

void Panner::enabledChanged() {
  if (!isEnabled()) {
    delete overlay_;
  }
}

void Panner::widgetMousePressEvent(QMouseEvent* event) {
  if (event->button() != button_ || event->modifiers() != modifiers_) {
    return;
  }
  delete overlay_;
  start_ = event->position().toPoint();
  bounds_ = canvas()->rect();
  auto* overlay = new PannerOverlay(canvas(), grab());
  overlay->lower();  // Below a rubber band.
  overlay->show();
  overlay_ = overlay;
}

void Panner::widgetMouseMoveEvent(QMouseEvent* event) {
  PannerOverlay* overlay = overlay_;
  const QPoint pos = event->position().toPoint();
  if (overlay != nullptr && bounds_.contains(pos) && pos - start_ != overlay->offset()) {
    overlay->setOffset(pos - start_);
  }
}

void Panner::widgetMouseReleaseEvent(QMouseEvent* event) {
  // Any button ends the drag, also outside the canvas.
  const PannerOverlay* overlay = overlay_;
  const bool dragging = overlay != nullptr && overlay->isVisible();
  delete overlay;
  const QPoint offset = event->position().toPoint() - start_;
  if (dragging && !offset.isNull()) {
    moveCanvas(offset.x(), offset.y());
  }
}

void Panner::widgetKeyPressEvent(QKeyEvent* event) {
  if (event->key() == Qt::Key_Escape && event->modifiers() == Qt::NoModifier) {
    delete overlay_;
  }
}

}  // namespace splot
