// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QColor>
#include <QImage>
#include <QPainter>
#include <QPointF>

#include "splot/scene/scene.h"

namespace splot {

/// A symbol drawn once, to be copied to every sample. Not a QPixmap: that needs the GUI thread.
class SymbolStamp {
public:
  /// `fallback` colours an Unsupported symbol that has neither brush nor pen. Render hints and
  /// device pixel ratio are taken from `painter`.
  SymbolStamp(const SceneSymbol& symbol, const QColor& fallback, const QPainter& painter);

  /// Centred on a whole pixel.
  void draw(QPainter& painter, const QPointF& pixel) const {
    painter.drawImage(pixel - origin_, image_);
  }

private:
  QImage image_;
  QPointF origin_;
};

}  // namespace splot
