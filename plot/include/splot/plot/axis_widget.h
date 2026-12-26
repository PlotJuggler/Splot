// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QFont>
#include <QString>
#include <QWidget>

#include <functional>
#include <optional>

#include "splot/axis/axis_metrics.h"
#include "splot/axis/scale_div.h"
#include "splot/axis/scale_map.h"

namespace splot {

/// Paints the bottom X or the left Y axis of a Plot: ticks and backbone in the palette's
/// WindowText, labels and title in its Text. The Plot sets the division, the place and the
/// visibility.
///
/// The font, 10 pt at first, is that of the labels. Changing it, the labels or the title moves the
/// layout of the Plot in its next replot(), updateLayout() or turn of the event loop.
class AxisWidget : public QWidget {
  Q_OBJECT

public:
  using LabelFunction = std::function<QString(double value, const ScaleDiv& division)>;

  explicit AxisWidget(AxisSide side, QWidget* parent = nullptr);

  /// The text at each major tick. Default: valueLabel().
  void setLabels(LabelFunction label);

  /// Plain text in bold 12 pt, beyond the labels; empty for none. It is broken at a newline only,
  /// and cut off by the ends of the widget.
  void setTitle(const QString& title);
  [[nodiscard]] QString title() const {
    return title_;
  }

  [[nodiscard]] const ScaleDiv& division() const {
    return div_;
  }

  // For the Plot:

  void setDivision(const ScaleDiv& div);

  /// Of the division, labels, title and font there are now.
  [[nodiscard]] const AxisMetrics& metrics();

  /// Whether metrics() has nothing new to measure.
  [[nodiscard]] bool isMeasured() const {
    return measured_;
  }

  /// Where the ticks are, in pixels of this widget.
  void setScaleMap(const ScaleMap& map);
  [[nodiscard]] const ScaleMap& scaleMap() const {
    return map_;
  }

protected:
  void changeEvent(QEvent* event) override;
  void paintEvent(QPaintEvent* event) override;

private:
  void remeasure();
  void drawTicks(QPainter& painter, const std::vector<double>& ticks, int length) const;
  void drawTitle(QPainter& painter) const;

  LabelFunction label_;
  QString title_;
  QFont title_font_;
  ScaleDiv div_;
  ScaleMap map_;
  AxisMetrics metrics_;
  std::optional<LabelFont> label_font_;  ///< Of font(); empty after a change of it.
  bool measured_ = false;
};

}  // namespace splot
