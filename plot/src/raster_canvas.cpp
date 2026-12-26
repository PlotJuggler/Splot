// SPDX-License-Identifier: Apache-2.0
#include "splot/plot/raster_canvas.h"

#include <QEvent>
#include <QPainter>
#include <QPalette>

#include <utility>

#include "splot/painter/scene_painter.h"

namespace splot {

RasterCanvas::RasterCanvas(QWidget* parent) : QWidget(parent) {
  setAttribute(Qt::WA_OpaquePaintEvent);
  setFrameVisible(true);
}

void RasterCanvas::setSceneSource(std::function<Scene()> source) {
  source_ = std::move(source);
  replot();
}

void RasterCanvas::setFrameVisible(bool on) {
  const int width = on ? 1 : 0;
  setContentsMargins(width, width, width, width);
  replot();
}

void RasterCanvas::replot() {
  image_ = QPixmap();
  update();
}

void RasterCanvas::changeEvent(QEvent* event) {
  if (event->type() == QEvent::PaletteChange) {
    replot();
  }
  QWidget::changeEvent(event);
}

void RasterCanvas::paintEvent(QPaintEvent* /*event*/) {
  if (image_.size() != size() * devicePixelRatio()) {
    paintImage();
  }
  QPainter(this).drawPixmap(0, 0, image_);
}

void RasterCanvas::paintImage() {
  image_ = QPixmap(size() * devicePixelRatio());
  image_.setDevicePixelRatio(devicePixelRatio());
  image_.fill(palette().color(QPalette::Window));
  QPainter painter(&image_);
  if (source_) {
    paintScene(painter, source_());
  }
  if (contentsRect() != rect()) {
    painter.setClipRegion(QRegion(rect()) - contentsRect());
    painter.fillRect(rect(), palette().color(QPalette::WindowText));
  }
}

}  // namespace splot
