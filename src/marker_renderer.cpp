/**
 * @file marker_renderer.cpp
 * @brief MarkerRenderer implementation using Sokol GFX
 *
 * Implements GPU-expanded quads with fragment shader SDF-based
 * shape rendering and antialiasing.
 */

#include "splot/marker_renderer.h"

#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_log.h"

#include <cassert>
#include <cmath>
#include <vector>

namespace splot {

// Shader sources for different backends
namespace marker_shaders {

// Uniform block structure
struct Uniforms {
  float resolution[2];  // Framebuffer size
  float antialias;      // AA width in pixels
  float padding;        // Alignment
};

#if defined(SOKOL_GLCORE)
// OpenGL 3.3 Core Profile
static const char* vs_source = R"(#version 330
layout(location=0) in vec2 a_center;
layout(location=1) in float a_size;
layout(location=2) in vec4 a_color;
layout(location=3) in float a_shape;
layout(location=4) in float a_vertex_id;

uniform vec4 u_params;   // resolution.xy, antialias, padding

out vec2 v_uv;
out vec4 v_color;
out float v_size;
out float v_shape;

void main() {
    vec2 resolution = u_params.xy;
    float antialias = u_params.z;

    // Convert center to pixel coordinates
    vec2 center_px = (a_center * 0.5 + 0.5) * resolution;

    // Quad size with AA margin - keep square in pixels
    float halfSize = a_size * 0.5 + antialias * 1.5;

    // Position based on vertex_id (quad corners)
    vec2 offset;
    vec2 uv;
    int vid = int(a_vertex_id + 0.5);

    if (vid == 0) {
        offset = vec2(-halfSize, -halfSize);
        uv = vec2(-1.0, -1.0);
    } else if (vid == 1) {
        offset = vec2(halfSize, -halfSize);
        uv = vec2(1.0, -1.0);
    } else if (vid == 2) {
        offset = vec2(halfSize, halfSize);
        uv = vec2(1.0, 1.0);
    } else {
        offset = vec2(-halfSize, halfSize);
        uv = vec2(-1.0, 1.0);
    }

    vec2 pos_px = center_px + offset;

    // Convert back to NDC
    vec2 ndc = (pos_px / resolution) * 2.0 - 1.0;
    gl_Position = vec4(ndc, 0.0, 1.0);

    // Pass UV as-is for now
    v_uv = uv;

    v_color = a_color;
    v_size = a_size;
    v_shape = a_shape;
}
)";

static const char* fs_source = R"(#version 330
in vec2 v_uv;
in vec4 v_color;
in float v_size;
in float v_shape;

uniform vec4 u_params;   // resolution.xy, antialias, padding

out vec4 frag_color;

// SDF functions
float sdf_circle(vec2 p, float r) {
    return length(p) - r;
}

float sdf_square(vec2 p, float r) {
    vec2 d = abs(p) - vec2(r);
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

float sdf_diamond(vec2 p, float r) {
    return (abs(p.x) + abs(p.y)) - r;
}

float sdf_triangle(vec2 p, float r) {
    const float k = sqrt(3.0);
    p.x = abs(p.x) - r;
    p.y = p.y + r / k;
    if (p.x + k * p.y > 0.0) p = vec2(p.x - k * p.y, -k * p.x - p.y) / 2.0;
    p.x -= clamp(p.x, -2.0 * r, 0.0);
    return -length(p) * sign(p.y);
}

float sdf_cross(vec2 p, float r) {
    p = abs(p);
    float d1 = abs(p.x - r * 0.3) - r * 0.3;
    float d2 = abs(p.y - r * 0.3) - r * 0.3;
    return min(max(d1, p.y - r), max(d2, p.x - r));
}

float sdf_plus(vec2 p, float r) {
    p = abs(p);
    return min(abs(p.x) - r, abs(p.y) - r);
}

void main() {
    float antialias = u_params.z;

    // Compute SDF based on shape
    float dist;
    int shape = int(v_shape + 0.5);

    if (shape == 0) {
        dist = sdf_circle(v_uv, 1.0);
    } else if (shape == 1) {
        dist = sdf_square(v_uv, 0.8);
    } else if (shape == 2) {
        dist = sdf_diamond(v_uv, 1.0);
    } else if (shape == 3) {
        dist = sdf_triangle(v_uv, 1.0);
    } else if (shape == 4) {
        dist = sdf_cross(v_uv, 1.0);
    } else {
        dist = sdf_plus(v_uv, 0.7);
    }

    // Smooth antialiasing
    float alpha = 1.0 - smoothstep(0.0, 0.1, dist);
    frag_color = vec4(v_color.rgb, v_color.a * alpha);
}
)";

#elif defined(SOKOL_GLES3) || defined(SOKOL_WGPU)
// WebGL2 / GLES3 / WebGPU
static const char* vs_source = R"(#version 300 es
precision highp float;

layout(location=0) in vec2 a_center;
layout(location=1) in float a_size;
layout(location=2) in vec4 a_color;
layout(location=3) in float a_shape;
layout(location=4) in float a_vertex_id;

uniform vec4 u_params;

out vec2 v_uv;
out vec4 v_color;
out float v_size;
out float v_shape;

void main() {
    vec2 resolution = u_params.xy;
    float antialias = u_params.z;

    vec2 center_px = (a_center * 0.5 + 0.5) * resolution;
    float halfSize = a_size * 0.5 + antialias * 1.5;

    // Position based on vertex_id (quad corners)
    vec2 offset;
    vec2 uv;
    int vid = int(a_vertex_id + 0.5);

    if (vid == 0) {
        offset = vec2(-halfSize, -halfSize);
        uv = vec2(-1.0, -1.0);
    } else if (vid == 1) {
        offset = vec2(halfSize, -halfSize);
        uv = vec2(1.0, -1.0);
    } else if (vid == 2) {
        offset = vec2(halfSize, halfSize);
        uv = vec2(1.0, 1.0);
    } else {
        offset = vec2(-halfSize, halfSize);
        uv = vec2(-1.0, 1.0);
    }

    vec2 pos_px = center_px + offset;
    vec2 ndc = (pos_px / resolution) * 2.0 - 1.0;
    gl_Position = vec4(ndc, 0.0, 1.0);

    // Use UV coordinates as-is (quad is square in NDC now)
    v_uv = uv;

    v_color = a_color;
    v_size = a_size;
    v_shape = a_shape;
}
)";

