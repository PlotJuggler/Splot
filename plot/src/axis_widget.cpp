// SPDX-License-Identifier: Apache-2.0
#include "splot/plot/axis_widget.h"

#include <QEvent>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QPainter>
#include <QPalette>

#include <algorithm>
#include <cmath>
#include <utility>

#include "splot/axis/tick_label.h"

namespace splot {

namespace {

constexpr int LABEL_POINT_SIZE = 10;
constexpr int TITLE_POINT_SIZE = 12;
constexpr int TITLE_SPACING = 2;

QString defaultLabel(double value, const ScaleDiv& /*division*/) {
  return valueLabel(value);
}

bool contains(const ScaleDiv& div, double value) {
  return value >= std::min(div.lower, div.upper) && value <= std::max(div.lower, div.upper);
}

}  // namespace

AxisWidget::AxisWidget(AxisSide side, QWidget* parent)
  : QWidget(parent)
  , label_(defaultLabel)
  , title_font_(QFontInfo(font()).family(), TITLE_POINT_SIZE, QFont::Bold) {
  metrics_.side = side;
  setFont(QFont(QFontInfo(font()).family(), LABEL_POINT_SIZE));
  setAttribute(Qt::WA_StyledBackground);
}

void AxisWidget::setLabels(LabelFunction label) {
  label_ = label ? std::move(label) : defaultLabel;
  remeasure();
}

void AxisWidget::setTitle(const QString& title) {
  if (title != title_) {
    title_ = title;
    remeasure();
  }
}

void AxisWidget::setDivision(const ScaleDiv& div) {
  if (!(div == div_)) {
    div_ = div;
    measured_ = false;
    update();
  }
}

const AxisMetrics& AxisWidget::metrics() {
  if (!measured_) {
    if (!label_font_) {
      label_font_.emplace(font());
    }
    metrics_ = measureAxis(metrics_.side, div_, *label_font_,
                           [this](double value) { return label_(value, div_); });
    if (!title_.isEmpty()) {
      const QRectF box =
          QFontMetricsF(title_font_).boundingRect(QRectF(), Qt::AlignHCenter, title_);
      metrics_.thickness += TITLE_SPACING + static_cast<int>(std::ceil(box.height()));
    }
    measured_ = true;
  }
  return metrics_;
}

void AxisWidget::setScaleMap(const ScaleMap& map) {
  if (map.s1() != map_.s1() || map.s2() != map_.s2() || map.p1() != map_.p1() ||
      map.p2() != map_.p2()) {
    map_ = map;
    update();
  }
}

void AxisWidget::changeEvent(QEvent* event) {
  if (event->type() == QEvent::FontChange || event->type() == QEvent::LocaleChange) {
    label_font_.reset();
    remeasure();
  }
  QWidget::changeEvent(event);
}

void AxisWidget::remeasure() {
  measured_ = false;
  updateGeometry();  // asks the Plot for a new layout
  update();
}

void AxisWidget::paintEvent(QPaintEvent* /*event*/) {
  const AxisMetrics& axis = metrics();
  const bool left = axis.side == AxisSide::LEFT;
  QPainter painter(this);

  painter.setPen(palette().color(QPalette::Text));
  const int label_distance = BACKBONE_WIDTH + MAJOR_TICK_LENGTH + LABEL_SPACING;
  const int backbone = left ? width() - AXIS_MARGIN - BACKBONE_WIDTH : AXIS_MARGIN;
  for (std::size_t i = 0; i < div_.major.size(); ++i) {
    if (contains(div_, div_.major[i])) {
      const double position = map_.transform(div_.major[i]);
      const QSizeF& size = axis.label_sizes[i];
      const QPointF corner =
          left ? QPointF(backbone - label_distance - size.width(), position - 0.5 * size.height()) :
                 QPointF(position - 0.5 * size.width(), backbone + label_distance);
      label_font_->draw(painter, corner, axis.labels[i]);
    }
  }

  // One device pixel wide. The flat cap leaves out the last pixel of a line.
  painter.setPen(QPen(palette().color(QPalette::WindowText), 0.0, Qt::SolidLine, Qt::FlatCap));
  drawTicks(painter, div_.minor, MINOR_TICK_LENGTH);
  drawTicks(painter, div_.medium, MEDIUM_TICK_LENGTH);
  drawTicks(painter, div_.major, MAJOR_TICK_LENGTH);
  painter.drawLine(left ? QLineF(backbone, map_.p2(), backbone, map_.p1()) :
                          QLineF(map_.p1(), backbone, map_.p2(), backbone));

  if (!title_.isEmpty()) {
    painter.setPen(palette().color(QPalette::Text));
    drawTitle(painter);
  }
}

/// Each tick covers the backbone and `length` pixels beyond it.
void AxisWidget::drawTicks(QPainter& painter, const std::vector<double>& ticks, int length) const {
  const bool left = metrics_.side == AxisSide::LEFT;
  const int near_end = left ? width() - AXIS_MARGIN : AXIS_MARGIN;
  const int far_end =
      left ? near_end - length - BACKBONE_WIDTH : near_end + length + BACKBONE_WIDTH;
  for (const double tick : ticks) {
    if (contains(div_, tick)) {
      const int position = qRound(map_.transform(tick));
      if (left) {
        painter.drawLine(far_end, position, near_end, position);
      } else {
        painter.drawLine(position, near_end, position, far_end);
      }
    }
  }
}

/// Along the outer side of the widget, centred on the scale; upwards on a left axis.
void AxisWidget::drawTitle(QPainter& painter) const {
  painter.setFont(title_font_);
  const double length = std::abs(map_.p2() - map_.p1());
  if (metrics_.side == AxisSide::LEFT) {
    painter.translate(0.0, map_.p1());
    painter.rotate(-90.0);
    painter.drawText(QRectF(0.0, 0.0, length, width()), Qt::AlignHCenter | Qt::AlignTop, title_);
  } else {
    painter.drawText(QRectF(map_.p1(), 0.0, length, height()), Qt::AlignHCenter | Qt::AlignBottom,
                     title_);
  }
}

}  // namespace splot
