/**
 * @file splot_widget.cpp
 * @brief Implementation of Qt6 widget with Sokol rendering
 */

// IMPORTANT: GLAD must be included BEFORE any Qt headers because
// QOpenGLWidget pulls in OpenGL headers. GLAD must be first to
// properly define all GL functions.
#include <glad/glad.h>

// Disable Qt keywords that conflict with Sokol internals BEFORE including Sokol
// Qt defines "slots" which conflicts with a variable name in Sokol
#undef slots

// Sokol GFX - we use it directly here instead of through Renderer
// because we need to integrate with Qt's OpenGL context
#define SOKOL_IMPL
#include "sokol_gfx.h"
#include "sokol_log.h"

// Re-enable Qt slots keyword after Sokol headers
#define slots Q_SLOTS

// Now include Qt and local headers
#include "splot_widget.h"

#include <QMouseEvent>
#include <QWheelEvent>
#include <QElapsedTimer>
#include <QDebug>

#include "splot/renderer.h"
#include "splot/plot_area.h"
#include "splot/plot_magnifier.h"
#include "splot/qt_adapter.h"

namespace {

// Shader sources for OpenGL 3.3
const char* vs_source = R"(
#version 330
layout(location=0) in vec2 position;
layout(location=1) in vec4 color;
out vec4 v_color;
void main() {
    gl_Position = vec4(position, 0.0, 1.0);
    v_color = color;
}
)";

const char* fs_source = R"(
#version 330
in vec4 v_color;
out vec4 frag_color;
void main() {
    frag_color = v_color;
}
)";

// Sokol resources
sg_pipeline pipeline;
sg_buffer vertexBuffer;
sg_bindings bindings;
sg_pass_action passAction;
bool sokolInitialized = false;

constexpr int MAX_VERTICES = 65536;

}  // anonymous namespace

SplotWidget::SplotWidget(QWidget* parent) : QOpenGLWidget(parent), renderTimer_(new QTimer(this)) {
  // Enable mouse tracking for hover events
  setMouseTracking(true);

  // Connect timer for continuous rendering
  connect(renderTimer_, &QTimer::timeout, this, QOverload<>::of(&SplotWidget::update));

  // M3.1: Initialize interaction components
  plotArea_ = std::make_unique<splot::PlotArea>();
  plotArea_->setCanvasSize(800, 600);  // Will update in resizeGL
  plotArea_->setMargins(60, 40, 40, 60);
  plotArea_->setXRange(0.0, 10.0);
  plotArea_->setYRange(0.0, 10.0);

  magnifier_ = std::make_unique<splot::PlotMagnifier>(*plotArea_);
}

SplotWidget::~SplotWidget() {
  makeCurrent();
  if (sokolInitialized) {
    sg_destroy_buffer(vertexBuffer);
    sg_destroy_pipeline(pipeline);
    sg_shutdown();
    sokolInitialized = false;
  }
  doneCurrent();
}

void SplotWidget::setTargetFps(int fps) {
  if (fps > 0) {
    renderTimer_->start(1000 / fps);
  } else {
    renderTimer_->stop();
  }
}

void SplotWidget::initializeGL() {
  // Load OpenGL functions via GLAD (must be done after Qt creates the context)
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

  // Create shader
  sg_shader_desc shd_desc{};
  shd_desc.vertex_func.source = vs_source;
  shd_desc.fragment_func.source = fs_source;
  sg_shader shd = sg_make_shader(&shd_desc);

  // Create pipeline
  sg_pipeline_desc pip_desc{};
  pip_desc.shader = shd;
  pip_desc.layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT2;
  pip_desc.layout.attrs[1].format = SG_VERTEXFORMAT_FLOAT4;
  pip_desc.primitive_type = SG_PRIMITIVETYPE_TRIANGLES;
  pip_desc.colors[0].blend.enabled = true;
  pip_desc.colors[0].blend.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA;
  pip_desc.colors[0].blend.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
  pipeline = sg_make_pipeline(&pip_desc);

  // Create vertex buffer
  sg_buffer_desc vbuf_desc{};
  vbuf_desc.size = MAX_VERTICES * sizeof(splot::Vertex);
  vbuf_desc.usage.vertex_buffer = true;
  vbuf_desc.usage.stream_update = true;
  vertexBuffer = sg_make_buffer(&vbuf_desc);
  bindings.vertex_buffers[0] = vertexBuffer;

  // Set up pass action (clear color)
  passAction.colors[0].load_action = SG_LOADACTION_CLEAR;
  passAction.colors[0].clear_value = { 0.15f, 0.15f, 0.18f, 1.0f };

  sokolInitialized = true;

  // Start rendering at 60fps
  setTargetFps(60);
}