static const char* fs_source = R"(#version 300 es
precision highp float;

in vec2 v_uv;
in vec4 v_color;
in float v_size;
in float v_shape;

uniform vec4 u_params;

out vec4 frag_color;

float sdf_circle(vec2 p, float r) {
    return length(p) - r;
}

float sdf_square(vec2 p, float r) {
    vec2 d = abs(p) - vec2(r);
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

float sdf_diamond(vec2 p, float r) {
    return (abs(p.x) + abs(p.y)) - r;
}

float sdf_triangle(vec2 p, float r) {
    const float k = sqrt(3.0);
    p.x = abs(p.x) - r;
    p.y = p.y + r / k;
    if (p.x + k * p.y > 0.0) p = vec2(p.x - k * p.y, -k * p.x - p.y) / 2.0;
    p.x -= clamp(p.x, -2.0 * r, 0.0);
    return -length(p) * sign(p.y);
}

float sdf_cross(vec2 p, float r) {
    p = abs(p);
    float d1 = abs(p.x - r * 0.3) - r * 0.3;
    float d2 = abs(p.y - r * 0.3) - r * 0.3;
    return min(max(d1, p.y - r), max(d2, p.x - r));
}

float sdf_plus(vec2 p, float r) {
    p = abs(p);
    return min(abs(p.x) - r, abs(p.y) - r);
}

void main() {
    float antialias = u_params.z;

    float dist;
    int shape = int(v_shape + 0.5);

    if (shape == 0) {
        dist = sdf_circle(v_uv, 1.0);
    } else if (shape == 1) {
        dist = sdf_square(v_uv, 0.8);
    } else if (shape == 2) {
        dist = sdf_diamond(v_uv, 1.0);
    } else if (shape == 3) {
        dist = sdf_triangle(v_uv, 1.0);
    } else if (shape == 4) {
        dist = sdf_cross(v_uv, 1.0);
    } else {
        dist = sdf_plus(v_uv, 0.7);
    }

    // Smooth antialiasing
    // For SDF: dist < 0 is inside, dist > 0 is outside
    // We want alpha = 1 inside, alpha = 0 outside, with smooth transition
    float alpha = 1.0 - smoothstep(0.0, 0.1, dist);

    frag_color = vec4(v_color.rgb, v_color.a * alpha);
}
)";

