/**
 * @file splot_widget.h
 * @brief QOpenGLWidget subclass for embedding Splot rendering in Qt6
 *
 * Demonstrates how to integrate Sokol/Splot rendering into a Qt application.
 */

#ifndef SPLOT_WIDGET_H
#define SPLOT_WIDGET_H

#include <QOpenGLWidget>
#include <QTimer>
#include <memory>

namespace splot {
class Renderer;
class PlotArea;
class PlotMagnifier;
}  // namespace splot

/**
 * @brief Qt6 widget that embeds Splot GPU rendering
 *
 * This widget creates an OpenGL context and uses Sokol's rendering
 * directly. It handles the integration between Qt's event loop
 * and Sokol's rendering.
 */
class SplotWidget : public QOpenGLWidget {
  Q_OBJECT

public:
  explicit SplotWidget(QWidget* parent = nullptr);
  ~SplotWidget() override;

  /**
   * @brief Set the target frame rate for rendering
   * @param fps Frames per second (0 = render only on update)
   */
  void setTargetFps(int fps);

protected:
  // QOpenGLWidget overrides
  void initializeGL() override;
  void resizeGL(int w, int h) override;
  void paintGL() override;

  // Event handling
  void mousePressEvent(QMouseEvent* event) override;
  void mouseReleaseEvent(QMouseEvent* event) override;
  void mouseMoveEvent(QMouseEvent* event) override;
  void wheelEvent(QWheelEvent* event) override;

private:
  QTimer* renderTimer_;
  float animationTime_ = 0.0f;

  // M3.1: Interaction components
  std::unique_ptr<splot::PlotArea> plotArea_;
  std::unique_ptr<splot::PlotMagnifier> magnifier_;
};

#endif  // SPLOT_WIDGET_H