void SplotWidget::resizeGL(int w, int h) {
  // Qt handles the viewport, but we need to update Sokol's knowledge of size
  // This is handled in paintGL via the swapchain dimensions

  // M3.1: Update plot area size
  if (plotArea_) {
    plotArea_->setCanvasSize(w, h);
  }
}

void SplotWidget::paintGL() {
  if (!sokolInitialized) {
    return;
  }

  // Update animation
  animationTime_ += 0.016f;  // ~60fps

  // Get actual framebuffer size (handles high-DPI)
  const qreal dpr = devicePixelRatio();
  const int fbWidth = static_cast<int>(width() * dpr);
  const int fbHeight = static_cast<int>(height() * dpr);

  // Begin pass with Qt's default framebuffer
  sg_pass pass{};
  pass.action = passAction;
  pass.swapchain.width = fbWidth;
  pass.swapchain.height = fbHeight;
  pass.swapchain.sample_count = 1;
  pass.swapchain.color_format = SG_PIXELFORMAT_RGBA8;
  pass.swapchain.depth_format = SG_PIXELFORMAT_DEPTH_STENCIL;
  // Note: gl.framebuffer = 0 means use Qt's default framebuffer
  sg_begin_pass(pass);

  // Generate animated triangle vertices
  float offset = std::sin(animationTime_ * 2.0f) * 0.1f;

  splot::Vertex vertices[] = {
    // Main triangle
    { 0.0f + offset, 0.5f, 1.0f, 0.2f, 0.2f, 1.0f },
    { 0.5f, -0.5f, 0.2f, 1.0f, 0.2f, 1.0f },
    { -0.5f, -0.5f, 0.2f, 0.2f, 1.0f, 1.0f },

    // Second triangle
    { -0.3f + offset * 0.5f, 0.3f, 1.0f, 0.8f, 0.0f, 0.8f },
    { 0.0f, -0.3f, 0.0f, 1.0f, 0.8f, 0.8f },
    { -0.6f, -0.3f, 0.8f, 0.0f, 1.0f, 0.8f },
  };

  // Update vertex buffer
  sg_range range{};
  range.ptr = vertices;
  range.size = sizeof(vertices);
  sg_update_buffer(vertexBuffer, &range);

  // Draw
  sg_apply_pipeline(pipeline);
  sg_apply_bindings(&bindings);
  sg_draw(0, 6, 1);

  sg_end_pass();
  sg_commit();
}

void SplotWidget::mousePressEvent(QMouseEvent* event) {
  // Handle mouse press - can be used for panning, etc.
  QOpenGLWidget::mousePressEvent(event);
}

void SplotWidget::mouseReleaseEvent(QMouseEvent* event) {
  QOpenGLWidget::mouseReleaseEvent(event);
}

void SplotWidget::mouseMoveEvent(QMouseEvent* event) {
  // Handle mouse move - can be used for tracking, hover effects
  QOpenGLWidget::mouseMoveEvent(event);
}

void SplotWidget::wheelEvent(QWheelEvent* event) {
  // M3.1: Use PlotMagnifier for zoom via Qt adapter
  if (magnifier_) {
    splot::ScrollEvent scroll_evt = splot::adapters::fromQt(event);
    magnifier_->onScroll(scroll_evt);

    // Debug output to verify zoom is working
    qDebug() << "Zoom: X range" << plotArea_->xScaleMap().dataMin() << "to"
             << plotArea_->xScaleMap().dataMax();

    event->accept();  // Event handled
    update();         // Trigger repaint
  } else {
    QOpenGLWidget::wheelEvent(event);
  }
}