#elif defined(SOKOL_METAL)
// Metal Shading Language
static const char* vs_source = R"(
#include <metal_stdlib>
using namespace metal;

struct vs_in {
    float2 center [[attribute(0)]];
    float size [[attribute(1)]];
    float4 color [[attribute(2)]];
    float shape [[attribute(3)]];
    float vertex_id [[attribute(4)]];
};

struct vs_out {
    float4 position [[position]];
    float2 uv;
    float4 color;
    float size;
    float shape;
};

struct vs_params {
    float4 params;  // resolution.xy, antialias, padding
};

vertex vs_out _main(vs_in in [[stage_in]], constant vs_params& params [[buffer(0)]]) {
    vs_out out;

    float2 resolution = params.params.xy;
    float antialias = params.params.z;

    float2 center_px = (in.center * 0.5 + 0.5) * resolution;
    float halfSize = in.size * 0.5 + antialias * 1.5;

    float2 offset;
    float2 uv;
    int vid = int(in.vertex_id + 0.5);

    if (vid == 0) {
        offset = float2(-halfSize, -halfSize);
        uv = float2(-1.0, -1.0);
    } else if (vid == 1) {
        offset = float2(halfSize, -halfSize);
        uv = float2(1.0, -1.0);
    } else if (vid == 2) {
        offset = float2(halfSize, halfSize);
        uv = float2(1.0, 1.0);
    } else {
        offset = float2(-halfSize, halfSize);
        uv = float2(-1.0, 1.0);
    }

    float2 pos_px = center_px + offset;
    float2 ndc = (pos_px / resolution) * 2.0 - 1.0;
    out.position = float4(ndc, 0.0, 1.0);

    out.uv = uv;
    out.color = in.color;
    out.size = in.size;
    out.shape = in.shape;

    return out;
}
)";

static const char* fs_source = R"(
#include <metal_stdlib>
using namespace metal;

struct fs_in {
    float2 uv;
    float4 color;
    float size;
    float shape;
};

struct fs_params {
    float4 params;  // resolution.xy, antialias, padding
};

float sdf_circle(float2 p, float r) {
    return length(p) - r;
}

float sdf_square(float2 p, float r) {
    float2 d = abs(p) - float2(r);
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

float sdf_diamond(float2 p, float r) {
    return (abs(p.x) + abs(p.y)) - r;
}

float sdf_triangle(float2 p, float r) {
    const float k = sqrt(3.0);
    p.x = abs(p.x) - r;
    p.y = p.y + r / k;
    if (p.x + k * p.y > 0.0) p = float2(p.x - k * p.y, -k * p.x - p.y) / 2.0;
    p.x -= clamp(p.x, -2.0 * r, 0.0);
    return -length(p) * sign(p.y);
}

float sdf_cross(float2 p, float r) {
    p = abs(p);
    float d1 = abs(p.x - r * 0.3) - r * 0.3;
    float d2 = abs(p.y - r * 0.3) - r * 0.3;
    return min(max(d1, p.y - r), max(d2, p.x - r));
}

float sdf_plus(float2 p, float r) {
    p = abs(p);
    return min(abs(p.x) - r, abs(p.y) - r);
}

fragment float4 _main(fs_in in [[stage_in]], constant fs_params& params [[buffer(0)]]) {
    float dist;
    int shape = int(in.shape + 0.5);

    if (shape == 0) {
        dist = sdf_circle(in.uv, 1.0);
    } else if (shape == 1) {
        dist = sdf_square(in.uv, 0.8);
    } else if (shape == 2) {
        dist = sdf_diamond(in.uv, 1.0);
    } else if (shape == 3) {
        dist = sdf_triangle(in.uv, 1.0);
    } else if (shape == 4) {
        dist = sdf_cross(in.uv, 1.0);
    } else {
        dist = sdf_plus(in.uv, 0.7);
    }

    float alpha = 1.0 - smoothstep(0.0, 0.1, dist);
    return float4(in.color.rgb, in.color.a * alpha);
}
)";

#elif defined(SOKOL_D3D11)
// HLSL for Direct3D 11
static const char* vs_source = R"(
cbuffer vs_params : register(b0) {
    float4 params;  // resolution.xy, antialias, padding
};

struct vs_in {
    float2 center : TEXCOORD0;
    float size : TEXCOORD1;
    float4 color : TEXCOORD2;
    float shape : TEXCOORD3;
    float vertex_id : TEXCOORD4;
};

