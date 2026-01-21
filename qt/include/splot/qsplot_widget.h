/**
 * @file qsplot_widget.h
 * @brief QOpenGLWidget subclass for embedding Splot rendering in Qt5 applications
 *
 * QSplotWidget provides a Qt widget for high-performance GPU-accelerated plotting.
 * It integrates the Splot rendering engine with Qt's OpenGL context and event system.
 *
 * Part of the splot_qt library (built only when Qt5 is available).
 */

#ifndef SPLOT_QSPLOT_WIDGET_H
#define SPLOT_QSPLOT_WIDGET_H

#include <QOpenGLWidget>

#include <functional>
#include <memory>

namespace splot {

class PlotArea;
class PlotMagnifier;
class PlotPanner;
class PlotZoomer;
class LineRenderer;
class TextRenderer;
class MarkerRenderer;

/**
 * @brief Qt5 widget for embedding Splot GPU rendering
 *
 * This widget creates an OpenGL context and uses Splot's rendering
 * directly. It handles the integration between Qt's event loop
 * and Splot's rendering.
 *
 * Usage example:
 * @code
 * QSplotWidget* widget = new QSplotWidget(parent);
 * widget->setRenderCallback([](splot::PlotArea& area,
 *                              splot::LineRenderer& lines,
 *                              splot::TextRenderer& text,
 *                              splot::MarkerRenderer& markers,
 *                              int width, int height) {
 *     // Render your plot here
 * });
 * widget->setTargetFps(60);
 * @endcode
 */
class QSplotWidget : public QOpenGLWidget {
    Q_OBJECT

public:
    /**
     * @brief Render callback function type
     *
     * The callback receives the plot area, renderers, and canvas dimensions.
     * It should render the complete plot contents.
     */
    using RenderCallback = std::function<void(PlotArea& area,
                                              LineRenderer& lines,
                                              TextRenderer& text,
                                              MarkerRenderer& markers,
                                              int width, int height)>;

    explicit QSplotWidget(QWidget* parent = nullptr);
    ~QSplotWidget() override;

    // Non-copyable, non-moveable (QOpenGLWidget restriction)
    QSplotWidget(const QSplotWidget&) = delete;
    QSplotWidget& operator=(const QSplotWidget&) = delete;
    QSplotWidget(QSplotWidget&&) = delete;
    QSplotWidget& operator=(QSplotWidget&&) = delete;

    /**
     * @brief Set the render callback
     *
     * This callback is invoked during each paintGL() to render the plot contents.
     * @param callback The render function
     */
    void setRenderCallback(RenderCallback callback);

    /**
     * @brief Set the target frame rate for rendering
     * @param fps Frames per second (0 = render only on update)
     */
    void setTargetFps(int fps);

    /**
     * @brief Access the PlotArea for configuration
     * @return Reference to the internal PlotArea
     */
    PlotArea& plotArea();
    const PlotArea& plotArea() const;

    /**
     * @brief Enable or disable zoom interaction
     * @param enabled True to enable zoom (default: true)
     */
    void setZoomEnabled(bool enabled);
    bool isZoomEnabled() const;

    /**
     * @brief Enable or disable pan interaction
     * @param enabled True to enable pan (default: true)
     */
    void setPanEnabled(bool enabled);
    bool isPanEnabled() const;

    /**
     * @brief Enable or disable rectangle zoom interaction
     * @param enabled True to enable rectangle zoom (default: false)
     */
    void setRectZoomEnabled(bool enabled);
    bool isRectZoomEnabled() const;

    /**
     * @brief Reset the view to the original data bounds
     */
    void resetView();

    /**
     * @brief Set the background color
     * @param r Red component (0-1)
     * @param g Green component (0-1)
     * @param b Blue component (0-1)
     * @param a Alpha component (0-1)
     */
    void setBackgroundColor(float r, float g, float b, float a = 1.0F);

signals:
    /**
     * @brief Emitted when the displayed data range changes (pan/zoom)
     * @param xMin New minimum X value
     * @param xMax New maximum X value
     * @param yMin New minimum Y value
     * @param yMax New maximum Y value
     */
    void rangeChanged(double xMin, double xMax, double yMin, double yMax);

    /**
     * @brief Emitted when the mouse moves over the plot area
     * @param dataX X coordinate in data space
     * @param dataY Y coordinate in data space
     */
    void mouseMoved(double dataX, double dataY);

    /**
     * @brief Emitted when the plot area is clicked
     * @param dataX X coordinate in data space
     * @param dataY Y coordinate in data space
     * @param button Mouse button (0=left, 1=right, 2=middle)
     */
    void clicked(double dataX, double dataY, int button);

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
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;

    void emitRangeChangedIfNeeded();
};

}  // namespace splot

#endif  // SPLOT_QSPLOT_WIDGET_H
