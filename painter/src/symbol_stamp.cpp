// SPDX-License-Identifier: Apache-2.0
#include "symbol_stamp.h"

#include <QPaintDevice>
#include <QPolygonF>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace splot {
namespace {

using Style = SceneSymbol::Style;

// Every shape is inscribed in the symbol's size box. The box has its corners on whole pixels, and
// its centre in the middle of the pixel (0, 0). An even size cannot be centred on a pixel: it
// reaches one pixel further left and up. Polygons start at the top-most, then left-most corner and
// run clockwise.
void drawShape(QPainter& painter, const SceneSymbol& symbol, const QColor& fallback) {
  const int width = std::max(0, symbol.size.width());
  const int height = std::max(0, symbol.size.height());
  const int left = -(width / 2);
  const int top = -(height / 2);
  const int right = left + width;
  const int bottom = top + height;
  const QRectF box(left, top, width, height);
  const QPointF center = box.center();

  QPen mitered = symbol.pen;
  mitered.setJoinStyle(Qt::MiterJoin);
  // A wide pen ends on the symbol's border; a thin one paints its last pixel.
  QPen bar = symbol.pen;
  const int extra = bar.width() > 1 ? 1 : 0;
  if (extra != 0) {
    bar.setCapStyle(Qt::FlatCap);
  }
  const auto draw_polygon = [&](const QPolygonF& polygon) {
    painter.setPen(mitered);
    painter.drawPolygon(polygon);
  };
  const auto draw_bars = [&](bool horizontal, bool vertical) {
    painter.setPen(bar);
    painter.setRenderHint(QPainter::Antialiasing, false);
    if (horizontal) {
      painter.drawLine(left, 0, right + extra, 0);
    }
    if (vertical) {
      painter.drawLine(0, top, 0, bottom + extra);
    }
  };

  painter.setPen(symbol.pen);
  painter.setBrush(symbol.brush);
  switch (symbol.style) {
    case Style::None:
      break;
    case Style::Ellipse:
      painter.drawEllipse(left, top, width, height);
      break;
    case Style::Rect:
      painter.setPen(mitered);
      painter.setRenderHint(QPainter::Antialiasing, false);
      painter.drawRect(left, top, width, height);
      break;
    case Style::Diamond:
      draw_polygon({ { { center.x(), box.top() },
                       { box.right(), center.y() },
                       { center.x(), box.bottom() },
                       { box.left(), center.y() } } });
      break;
    case Style::UpTriangle:
      draw_polygon({ { { center.x(), box.top() }, box.bottomRight(), box.bottomLeft() } });
      break;
    case Style::DownTriangle:
      draw_polygon({ { box.topLeft(), box.topRight(), { center.x(), box.bottom() } } });
      break;
    case Style::LeftTriangle:
      draw_polygon({ { box.topRight(), box.bottomRight(), { box.left(), center.y() } } });
      break;
    case Style::RightTriangle:
      draw_polygon({ { box.topLeft(), { box.right(), center.y() }, box.bottomLeft() } });
      break;
    case Style::Hexagon: {
      // The largest regular one with a corner at the top: 2 radii high, sqrt(3) radii wide.
      const double radius = std::min(0.5 * box.height(), box.width() / std::sqrt(3.0));
      QPolygonF corners;
      for (int i = 0; i < 6; ++i) {
        const double angle = qDegreesToRadians(60.0 * i);
        corners << center + radius * QPointF(std::sin(angle), -std::cos(angle));
      }
      draw_polygon(corners);
      break;
    }
    case Style::Cross:
      draw_bars(true, true);
      break;
    case Style::HLine:
      draw_bars(true, false);
      break;
    case Style::VLine:
      draw_bars(false, true);
      break;
    case Style::XCross:
      painter.setPen(bar);
      painter.drawLine(left, top, right + extra, bottom + extra);
      painter.drawLine(right + extra, top, left, bottom + extra);
      break;
    case Style::Star:
      // Four lines through the centre, 45 degrees apart, that end on the ellipse in the box.
      for (int i = 0; i < 4; ++i) {
        const double angle = qDegreesToRadians(45.0 * i);
        const QPointF arm(0.5 * box.width() * std::sin(angle),
                          -0.5 * box.height() * std::cos(angle));
        painter.drawLine(center - arm, center + arm);
      }
      break;
    case Style::Unsupported: {
      const bool has_pen = symbol.pen.style() != Qt::NoPen && symbol.pen.color().alpha() > 0;
      painter.fillRect(left, top, width, height,
                       symbol.brush.style() != Qt::NoBrush ? symbol.brush.color() :
                       has_pen                             ? symbol.pen.color() :
                                                             fallback);
      break;
    }
  }
}

}  // namespace

SymbolStamp::SymbolStamp(const SceneSymbol& symbol, const QColor& fallback,
                         const QPainter& painter) {
  // Room for the pen, a mitered corner and antialiasing.
  const int margin = 2 * static_cast<int>(std::ceil(std::max(1.0, symbol.pen.widthF()))) + 2;
  const QSize size = symbol.size.expandedTo({ 0, 0 });
  QSize half = size / 2 + QSize(margin, margin);
  if (symbol.style == Style::Ellipse) {
    // Which pixels an aliased ellipse covers depends, by float rounding, on where it is drawn: the
    // centre is where Qwt has it in its pixmap.
    const double pen = symbol.pen.style() == Qt::NoPen ? 0.0 : std::max(1.0, symbol.pen.widthF());
    half = { static_cast<int>(std::ceil(0.5 * (size.width() + pen))) + 1,
             static_cast<int>(std::ceil(0.5 * (size.height() + pen))) + 1 };
  }
  const qreal ratio = painter.device()->devicePixelRatio();
  image_ = QImage((QSizeF(2 * half + QSize(1, 1)) * ratio).toSize(),
                  QImage::Format_ARGB32_Premultiplied);
  image_.setDevicePixelRatio(ratio);
  image_.fill(Qt::transparent);
  origin_ = QPointF(half.width(), half.height());
  QPainter stamp(&image_);
  stamp.setRenderHints(painter.renderHints());
  stamp.translate(origin_);
  drawShape(stamp, symbol, fallback);
}

}  // namespace splot