struct vs_out {
    float2 uv : TEXCOORD0;
    float4 color : TEXCOORD1;
    float size : TEXCOORD2;
    float shape : TEXCOORD3;
    float4 position : SV_Position;
};

vs_out main(vs_in inp) {
    vs_out outp;

    float2 resolution = params.xy;
    float antialias = params.z;

    float2 center_px = (inp.center * 0.5 + 0.5) * resolution;
    float halfSize = inp.size * 0.5 + antialias * 1.5;

    float2 offset;
    float2 uv;
    int vid = (int)(inp.vertex_id + 0.5);

    if (vid == 0) {
        offset = float2(-halfSize, -halfSize);
        uv = float2(-1.0, -1.0);
    } else if (vid == 1) {
        offset = float2(halfSize, -halfSize);
        uv = float2(1.0, -1.0);
    } else if (vid == 2) {
        offset = float2(halfSize, halfSize);
        uv = float2(1.0, 1.0);
    } else {
        offset = float2(-halfSize, halfSize);
        uv = float2(-1.0, 1.0);
    }

    float2 pos_px = center_px + offset;
    float2 ndc = (pos_px / resolution) * 2.0 - 1.0;
    outp.position = float4(ndc, 0.0, 1.0);

    outp.uv = uv;
    outp.color = inp.color;
    outp.size = inp.size;
    outp.shape = inp.shape;

    return outp;
}
)";

static const char* fs_source = R"(
cbuffer fs_params : register(b0) {
    float4 params;  // resolution.xy, antialias, padding
};

struct fs_in {
    float2 uv : TEXCOORD0;
    float4 color : TEXCOORD1;
    float size : TEXCOORD2;
    float shape : TEXCOORD3;
};

float sdf_circle(float2 p, float r) {
    return length(p) - r;
}

float sdf_square(float2 p, float r) {
    float2 d = abs(p) - float2(r, r);
    return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0);
}

float sdf_diamond(float2 p, float r) {
    return (abs(p.x) + abs(p.y)) - r;
}

float sdf_triangle(float2 p, float r) {
    const float k = sqrt(3.0);
    p.x = abs(p.x) - r;
    p.y = p.y + r / k;
    if (p.x + k * p.y > 0.0) p = float2(p.x - k * p.y, -k * p.x - p.y) / 2.0;
    p.x -= clamp(p.x, -2.0 * r, 0.0);
    return -length(p) * sign(p.y);
}

float sdf_cross(float2 p, float r) {
    p = abs(p);
    float d1 = abs(p.x - r * 0.3) - r * 0.3;
    float d2 = abs(p.y - r * 0.3) - r * 0.3;
    return min(max(d1, p.y - r), max(d2, p.x - r));
}

float sdf_plus(float2 p, float r) {
    p = abs(p);
    return min(abs(p.x) - r, abs(p.y) - r);
}

float4 main(fs_in inp) : SV_Target {
    float dist;
    int shape = (int)(inp.shape + 0.5);

    if (shape == 0) {
        dist = sdf_circle(inp.uv, 1.0);
    } else if (shape == 1) {
        dist = sdf_square(inp.uv, 0.8);
    } else if (shape == 2) {
        dist = sdf_diamond(inp.uv, 1.0);
    } else if (shape == 3) {
        dist = sdf_triangle(inp.uv, 1.0);
    } else if (shape == 4) {
        dist = sdf_cross(inp.uv, 1.0);
    } else {
        dist = sdf_plus(inp.uv, 0.7);
    }

    float alpha = 1.0 - smoothstep(0.0, 0.1, dist);
    return float4(inp.color.rgb, inp.color.a * alpha);
}
)";

#else
#error "Unsupported Sokol backend"
#endif

}  // namespace marker_shaders

// Vertex layout (per marker instance, will be expanded to 4 vertices)
struct MarkerVertex {
  float center[2];  // NDC position
  float size;       // Size in pixels
  float color[4];   // RGBA
  float shape;      // Shape type (0-5)
  float vertex_id;  // Corner ID (0-3)
};

struct MarkerRenderer::Impl {
  sg_pipeline pipeline = {};
  sg_bindings bindings = {};
  sg_shader shader = {};

  std::vector<MarkerVertex> vertices;
  std::vector<uint16_t> indices;

  float antialias = 1.5F;
  uint32_t marker_count = 0;
  bool initialized = false;

  static constexpr uint32_t MAX_MARKERS = 65536 / 4;  // 4 vertices per marker

