/**
 * @file renderer.cpp
 * @brief Renderer implementation using Sokol GFX
 */

#include "splot/renderer.h"

// Sokol headers - backend defined by CMake
#include "sokol_gfx.h"
#include "sokol_app.h"
#include "sokol_glue.h"
#include "sokol_log.h"

#include <cassert>
#include <cstring>
#include <vector>

namespace splot {

// Shader sources for different backends
namespace shaders {

#if defined(SOKOL_GLCORE)
// OpenGL 3.3 Core Profile
static const char* vs_source = R"(
#version 330
layout(location=0) in vec2 position;
layout(location=1) in vec4 color;
out vec4 v_color;
void main() {
    gl_Position = vec4(position, 0.0, 1.0);
    v_color = color;
}
)";

static const char* fs_source = R"(
#version 330
in vec4 v_color;
out vec4 frag_color;
void main() {
    frag_color = v_color;
}
)";

#elif defined(SOKOL_GLES3)
// OpenGL ES 3.0 / WebGL2
// NOTE: #version MUST be on line 1 (no leading newline in raw string)
static const char* vs_source = R"(#version 300 es
layout(location=0) in vec2 position;
layout(location=1) in vec4 color;
out vec4 v_color;
void main() {
    gl_Position = vec4(position, 0.0, 1.0);
    v_color = color;
}
)";

static const char* fs_source = R"(#version 300 es
precision mediump float;
in vec4 v_color;
out vec4 frag_color;
void main() {
    frag_color = v_color;
}
)";

#elif defined(SOKOL_METAL)
// Metal Shading Language
static const char* vs_source = R"(
#include <metal_stdlib>
using namespace metal;
struct vs_in {
    float2 position [[attribute(0)]];
    float4 color [[attribute(1)]];
};
struct vs_out {
    float4 position [[position]];
    float4 color;
};
vertex vs_out _main(vs_in in [[stage_in]]) {
    vs_out out;
    out.position = float4(in.position, 0.0, 1.0);
    out.color = in.color;
    return out;
}
)";

static const char* fs_source = R"(
#include <metal_stdlib>
using namespace metal;
struct fs_in {
    float4 color;
};
fragment float4 _main(fs_in in [[stage_in]]) {
    return in.color;
}
)";

#elif defined(SOKOL_D3D11)
// HLSL for Direct3D 11
static const char* vs_source = R"(
struct vs_in {
    float2 position : POSITION;
    float4 color : COLOR;
};
struct vs_out {
    float4 color : COLOR;
    float4 position : SV_Position;
};
vs_out main(vs_in inp) {
    vs_out outp;
    outp.position = float4(inp.position, 0.0, 1.0);
    outp.color = inp.color;
    return outp;
}
)";

static const char* fs_source = R"(
float4 main(float4 color : COLOR) : SV_Target {
    return color;
}
)";

#else
#error "Unknown Sokol backend"
#endif

}  // namespace shaders

// Maximum vertices per draw call (can be increased for batching)
static constexpr uint32_t MAX_VERTICES = 65536;

struct Renderer::Impl {
  bool initialized = false;
  Color clearColor{ 0.15f, 0.15f, 0.18f, 1.0f };  // Dark gray default

  // Sokol resources
  sg_shader shader{};
  sg_pipeline pipeline{};
  sg_bindings bindings{};
  sg_buffer vertexBuffer{};
  sg_pass_action passAction{};

  // Current state
  Viewport currentViewport{};
  Viewport currentScissor{};
  bool inFrame = false;

  // Vertex staging buffer
  std::vector<Vertex> stagedVertices;

  void createPipeline() {
    // Shader description (new Sokol API)
    sg_shader_desc shd_desc{};

    // Vertex shader
    shd_desc.vertex_func.source = shaders::vs_source;
#if defined(SOKOL_D3D11)
    shd_desc.vertex_func.d3d11_target = "vs_4_0";
#elif defined(SOKOL_METAL)
    shd_desc.vertex_func.entry = "_main";
#endif

    // Fragment shader
    shd_desc.fragment_func.source = shaders::fs_source;
#if defined(SOKOL_D3D11)
    shd_desc.fragment_func.d3d11_target = "ps_4_0";
#elif defined(SOKOL_METAL)
    shd_desc.fragment_func.entry = "_main";
#endif

    shader = sg_make_shader(&shd_desc);

    // Pipeline description
    sg_pipeline_desc pip_desc{};
    pip_desc.shader = shader;
    pip_desc.layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT2;  // position
    pip_desc.layout.attrs[1].format = SG_VERTEXFORMAT_FLOAT4;  // color
    pip_desc.primitive_type = SG_PRIMITIVETYPE_TRIANGLES;
    pip_desc.colors[0].blend.enabled = true;
    pip_desc.colors[0].blend.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA;
    pip_desc.colors[0].blend.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    pip_desc.label = "splot-pipeline";

    pipeline = sg_make_pipeline(&pip_desc);
  }

