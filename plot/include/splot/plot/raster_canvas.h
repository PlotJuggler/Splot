// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <QPixmap>
#include <QWidget>

#include <functional>

#include "splot/scene/scene.h"

namespace splot {

/// Paints a Scene with paintScene(), into an image that it keeps: an expose copies the image.
///
/// The frame, one pixel in the palette's WindowText, is the contents margin of the widget, so
/// Scene::contents is contentsRect().
class RasterCanvas : public QWidget {
  Q_OBJECT

public:
  explicit RasterCanvas(QWidget* parent = nullptr);

  /// Asked for the scene in the first paint event after a replot() or a change of the size, the
  /// device pixel ratio, the frame or the palette. Without it the canvas has the colour of the
  /// palette's Window.
  void setSceneSource(std::function<Scene()> source);

  /// On by default.
  void setFrameVisible(bool on);

public slots:
  /// Drops the image and schedules a paint event.
  void replot();

protected:
  void changeEvent(QEvent* event) override;
  void paintEvent(QPaintEvent* event) override;

private:
  void paintImage();

  std::function<Scene()> source_;
  QPixmap image_;  ///< Null when the content must be painted again.
};

}  // namespace splot