  void init();
  void shutdown();
  void expandMarkerToQuad(const Marker& marker);
};

void MarkerRenderer::Impl::init() {
  if (initialized) {
    return;
  }

  // Pre-allocate vertex and index buffers
  vertices.reserve(MAX_MARKERS * 4);
  indices.reserve(MAX_MARKERS * 6);

  // Create shader
  sg_shader_desc shader_desc = {};
  shader_desc.vertex_func.source = marker_shaders::vs_source;
  shader_desc.fragment_func.source = marker_shaders::fs_source;

#if defined(SOKOL_D3D11)
  shader_desc.vertex_func.d3d11_target = "vs_4_0";
  shader_desc.fragment_func.d3d11_target = "ps_4_0";
#elif defined(SOKOL_METAL)
  shader_desc.vertex_func.entry = "_main";
  shader_desc.fragment_func.entry = "_main";
#endif

  // Uniform block for vertex shader
  shader_desc.uniform_blocks[0].stage = SG_SHADERSTAGE_VERTEX;
  shader_desc.uniform_blocks[0].size = sizeof(float) * 4;
  shader_desc.uniform_blocks[0].glsl_uniforms[0].glsl_name = "u_params";
  shader_desc.uniform_blocks[0].glsl_uniforms[0].type = SG_UNIFORMTYPE_FLOAT4;

  // Uniform block for fragment shader
  shader_desc.uniform_blocks[1].stage = SG_SHADERSTAGE_FRAGMENT;
  shader_desc.uniform_blocks[1].size = sizeof(float) * 4;
  shader_desc.uniform_blocks[1].glsl_uniforms[0].glsl_name = "u_params";
  shader_desc.uniform_blocks[1].glsl_uniforms[0].type = SG_UNIFORMTYPE_FLOAT4;

  shader_desc.label = "marker_shader";
  shader = sg_make_shader(&shader_desc);

  // Create pipeline
  sg_pipeline_desc pipeline_desc = {};
  pipeline_desc.shader = shader;

  // Vertex layout
  pipeline_desc.layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT2;  // center
  pipeline_desc.layout.attrs[1].format = SG_VERTEXFORMAT_FLOAT;   // size
  pipeline_desc.layout.attrs[2].format = SG_VERTEXFORMAT_FLOAT4;  // color
  pipeline_desc.layout.attrs[3].format = SG_VERTEXFORMAT_FLOAT;   // shape
  pipeline_desc.layout.attrs[4].format = SG_VERTEXFORMAT_FLOAT;   // vertex_id

  // Index type
  pipeline_desc.index_type = SG_INDEXTYPE_UINT16;

  // Rasterizer settings
  pipeline_desc.cull_mode = SG_CULLMODE_NONE;  // Disable face culling

  // Blend for transparency
  pipeline_desc.colors[0].blend.enabled = true;
  pipeline_desc.colors[0].blend.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA;
  pipeline_desc.colors[0].blend.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
  pipeline_desc.colors[0].blend.src_factor_alpha = SG_BLENDFACTOR_ONE;
  pipeline_desc.colors[0].blend.dst_factor_alpha = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;

  pipeline_desc.label = "marker_pipeline";
  pipeline = sg_make_pipeline(&pipeline_desc);

  // Create dynamic buffers
  sg_buffer_desc vbuf_desc = {};
  vbuf_desc.size = MAX_MARKERS * 4 * sizeof(MarkerVertex);
  vbuf_desc.usage.vertex_buffer = true;
  vbuf_desc.usage.stream_update = true;
  vbuf_desc.label = "marker_vertices";
  bindings.vertex_buffers[0] = sg_make_buffer(&vbuf_desc);

  sg_buffer_desc ibuf_desc = {};
  ibuf_desc.size = MAX_MARKERS * 6 * sizeof(uint16_t);
  ibuf_desc.usage.index_buffer = true;
  ibuf_desc.usage.stream_update = true;
  ibuf_desc.label = "marker_indices";
  bindings.index_buffer = sg_make_buffer(&ibuf_desc);

  initialized = true;
}

void MarkerRenderer::Impl::shutdown() {
  if (!initialized) {
    return;
  }

  sg_destroy_buffer(bindings.vertex_buffers[0]);
  sg_destroy_buffer(bindings.index_buffer);
  sg_destroy_pipeline(pipeline);
  sg_destroy_shader(shader);

  bindings = {};
  pipeline = {};
  shader = {};
  initialized = false;
}

