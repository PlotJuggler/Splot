// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QFont>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>

#include <functional>
#include <vector>

#include "splot/axis/scale_div.h"

class QPainter;

namespace splot {

/// Parts of an axis in pixels, from the canvas outwards: margin, backbone, ticks, spacing, labels.
inline constexpr int AXIS_MARGIN = 2;
inline constexpr int BACKBONE_WIDTH = 1;
inline constexpr int MINOR_TICK_LENGTH = 4;
inline constexpr int MEDIUM_TICK_LENGTH = 6;
inline constexpr int MAJOR_TICK_LENGTH = 8;
inline constexpr int LABEL_SPACING = 4;

/// Measures tick labels: the full advance in width, from the top of a capital to the baseline in
/// height. Construction renders a glyph, so keep one per font. Needs a QGuiApplication.
class LabelFont {
public:
  explicit LabelFont(const QFont& font);

  [[nodiscard]] QSizeF size(const QString& label) const;

  /// Draws a label whose rectangle, of size(label), starts at `top_left`, in the painter's pen.
  void draw(QPainter& painter, const QPointF& top_left, const QString& label) const;

private:
  QFont font_;
  double above_capitals_;  ///< Part of the font's line height that size() leaves out.
  double below_baseline_;  ///< The other part.
};

enum class AxisSide { LEFT, BOTTOM };

/// What the layout needs to know about one axis.
struct AxisMetrics {
  AxisSide side = AxisSide::BOTTOM;
  ScaleDiv div;
  std::vector<QString> labels;      ///< One per div.major, for painting: the layout ignores them.
  std::vector<QSizeF> label_sizes;  ///< One per div.major. Missing ones count as empty labels.
  int thickness = 0;                ///< Width of a left axis, height of a bottom axis.
};

[[nodiscard]] AxisMetrics measureAxis(AxisSide side, const ScaleDiv& div, const LabelFont& font,
                                      const std::function<QString(double)>& label);

/// Rectangle of the label of a tick at `position` pixels along the axis, relative to the label's
/// anchor: the point at the tick, LABEL_SPACING beyond its end. Taking the position out again
/// leaves its rounding error in the result, which decides how a border distance rounds up.
[[nodiscard]] QRectF labelRect(AxisSide side, double position, const QSizeF& size);

}  // namespace splot
