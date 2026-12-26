// SPDX-License-Identifier: Apache-2.0
#include "splot/axis/axis_metrics.h"

#include <QFontMetrics>
#include <QFontMetricsF>
#include <QImage>
#include <QPainter>

#include <algorithm>
#include <cmath>

namespace splot {

namespace {

// Text is laid out in a box without limits.
constexpr double UNLIMITED = (1 << 24) - 1;

/// Rows from the top of the line box to the first one the glyph "E" touches, or -1.
int blankRowsAboveCapital(const QFont& font) {
  const QString capital = QStringLiteral("E");
  const QFontMetrics metrics(font);
  QImage image(metrics.horizontalAdvance(capital), metrics.height(), QImage::Format_RGB32);
  if (image.isNull()) {
    return -1;
  }
  image.fill(Qt::white);
  QPainter painter(&image);
  painter.setFont(font);
  painter.drawText(image.rect(), 0, capital);
  painter.end();
  for (int row = 0; row < image.height(); ++row) {
    for (int column = 0; column < image.width(); ++column) {
      if (image.pixel(column, row) != qRgb(255, 255, 255)) {
        return row;
      }
    }
  }
  return -1;
}

}  // namespace

LabelFont::LabelFont(const QFont& font) : font_(font) {
  const int ascent = QFontMetrics(font).ascent();
  const int blank = blankRowsAboveCapital(font);
  const int capital_height = blank < 0 ? ascent : ascent - blank + 1;
  const QFontMetricsF metrics(font);
  above_capitals_ = metrics.ascent() - capital_height;
  below_baseline_ = metrics.descent();
}

QSizeF LabelFont::size(const QString& label) const {
  if (label.isEmpty()) {
    return { 0.0, 0.0 };
  }
  const QSizeF box =
      QFontMetricsF(font_).boundingRect(QRectF(0.0, 0.0, UNLIMITED, UNLIMITED), 0, label).size();
  return { box.width(), box.height() - (above_capitals_ + below_baseline_) };
}

void LabelFont::draw(QPainter& painter, const QPointF& top_left, const QString& label) const {
  if (label.isEmpty()) {
    return;
  }
  const QSize whole = size(label).toSize();  // cuts off up to half a pixel
  painter.save();
  painter.setFont(font_);
  painter.translate(top_left);
  painter.drawText(QRectF(0.0, -above_capitals_, whole.width(),
                          whole.height() + above_capitals_ + below_baseline_),
                   0, label);
  painter.restore();
}

AxisMetrics measureAxis(AxisSide side, const ScaleDiv& div, const LabelFont& font,
                        const std::function<QString(double)>& label) {
  AxisMetrics axis;
  axis.side = side;
  axis.div = div;
  const double low = std::min(div.lower, div.upper);
  const double high = std::max(div.lower, div.upper);
  double extent = 0.0;
  for (const double tick : div.major) {
    axis.labels.push_back(label(tick));
    const QSizeF size = font.size(axis.labels.back());
    axis.label_sizes.push_back(size);
    if (tick >= low && tick <= high) {  // the others are not drawn
      extent = std::max(extent, side == AxisSide::LEFT ? size.width() : size.height());
    }
  }
  axis.thickness = AXIS_MARGIN + BACKBONE_WIDTH + MAJOR_TICK_LENGTH + 1;
  if (extent > 0.0) {
    axis.thickness += LABEL_SPACING + static_cast<int>(std::ceil(extent));
  }
  return axis;
}

QRectF labelRect(AxisSide side, double position, const QSizeF& size) {
  // The position is added and taken out again on purpose: its rounding error is part of the result.
  if (side == AxisSide::LEFT) {
    return { -size.width(), position - 0.5 * size.height() - position, size.width(),
             size.height() };
  }
  return { position - 0.5 * size.width() - position, 0.0, size.width(), size.height() };
}

}  // namespace splot