void MarkerRenderer::Impl::expandMarkerToQuad(const Marker& marker) {
  if (marker_count >= MAX_MARKERS) {
    return;  // Would overflow buffers
  }

  const uint32_t base_vertex = static_cast<uint32_t>(vertices.size());

  // Add 4 vertices (corners of the quad)
  for (int i = 0; i < 4; ++i) {
    MarkerVertex v = {};
    v.center[0] = marker.x;
    v.center[1] = marker.y;
    v.size = marker.size;
    v.color[0] = marker.r;
    v.color[1] = marker.g;
    v.color[2] = marker.b;
    v.color[3] = marker.a;
    v.shape = static_cast<float>(marker.shape);
    v.vertex_id = static_cast<float>(i);
    vertices.push_back(v);
  }

  // Add 6 indices (2 triangles)
  indices.push_back(static_cast<uint16_t>(base_vertex + 0));
  indices.push_back(static_cast<uint16_t>(base_vertex + 1));
  indices.push_back(static_cast<uint16_t>(base_vertex + 2));

  indices.push_back(static_cast<uint16_t>(base_vertex + 0));
  indices.push_back(static_cast<uint16_t>(base_vertex + 2));
  indices.push_back(static_cast<uint16_t>(base_vertex + 3));

  marker_count++;
}

// MarkerRenderer public API

MarkerRenderer::MarkerRenderer() : impl_(std::make_unique<Impl>()) {
}

MarkerRenderer::~MarkerRenderer() {
  if (impl_) {
    impl_->shutdown();
  }
}

MarkerRenderer::MarkerRenderer(MarkerRenderer&&) noexcept = default;
MarkerRenderer& MarkerRenderer::operator=(MarkerRenderer&&) noexcept = default;

void MarkerRenderer::init() {
  impl_->init();
}

void MarkerRenderer::shutdown() {
  impl_->shutdown();
}

bool MarkerRenderer::isInitialized() const {
  return impl_->initialized;
}

void MarkerRenderer::setAntialias(float antialias) {
  impl_->antialias = antialias;
}

float MarkerRenderer::antialias() const {
  return impl_->antialias;
}

void MarkerRenderer::beginBatch() {
  impl_->vertices.clear();
  impl_->indices.clear();
  impl_->marker_count = 0;
}

void MarkerRenderer::addMarker(const Marker& marker) {
  impl_->expandMarkerToQuad(marker);
}

void MarkerRenderer::addMarker(float x, float y, float size, float r, float g, float b, float a,
                               MarkerShape shape) {
  Marker marker = {};
  marker.x = x;
  marker.y = y;
  marker.size = size;
  marker.r = r;
  marker.g = g;
  marker.b = b;
  marker.a = a;
  marker.shape = shape;
  addMarker(marker);
}

void MarkerRenderer::addMarker(float x, float y, float size, const Color& color,
                               MarkerShape shape) {
  addMarker(x, y, size, color.r, color.g, color.b, color.a, shape);
}

void MarkerRenderer::draw(int canvas_width, int canvas_height) {
  if (!impl_->initialized || impl_->marker_count == 0) {
    return;
  }

  // Update vertex buffer
  sg_range vrange{};
  vrange.ptr = impl_->vertices.data();
  vrange.size = impl_->vertices.size() * sizeof(MarkerVertex);
  sg_update_buffer(impl_->bindings.vertex_buffers[0], &vrange);

  // Update index buffer
  sg_range irange{};
  irange.ptr = impl_->indices.data();
  irange.size = impl_->indices.size() * sizeof(uint16_t);
  sg_update_buffer(impl_->bindings.index_buffer, &irange);

  // Set uniforms
  float params[4] = { static_cast<float>(canvas_width), static_cast<float>(canvas_height),
                      impl_->antialias, 0.0F };

  sg_range params_range{};
  params_range.ptr = params;
  params_range.size = sizeof(params);

  // Draw
  sg_apply_pipeline(impl_->pipeline);
  sg_apply_bindings(&impl_->bindings);
  sg_apply_uniforms(0, &params_range);  // Vertex shader uniforms
  sg_apply_uniforms(1, &params_range);  // Fragment shader uniforms
  sg_draw(0, static_cast<int>(impl_->indices.size()), 1);
}

uint32_t MarkerRenderer::markerCount() const {
  return impl_->marker_count;
}

}  // namespace splot
