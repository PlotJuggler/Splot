/**
 * @file qsplot_widget.cpp
 * @brief Implementation of QSplotWidget for Qt5
 *
 * Part of the splot_qt library (built only when Qt5 is available).
 */

// IMPORTANT: GLAD must be included BEFORE any Qt headers because
// QOpenGLWidget pulls in OpenGL headers. GLAD must be first to
// properly define all GL functions.
#include <glad/glad.h>

// Disable Qt keywords that conflict with Sokol internals BEFORE including Sokol
#undef slots

// Sokol GFX - we use it directly here instead of through Renderer
// because we need to integrate with Qt's OpenGL context
#define SOKOL_IMPL
#include "sokol_gfx.h"
#include "sokol_log.h"

// Re-enable Qt slots keyword after Sokol headers
#define slots Q_SLOTS

#include <splot/qsplot_widget.h>
#include <splot/qt_adapter.h>

#include <QKeyEvent>
#include <QMouseEvent>
#include <QTimer>
#include <QWheelEvent>

#include "splot/color.h"
#include "splot/line_renderer.h"
#include "splot/marker_renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_magnifier.h"
#include "splot/plot_panner.h"
#include "splot/plot_zoomer.h"
#include "splot/text_renderer.h"

namespace splot {

struct QSplotWidget::Impl {
    // Render callback
    RenderCallback renderCallback;

    // Qt timer for continuous rendering
    QTimer* renderTimer = nullptr;

    // Plot components
    std::unique_ptr<PlotArea> plotArea;
    std::unique_ptr<PlotMagnifier> magnifier;
    std::unique_ptr<PlotPanner> panner;
    std::unique_ptr<PlotZoomer> zoomer;

    // Renderers
    std::unique_ptr<LineRenderer> lineRenderer;
    std::unique_ptr<TextRenderer> textRenderer;
    std::unique_ptr<MarkerRenderer> markerRenderer;

    // State
    bool sokolInitialized = false;
    bool zoomEnabled = true;
    bool panEnabled = true;
    bool rectZoomEnabled = false;

    // Background color
    float bgR = 1.0F;
    float bgG = 1.0F;
    float bgB = 1.0F;
    float bgA = 1.0F;

    // Original data bounds for reset
    double origXMin = 0.0;
    double origXMax = 10.0;
    double origYMin = 0.0;
    double origYMax = 10.0;