  void createBuffers() {
    // Dynamic vertex buffer (new Sokol API with usage flags)
    sg_buffer_desc vbuf_desc{};
    vbuf_desc.size = MAX_VERTICES * sizeof(Vertex);
    vbuf_desc.usage.vertex_buffer = true;
    vbuf_desc.usage.stream_update = true;
    vbuf_desc.label = "splot-vertices";

    vertexBuffer = sg_make_buffer(&vbuf_desc);
    bindings.vertex_buffers[0] = vertexBuffer;

    stagedVertices.reserve(MAX_VERTICES);
  }

  void updatePassAction() {
    passAction.colors[0].load_action = SG_LOADACTION_CLEAR;
    passAction.colors[0].clear_value = { clearColor.r, clearColor.g, clearColor.b, clearColor.a };
  }

  void flushVertices() {
    if (stagedVertices.empty()) {
      return;
    }

    // Update vertex buffer
    sg_range range{};
    range.ptr = stagedVertices.data();
    range.size = stagedVertices.size() * sizeof(Vertex);
    sg_update_buffer(vertexBuffer, &range);

    // Draw
    sg_apply_pipeline(pipeline);
    sg_apply_bindings(&bindings);
    sg_draw(0, static_cast<int>(stagedVertices.size()), 1);

    stagedVertices.clear();
  }
};

Renderer::Renderer() : impl_(std::make_unique<Impl>()) {
}

Renderer::~Renderer() {
  if (impl_ && impl_->initialized) {
    shutdown();
  }
}

Renderer::Renderer(Renderer&&) noexcept = default;
Renderer& Renderer::operator=(Renderer&&) noexcept = default;

void Renderer::init() {
  if (impl_->initialized) {
    return;
  }

  // Initialize Sokol GFX
  sg_desc desc{};
  desc.environment = sglue_environment();
  desc.logger.func = slog_func;
  sg_setup(&desc);

  // Create GPU resources
  impl_->createPipeline();
  impl_->createBuffers();
  impl_->updatePassAction();

  impl_->initialized = true;
}

void Renderer::shutdown() {
  if (!impl_->initialized) {
    return;
  }

  sg_destroy_buffer(impl_->vertexBuffer);
  sg_destroy_pipeline(impl_->pipeline);
  sg_destroy_shader(impl_->shader);
  sg_shutdown();

  impl_->initialized = false;
}

bool Renderer::isInitialized() const {
  return impl_->initialized;
}

void Renderer::setClearColor(const Color& color) {
  impl_->clearColor = color;
  impl_->updatePassAction();
}

Color Renderer::clearColor() const {
  return impl_->clearColor;
}

void Renderer::beginFrame() {
  assert(impl_->initialized && "Renderer not initialized");
  assert(!impl_->inFrame && "beginFrame called without endFrame");

  sg_pass pass{};
  pass.action = impl_->passAction;
  pass.swapchain = sglue_swapchain();
  sg_begin_pass(pass);

  // Set default viewport to full framebuffer
  impl_->currentViewport = { 0, 0, framebufferWidth(), framebufferHeight() };
  sg_apply_viewport(0, 0, framebufferWidth(), framebufferHeight(), true);

  impl_->inFrame = true;
}

void Renderer::endFrame() {
  assert(impl_->inFrame && "endFrame called without beginFrame");

  // Flush any remaining vertices
  impl_->flushVertices();

  sg_end_pass();
  sg_commit();

  impl_->inFrame = false;
}

void Renderer::setViewport(const Viewport& viewport) {
  impl_->currentViewport = viewport;
  sg_apply_viewport(viewport.x, viewport.y, viewport.width, viewport.height, true);
}

void Renderer::setScissor(const Viewport& scissor) {
  impl_->currentScissor = scissor;
  sg_apply_scissor_rect(scissor.x, scissor.y, scissor.width, scissor.height, true);
}

void Renderer::drawTriangles(const Vertex* vertices, uint32_t vertexCount) {
  assert(impl_->inFrame && "drawTriangles called outside frame");
  assert(vertexCount % 3 == 0 && "vertexCount must be multiple of 3");

  // Add vertices to staging buffer, flushing if needed
  for (uint32_t i = 0; i < vertexCount; ++i) {
    if (impl_->stagedVertices.size() >= MAX_VERTICES) {
      impl_->flushVertices();
    }
    impl_->stagedVertices.push_back(vertices[i]);
  }
}

int Renderer::framebufferWidth() const {
  return sapp_width();
}

int Renderer::framebufferHeight() const {
  return sapp_height();
}

}  // namespace splot
