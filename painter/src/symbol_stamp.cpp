// SPDX-License-Identifier: Apache-2.0
#include "symbol_stamp.h"

#include <QPaintDevice>
#include <QPolygonF>

#include <algorithm>
#include <cmath>

namespace splot {
namespace {

using Style = SceneSymbol::Style;

// Every shape is centred on (0, 0) with its corners on whole pixels where Qwt puts them there. An
// even size cannot be centred on a pixel: it reaches one pixel further left and up.
void drawShape(QPainter& painter, const SceneSymbol& symbol, const QColor& fallback) {
  const int width = std::max(0, symbol.size.width());
  const int height = std::max(0, symbol.size.height());
  const int left = -(width / 2);
  const int top = -(height / 2);
  const int right = left + width;
  const int bottom = top + height;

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
      draw_polygon({ { { 0.0, qreal(top) },
                       { qreal(left), 0.0 },
                       { 0.0, qreal(bottom) },
                       { qreal(right), 0.0 } } });
      break;
    case Style::UpTriangle:
      draw_polygon({ { { qreal(left), qreal(bottom) },
                       { 0.0, qreal(top) },
                       { qreal(right), qreal(bottom) } } });
      break;
    case Style::DownTriangle:
      draw_polygon({ { { qreal(left), qreal(top) },
                       { 0.0, qreal(bottom) },
                       { qreal(right), qreal(top) } } });
      break;
    case Style::LeftTriangle:
      draw_polygon({ { { qreal(right), qreal(top) },
                       { qreal(left), 0.0 },
                       { qreal(right), qreal(bottom) } } });
      break;
    case Style::RightTriangle:
      draw_polygon({ { { qreal(left), qreal(top) },
                       { qreal(right), 0.0 },
                       { qreal(left), qreal(bottom) } } });
      break;
    case Style::Hexagon: {
      // Qwt's hexagon is this much narrower than the symbol size.
      const double half = 0.5 * (width - 0.866025);
      const double quarter = 0.25 * height;
      const double x = std::ceil(-half);
      const double y = std::ceil(-2.0 * quarter);
      painter.drawPolygon(QPolygonF({ { x + half, y },
                                      { x + 2.0 * half, y + quarter },
                                      { x + 2.0 * half, y + 3.0 * quarter },
                                      { x + half, y + 4.0 * quarter },
                                      { x, y + 3.0 * quarter },
                                      { x, y + quarter } }));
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
    case Style::Star: {
      // The arms are counted in pixels: `width` of them, not a distance of `width`.
      const int x1 = -((width - 1) / 2);
      const int y1 = -((height - 1) / 2);
      const int x2 = x1 + width - 1;
      const int y2 = y1 + height - 1;
      const double inset = 0.5 * width * (1.0 - std::sqrt(0.5));
      const int diagonal_x1 = qRound(x1 + inset);
      const int diagonal_y1 = qRound(y1 + inset);
      const int diagonal_x2 = qRound(x2 - inset);
      const int diagonal_y2 = qRound(y2 - inset);
      painter.drawLine(diagonal_x1, diagonal_y1, diagonal_x2, diagonal_y2);
      painter.drawLine(diagonal_x1, diagonal_y2, diagonal_x2, diagonal_y1);
      painter.drawLine(0, y1, 0, y2);
      painter.drawLine(x1, 0, x2, 0);
      break;
    }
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
  pixmap_ = QPixmap((QSizeF(2 * half + QSize(1, 1)) * ratio).toSize());
  pixmap_.setDevicePixelRatio(ratio);
  pixmap_.fill(Qt::transparent);
  origin_ = QPointF(half.width(), half.height());
  QPainter stamp(&pixmap_);
  stamp.setRenderHints(painter.renderHints());
  stamp.translate(origin_);
  drawShape(stamp, symbol, fallback);
}

}  // namespace splot