    // Previous range for change detection
    double prevXMin = 0.0;
    double prevXMax = 10.0;
    double prevYMin = 0.0;
    double prevYMax = 10.0;
};

QSplotWidget::QSplotWidget(QWidget* parent)
    : QOpenGLWidget(parent), impl_(std::make_unique<Impl>()) {
    // Enable mouse tracking for hover events
    setMouseTracking(true);

    // Set up render timer
    impl_->renderTimer = new QTimer(this);
    connect(impl_->renderTimer, &QTimer::timeout, this,
            QOverload<>::of(&QSplotWidget::update));

    // Initialize plot area with defaults
    impl_->plotArea = std::make_unique<PlotArea>();
    impl_->plotArea->setCanvasSize(800, 600);
    impl_->plotArea->setMargins(60, 20, 20, 40);
    impl_->plotArea->setXRange(impl_->origXMin, impl_->origXMax);
    impl_->plotArea->setYRange(impl_->origYMin, impl_->origYMax);

    // Initialize interaction handlers
    impl_->magnifier = std::make_unique<PlotMagnifier>(*impl_->plotArea);
    impl_->panner = std::make_unique<PlotPanner>(*impl_->plotArea);
    impl_->zoomer = std::make_unique<PlotZoomer>(*impl_->plotArea);

    // Set focus policy to receive key events
    setFocusPolicy(Qt::StrongFocus);
}

QSplotWidget::~QSplotWidget() {
    makeCurrent();
    if (impl_ && impl_->sokolInitialized) {
        impl_->markerRenderer.reset();
        impl_->textRenderer.reset();
        impl_->lineRenderer.reset();
        sg_shutdown();
        impl_->sokolInitialized = false;
    }
    doneCurrent();
}

// Note: Move operations are deleted because QOpenGLWidget is not moveable

void QSplotWidget::setRenderCallback(RenderCallback callback) {
    impl_->renderCallback = std::move(callback);
}

void QSplotWidget::setTargetFps(int fps) {
    if (fps > 0) {
        impl_->renderTimer->start(1000 / fps);
    } else {
        impl_->renderTimer->stop();
    }
}

PlotArea& QSplotWidget::plotArea() {
    return *impl_->plotArea;
}

const PlotArea& QSplotWidget::plotArea() const {
    return *impl_->plotArea;
}

void QSplotWidget::setZoomEnabled(bool enabled) {
    impl_->zoomEnabled = enabled;
}

bool QSplotWidget::isZoomEnabled() const {
    return impl_->zoomEnabled;
}

void QSplotWidget::setPanEnabled(bool enabled) {
    impl_->panEnabled = enabled;
}

bool QSplotWidget::isPanEnabled() const {
    return impl_->panEnabled;
}

void QSplotWidget::setRectZoomEnabled(bool enabled) {
    impl_->rectZoomEnabled = enabled;
}

bool QSplotWidget::isRectZoomEnabled() const {
    return impl_->rectZoomEnabled;
}

void QSplotWidget::resetView() {
    impl_->plotArea->setXRange(impl_->origXMin, impl_->origXMax);
    impl_->plotArea->setYRange(impl_->origYMin, impl_->origYMax);
    emitRangeChangedIfNeeded();
    update();
}

void QSplotWidget::setBackgroundColor(float r, float g, float b, float a) {
    impl_->bgR = r;
    impl_->bgG = g;
    impl_->bgB = b;
    impl_->bgA = a;
}

void QSplotWidget::initializeGL() {
    // Load OpenGL functions via GLAD
    if (!gladLoadGL()) {
        qFatal("Failed to initialize GLAD");
        return;
    }

    // Initialize Sokol GFX with Qt's OpenGL context
    sg_desc desc{};
    desc.environment.defaults.color_format = SG_PIXELFORMAT_RGBA8;
    desc.environment.defaults.depth_format = SG_PIXELFORMAT_DEPTH_STENCIL;
    desc.environment.defaults.sample_count = 1;
    desc.logger.func = slog_func;
    sg_setup(&desc);

    // Initialize renderers
    impl_->lineRenderer = std::make_unique<LineRenderer>();
    impl_->lineRenderer->init();

    impl_->textRenderer = std::make_unique<TextRenderer>();
    impl_->textRenderer->init();

    impl_->markerRenderer = std::make_unique<MarkerRenderer>();
    impl_->markerRenderer->init();

    impl_->sokolInitialized = true;

    // Store original bounds
    impl_->origXMin = impl_->plotArea->xScaleMap().dataMin();
    impl_->origXMax = impl_->plotArea->xScaleMap().dataMax();
    impl_->origYMin = impl_->plotArea->yScaleMap().dataMin();
    impl_->origYMax = impl_->plotArea->yScaleMap().dataMax();

    // Initialize previous range
    impl_->prevXMin = impl_->origXMin;
    impl_->prevXMax = impl_->origXMax;
    impl_->prevYMin = impl_->origYMin;
    impl_->prevYMax = impl_->origYMax;
}

void QSplotWidget::resizeGL(int w, int h) {
    if (impl_->plotArea) {
        impl_->plotArea->setCanvasSize(w, h);
    }
}

void QSplotWidget::paintGL() {
    if (!impl_->sokolInitialized) {
        return;
    }

    // Get actual framebuffer size (handles high-DPI)
    const qreal dpr = devicePixelRatio();
    const int fbWidth = static_cast<int>(width() * dpr);
    const int fbHeight = static_cast<int>(height() * dpr);

    // Begin pass with Qt's framebuffer (NOT 0 - QOpenGLWidget has its own FBO)
    sg_pass_action pass_action{};
    pass_action.colors[0].load_action = SG_LOADACTION_CLEAR;
    pass_action.colors[0].clear_value = {impl_->bgR, impl_->bgG, impl_->bgB, impl_->bgA};

    sg_pass pass{};
    pass.action = pass_action;
    pass.swapchain.width = fbWidth;
    pass.swapchain.height = fbHeight;
    pass.swapchain.sample_count = 1;
    pass.swapchain.color_format = SG_PIXELFORMAT_RGBA8;
    pass.swapchain.depth_format = SG_PIXELFORMAT_DEPTH_STENCIL;
    // CRITICAL: QOpenGLWidget uses its own FBO, not the default (0)
    pass.swapchain.gl.framebuffer = defaultFramebufferObject();
    sg_begin_pass(pass);

    // Call the render callback if set
    if (impl_->renderCallback) {
        impl_->renderCallback(*impl_->plotArea, *impl_->lineRenderer,
                              *impl_->textRenderer, *impl_->markerRenderer,
                              fbWidth, fbHeight);
    }

    sg_end_pass();
    sg_commit();

    // Check if range changed
    emitRangeChangedIfNeeded();
}

void QSplotWidget::mousePressEvent(QMouseEvent* event) {
    MouseButtonEvent btn_evt = adapters::mouseButtonFromQt(event, true);

    // Handle panning
    if (impl_->panEnabled && impl_->panner) {
        impl_->panner->onMouseButton(btn_evt);
    }

    // Handle rectangle zoom
    if (impl_->rectZoomEnabled && impl_->zoomer) {
        impl_->zoomer->onMouseButton(btn_evt);
    }

    // Emit clicked signal if in plot area
    if (impl_->plotArea->contains(static_cast<int>(btn_evt.x), static_cast<int>(btn_evt.y))) {
        double dataX = impl_->plotArea->pixelToDataX(btn_evt.x);
        double dataY = impl_->plotArea->pixelToDataY(btn_evt.y);
        emit clicked(dataX, dataY, btn_evt.button);
    }

    update();
    QOpenGLWidget::mousePressEvent(event);
}

void QSplotWidget::mouseReleaseEvent(QMouseEvent* event) {
    MouseButtonEvent btn_evt = adapters::mouseButtonFromQt(event, false);

    if (impl_->panEnabled && impl_->panner) {
        impl_->panner->onMouseButton(btn_evt);
    }

    if (impl_->rectZoomEnabled && impl_->zoomer) {
        impl_->zoomer->onMouseButton(btn_evt);
    }

    update();
    QOpenGLWidget::mouseReleaseEvent(event);
}

void QSplotWidget::mouseMoveEvent(QMouseEvent* event) {
    MouseMoveEvent move_evt = adapters::mouseMoveFromQt(event);

    if (impl_->panEnabled && impl_->panner) {
        impl_->panner->onMouseMove(move_evt);
    }

    if (impl_->rectZoomEnabled && impl_->zoomer) {
        impl_->zoomer->onMouseMove(move_evt);
    }

    // Emit mouseMoved signal if in plot area
    if (impl_->plotArea->contains(static_cast<int>(move_evt.x), static_cast<int>(move_evt.y))) {
        double dataX = impl_->plotArea->pixelToDataX(move_evt.x);
        double dataY = impl_->plotArea->pixelToDataY(move_evt.y);
        emit mouseMoved(dataX, dataY);
    }

    update();
    QOpenGLWidget::mouseMoveEvent(event);
}

void QSplotWidget::wheelEvent(QWheelEvent* event) {
    if (impl_->zoomEnabled && impl_->magnifier) {
        ScrollEvent scroll_evt = adapters::fromQt(event);
        impl_->magnifier->onScroll(scroll_evt);
        event->accept();
        update();
    } else {
        QOpenGLWidget::wheelEvent(event);
    }
}

void QSplotWidget::keyPressEvent(QKeyEvent* event) {
    KeyEvent key_evt = adapters::keyFromQt(event, true);

    // Handle zoom keyboard shortcuts
    if (impl_->zoomEnabled && impl_->magnifier) {
        impl_->magnifier->onKey(key_evt);
    }

    // Handle zoomer keyboard shortcuts (e.g., Escape to cancel)
    if (impl_->rectZoomEnabled && impl_->zoomer) {
        impl_->zoomer->onKey(key_evt);
    }

    // 'R' to reset view
    if (event->key() == Qt::Key_R && !event->modifiers()) {
        resetView();
        event->accept();
        return;
    }

    update();
    QOpenGLWidget::keyPressEvent(event);
}

void QSplotWidget::keyReleaseEvent(QKeyEvent* event) {
    KeyEvent key_evt = adapters::keyFromQt(event, false);

    if (impl_->zoomEnabled && impl_->magnifier) {
        impl_->magnifier->onKey(key_evt);
    }

    update();
    QOpenGLWidget::keyReleaseEvent(event);
}

void QSplotWidget::emitRangeChangedIfNeeded() {
    double xMin = impl_->plotArea->xScaleMap().dataMin();
    double xMax = impl_->plotArea->xScaleMap().dataMax();
    double yMin = impl_->plotArea->yScaleMap().dataMin();
    double yMax = impl_->plotArea->yScaleMap().dataMax();

    constexpr double epsilon = 1e-12;
    if (std::abs(xMin - impl_->prevXMin) > epsilon ||
        std::abs(xMax - impl_->prevXMax) > epsilon ||
        std::abs(yMin - impl_->prevYMin) > epsilon ||
        std::abs(yMax - impl_->prevYMax) > epsilon) {
        impl_->prevXMin = xMin;
        impl_->prevXMax = xMax;
        impl_->prevYMin = yMin;
        impl_->prevYMax = yMax;
        emit rangeChanged(xMin, xMax, yMin, yMax);
    }
}

}  // namespace splot
