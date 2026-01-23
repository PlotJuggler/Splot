/**
 * @file line_renderer.cpp
 * @brief LineRenderer implementation using Sokol GFX
 *
 * Implements GPU-expanded quads with fragment shader distance-based
 * antialiasing (Datoviz technique).
 */

#include "splot/line_renderer.h"

#include "sokol_gfx.h"
#include "sokol_app.h"
#include "sokol_log.h"

#include <cassert>
#include <cmath>
#include <vector>

namespace splot {

// Shader sources for different backends
namespace line_shaders {

// Uniform block structure (must match all shader backends)
struct Uniforms {
  float resolution[2];  // Framebuffer size
  float antialias;      // AA width in pixels
  int linecap;          // Cap style enum
};

#if defined(SOKOL_GLCORE)
// OpenGL 3.3 Core Profile
static const char* vs_source = R"(
#version 330
layout(location=0) in vec2 a_p0;
layout(location=1) in vec2 a_p1;
layout(location=2) in vec4 a_color;
layout(location=3) in float a_linewidth;
layout(location=4) in float a_vertex_id;

uniform vec4 u_params;   // resolution.xy, antialias, linecap

out vec2 v_uv;
out vec4 v_color;
out float v_linewidth;
out float v_length;

void main() {
    vec2 resolution = u_params.xy;
    float antialias = u_params.z;

    // Convert to pixel coordinates
    vec2 p0_px = (a_p0 * 0.5 + 0.5) * resolution;
    vec2 p1_px = (a_p1 * 0.5 + 0.5) * resolution;

    // Line vector and length
    vec2 line = p1_px - p0_px;
    float len = length(line);

    // Handle zero-length lines (render as point)
    vec2 dir, perp;
    if (len < 0.001) {
        len = 0.0;
        dir = vec2(1.0, 0.0);
        perp = vec2(0.0, 1.0);
    } else {
        dir = line / len;
        perp = vec2(-dir.y, dir.x);
    }

    // Total width including AA margin
    float halfWidth = a_linewidth * 0.5 + antialias;
    float cap = halfWidth;  // Cap extension

    // Position based on vertex_id
    vec2 pos_px;
    float u, v;
    int vid = int(a_vertex_id + 0.5);

    if (vid == 0) {
        pos_px = p0_px - perp * halfWidth - dir * cap;
        u = -cap; v = -halfWidth;
    } else if (vid == 1) {
        pos_px = p0_px + perp * halfWidth - dir * cap;
        u = -cap; v = halfWidth;
    } else if (vid == 2) {
        pos_px = p1_px + perp * halfWidth + dir * cap;
        u = len + cap; v = halfWidth;
    } else {
        pos_px = p1_px - perp * halfWidth + dir * cap;
        u = len + cap; v = -halfWidth;
    }

    // Convert back to NDC
    vec2 ndc = (pos_px / resolution) * 2.0 - 1.0;
    gl_Position = vec4(ndc, 0.0, 1.0);

    v_uv = vec2(u, v);
    v_color = a_color;
    v_linewidth = a_linewidth;
    v_length = len;
}
)";

static const char* fs_source = R"(
#version 330
in vec2 v_uv;
in vec4 v_color;
in float v_linewidth;
in float v_length;

uniform vec4 u_params;   // resolution.xy, antialias, linecap

out vec4 frag_color;

void main() {
    float antialias = u_params.z;
    int linecap = int(u_params.w + 0.5);
    float halfWidth = v_linewidth * 0.5;

    float dist;

    // v_uv.x: position along line (0 = p0, v_length = p1)
    // v_uv.y: perpendicular distance from center

    if (linecap == 1) {  // Round
        if (v_uv.x < 0.0) {
            dist = length(v_uv);
        } else if (v_uv.x > v_length) {
            dist = length(vec2(v_uv.x - v_length, v_uv.y));
        } else {
            dist = abs(v_uv.y);
        }
    } else if (linecap == 4) {  // Square
        if (v_uv.x < -halfWidth) {
            dist = length(vec2(v_uv.x + halfWidth, v_uv.y));
        } else if (v_uv.x > v_length + halfWidth) {
            dist = length(vec2(v_uv.x - v_length - halfWidth, v_uv.y));
        } else {
            dist = abs(v_uv.y);
        }
    } else if (linecap == 5) {  // Butt
        if (v_uv.x < 0.0 || v_uv.x > v_length) {
            dist = halfWidth + antialias * 2.0;  // Outside
        } else {
            dist = abs(v_uv.y);
        }
    } else {  // None (0)
        if (v_uv.x < 0.0 || v_uv.x > v_length) {
            discard;
        }
        dist = abs(v_uv.y);
    }

    // Gaussian AA
    float alpha = 1.0;
    if (dist > halfWidth) {
        float d = (dist - halfWidth) / antialias;
        alpha = exp(-d * d);
    }

    if (alpha < 0.01) {
        discard;
    }

    frag_color = vec4(v_color.rgb, v_color.a * alpha);
}
)";

#elif defined(SOKOL_GLES3)
// OpenGL ES 3.0 / WebGL2
// NOTE: #version MUST be on line 1 (no leading newline in raw string)
static const char* vs_source = R"(#version 300 es
layout(location=0) in vec2 a_p0;
layout(location=1) in vec2 a_p1;
layout(location=2) in vec4 a_color;
layout(location=3) in float a_linewidth;
layout(location=4) in float a_vertex_id;

uniform vec4 u_params;

out vec2 v_uv;
out vec4 v_color;
out float v_linewidth;
out float v_length;

void main() {
    vec2 resolution = u_params.xy;
    float antialias = u_params.z;

    vec2 p0_px = (a_p0 * 0.5 + 0.5) * resolution;
    vec2 p1_px = (a_p1 * 0.5 + 0.5) * resolution;

    vec2 line = p1_px - p0_px;
    float len = length(line);

    vec2 dir, perp;
    if (len < 0.001) {
        len = 0.0;
        dir = vec2(1.0, 0.0);
        perp = vec2(0.0, 1.0);
    } else {
        dir = line / len;
        perp = vec2(-dir.y, dir.x);
    }

    float halfWidth = a_linewidth * 0.5 + antialias;
    float cap = halfWidth;

    vec2 pos_px;
    float u, v;
    int vid = int(a_vertex_id + 0.5);

    if (vid == 0) {
        pos_px = p0_px - perp * halfWidth - dir * cap;
        u = -cap; v = -halfWidth;
    } else if (vid == 1) {
        pos_px = p0_px + perp * halfWidth - dir * cap;
        u = -cap; v = halfWidth;
    } else if (vid == 2) {
        pos_px = p1_px + perp * halfWidth + dir * cap;
        u = len + cap; v = halfWidth;
    } else {
        pos_px = p1_px - perp * halfWidth + dir * cap;
        u = len + cap; v = -halfWidth;
    }

    vec2 ndc = (pos_px / resolution) * 2.0 - 1.0;
    gl_Position = vec4(ndc, 0.0, 1.0);

    v_uv = vec2(u, v);
    v_color = a_color;
    v_linewidth = a_linewidth;
    v_length = len;
}
)";

static const char* fs_source = R"(#version 300 es
precision highp float;

in vec2 v_uv;
in vec4 v_color;
in float v_linewidth;
in float v_length;

uniform vec4 u_params;

out vec4 frag_color;

void main() {
    float antialias = u_params.z;
    int linecap = int(u_params.w + 0.5);
    float halfWidth = v_linewidth * 0.5;

    float dist;

    if (linecap == 1) {
        if (v_uv.x < 0.0) {
            dist = length(v_uv);
        } else if (v_uv.x > v_length) {
            dist = length(vec2(v_uv.x - v_length, v_uv.y));
        } else {
            dist = abs(v_uv.y);
        }
    } else if (linecap == 4) {
        if (v_uv.x < -halfWidth) {
            dist = length(vec2(v_uv.x + halfWidth, v_uv.y));
        } else if (v_uv.x > v_length + halfWidth) {
            dist = length(vec2(v_uv.x - v_length - halfWidth, v_uv.y));
        } else {
            dist = abs(v_uv.y);
        }
    } else if (linecap == 5) {
        if (v_uv.x < 0.0 || v_uv.x > v_length) {
            dist = halfWidth + antialias * 2.0;
        } else {
            dist = abs(v_uv.y);
        }
    } else {
        if (v_uv.x < 0.0 || v_uv.x > v_length) {
            discard;
        }
        dist = abs(v_uv.y);
    }

    float alpha = 1.0;
    if (dist > halfWidth) {
        float d = (dist - halfWidth) / antialias;
        alpha = exp(-d * d);
    }

    if (alpha < 0.01) {
        discard;
    }

    frag_color = vec4(v_color.rgb, v_color.a * alpha);
}
)";

#elif defined(SOKOL_METAL)
// Metal Shading Language
static const char* vs_source = R"(
#include <metal_stdlib>
using namespace metal;

struct vs_in {
    float2 p0 [[attribute(0)]];
    float2 p1 [[attribute(1)]];
    float4 color [[attribute(2)]];
    float linewidth [[attribute(3)]];
    float vertex_id [[attribute(4)]];
};

struct vs_out {
    float4 position [[position]];
    float2 uv;
    float4 color;
    float linewidth;
    float len;
};

struct vs_params {
    float4 params;  // resolution.xy, antialias, linecap
};

vertex vs_out _main(vs_in in [[stage_in]], constant vs_params& params [[buffer(0)]]) {
    vs_out out;

    float2 resolution = params.params.xy;
    float antialias = params.params.z;

    float2 p0_px = (in.p0 * 0.5 + 0.5) * resolution;
    float2 p1_px = (in.p1 * 0.5 + 0.5) * resolution;

    float2 line = p1_px - p0_px;
    float len = length(line);

    float2 dir, perp;
    if (len < 0.001) {
        len = 0.0;
        dir = float2(1.0, 0.0);
        perp = float2(0.0, 1.0);
    } else {
        dir = line / len;
        perp = float2(-dir.y, dir.x);
    }

    float halfWidth = in.linewidth * 0.5 + antialias;
    float cap = halfWidth;

    float2 pos_px;
    float u, v;
    int vid = int(in.vertex_id + 0.5);

    if (vid == 0) {
        pos_px = p0_px - perp * halfWidth - dir * cap;
        u = -cap; v = -halfWidth;
    } else if (vid == 1) {
        pos_px = p0_px + perp * halfWidth - dir * cap;
        u = -cap; v = halfWidth;
    } else if (vid == 2) {
        pos_px = p1_px + perp * halfWidth + dir * cap;
        u = len + cap; v = halfWidth;
    } else {
        pos_px = p1_px - perp * halfWidth + dir * cap;
        u = len + cap; v = -halfWidth;
    }

    float2 ndc = (pos_px / resolution) * 2.0 - 1.0;
    out.position = float4(ndc, 0.0, 1.0);

    out.uv = float2(u, v);
    out.color = in.color;
    out.linewidth = in.linewidth;
    out.len = len;

    return out;
}
)";

static const char* fs_source = R"(
#include <metal_stdlib>
using namespace metal;

struct fs_in {
    float2 uv;
    float4 color;
    float linewidth;
    float len;
};

struct fs_params {
    float4 params;  // resolution.xy, antialias, linecap
};

fragment float4 _main(fs_in in [[stage_in]], constant fs_params& params [[buffer(0)]]) {
    float antialias = params.params.z;
    int linecap = int(params.params.w + 0.5);
    float halfWidth = in.linewidth * 0.5;

    float dist;

    if (linecap == 1) {
        if (in.uv.x < 0.0) {
            dist = length(in.uv);
        } else if (in.uv.x > in.len) {
            dist = length(float2(in.uv.x - in.len, in.uv.y));
        } else {
            dist = abs(in.uv.y);
        }
    } else if (linecap == 4) {
        if (in.uv.x < -halfWidth) {
            dist = length(float2(in.uv.x + halfWidth, in.uv.y));
        } else if (in.uv.x > in.len + halfWidth) {
            dist = length(float2(in.uv.x - in.len - halfWidth, in.uv.y));
        } else {
            dist = abs(in.uv.y);
        }
    } else if (linecap == 5) {
        if (in.uv.x < 0.0 || in.uv.x > in.len) {
            dist = halfWidth + antialias * 2.0;
        } else {
            dist = abs(in.uv.y);
        }
    } else {
        if (in.uv.x < 0.0 || in.uv.x > in.len) {
            discard_fragment();
        }
        dist = abs(in.uv.y);
    }

    float alpha = 1.0;
    if (dist > halfWidth) {
        float d = (dist - halfWidth) / antialias;
        alpha = exp(-d * d);
    }

    if (alpha < 0.01) {
        discard_fragment();
    }

    return float4(in.color.rgb, in.color.a * alpha);
}
)";

#elif defined(SOKOL_D3D11)
// HLSL for Direct3D 11
static const char* vs_source = R"(
cbuffer vs_params : register(b0) {
    float4 params;  // resolution.xy, antialias, linecap
};

struct vs_in {
    float2 p0 : TEXCOORD0;
    float2 p1 : TEXCOORD1;
    float4 color : TEXCOORD2;
    float linewidth : TEXCOORD3;
    float vertex_id : TEXCOORD4;
};

struct vs_out {
    float2 uv : TEXCOORD0;
    float4 color : TEXCOORD1;
    float linewidth : TEXCOORD2;
    float len : TEXCOORD3;
    float4 position : SV_Position;
};

vs_out main(vs_in inp) {
    vs_out outp;

    float2 resolution = params.xy;
    float antialias = params.z;

    float2 p0_px = (inp.p0 * 0.5 + 0.5) * resolution;
    float2 p1_px = (inp.p1 * 0.5 + 0.5) * resolution;

    float2 line = p1_px - p0_px;
    float len = length(line);

    float2 dir, perp;
    if (len < 0.001) {
        len = 0.0;
        dir = float2(1.0, 0.0);
        perp = float2(0.0, 1.0);
    } else {
        dir = line / len;
        perp = float2(-dir.y, dir.x);
    }

    float halfWidth = inp.linewidth * 0.5 + antialias;
    float cap = halfWidth;

    float2 pos_px;
    float u, v;
    int vid = (int)(inp.vertex_id + 0.5);

    if (vid == 0) {
        pos_px = p0_px - perp * halfWidth - dir * cap;
        u = -cap; v = -halfWidth;
    } else if (vid == 1) {
        pos_px = p0_px + perp * halfWidth - dir * cap;
        u = -cap; v = halfWidth;
    } else if (vid == 2) {
        pos_px = p1_px + perp * halfWidth + dir * cap;
        u = len + cap; v = halfWidth;
    } else {
        pos_px = p1_px - perp * halfWidth + dir * cap;
        u = len + cap; v = -halfWidth;
    }

    float2 ndc = (pos_px / resolution) * 2.0 - 1.0;
    outp.position = float4(ndc, 0.0, 1.0);

    outp.uv = float2(u, v);
    outp.color = inp.color;
    outp.linewidth = inp.linewidth;
    outp.len = len;

    return outp;
}
)";

static const char* fs_source = R"(
cbuffer fs_params : register(b0) {
    float4 params;  // resolution.xy, antialias, linecap
};

struct fs_in {
    float2 uv : TEXCOORD0;
    float4 color : TEXCOORD1;
    float linewidth : TEXCOORD2;
    float len : TEXCOORD3;
};

float4 main(fs_in inp) : SV_Target {
    float antialias = params.z;
    int linecap = (int)(params.w + 0.5);
    float halfWidth = inp.linewidth * 0.5;

    float dist;

    if (linecap == 1) {
        if (inp.uv.x < 0.0) {
            dist = length(inp.uv);
        } else if (inp.uv.x > inp.len) {
            dist = length(float2(inp.uv.x - inp.len, inp.uv.y));
        } else {
            dist = abs(inp.uv.y);
        }
    } else if (linecap == 4) {
        if (inp.uv.x < -halfWidth) {
            dist = length(float2(inp.uv.x + halfWidth, inp.uv.y));
        } else if (inp.uv.x > inp.len + halfWidth) {
            dist = length(float2(inp.uv.x - inp.len - halfWidth, inp.uv.y));
        } else {
            dist = abs(inp.uv.y);
        }
    } else if (linecap == 5) {
        if (inp.uv.x < 0.0 || inp.uv.x > inp.len) {
            dist = halfWidth + antialias * 2.0;
        } else {
            dist = abs(inp.uv.y);
        }
    } else {
        if (inp.uv.x < 0.0 || inp.uv.x > inp.len) {
            discard;
        }
        dist = abs(inp.uv.y);
    }

    float alpha = 1.0;
    if (dist > halfWidth) {
        float d = (dist - halfWidth) / antialias;
        alpha = exp(-d * d);
    }

    if (alpha < 0.01) {
        discard;
    }

    return float4(inp.color.rgb, inp.color.a * alpha);
}
)";

#else
#error "Unknown Sokol backend"
#endif

}  // namespace line_shaders

// Internal vertex structure (11 floats = 44 bytes)
struct LineVertex {
  float p0_x, p0_y;  // Start point (NDC)
  float p1_x, p1_y;  // End point (NDC)
  float r, g, b, a;  // Color
  float linewidth;   // Pixels
  float vertex_id;   // 0-3 corner ID
};

// GPU buffer size per draw call (4 vertices + 6 indices per segment).
// Data exceeding this is automatically split into multiple draw calls.
static constexpr uint32_t MAX_SEGMENTS = 100000;
static constexpr uint32_t MAX_VERTICES = MAX_SEGMENTS * 4;
static constexpr uint32_t MAX_INDICES = MAX_SEGMENTS * 6;

struct LineRenderer::Impl {
  bool initialized = false;
  LineCap lineCap = LineCap::NoCap;  // Default: no caps for plotting
  float antialias = 0.5F;            // AA falloff width in pixels

  // Sokol resources
  sg_shader shader{};
  sg_pipeline pipeline{};
  sg_bindings bindings{};
  sg_buffer vertexBuffer{};
  sg_buffer indexBuffer{};

  // Staging buffer (indices are generated in draw() for chunked rendering)
  std::vector<LineVertex> stagedVertices;
  uint32_t segmentCount = 0;

  void createPipeline() {
    sg_shader_desc shd_desc{};

    shd_desc.vertex_func.source = line_shaders::vs_source;
    shd_desc.fragment_func.source = line_shaders::fs_source;

#if defined(SOKOL_D3D11)
    shd_desc.vertex_func.d3d11_target = "vs_4_0";
    shd_desc.fragment_func.d3d11_target = "ps_4_0";
#elif defined(SOKOL_METAL)
    shd_desc.vertex_func.entry = "_main";
    shd_desc.fragment_func.entry = "_main";
#endif

    // Uniform block for vertex shader
    shd_desc.uniform_blocks[0].stage = SG_SHADERSTAGE_VERTEX;
    shd_desc.uniform_blocks[0].size = sizeof(float) * 4;
    shd_desc.uniform_blocks[0].glsl_uniforms[0].glsl_name = "u_params";
    shd_desc.uniform_blocks[0].glsl_uniforms[0].type = SG_UNIFORMTYPE_FLOAT4;

    // Uniform block for fragment shader (same params)
    shd_desc.uniform_blocks[1].stage = SG_SHADERSTAGE_FRAGMENT;
    shd_desc.uniform_blocks[1].size = sizeof(float) * 4;
    shd_desc.uniform_blocks[1].glsl_uniforms[0].glsl_name = "u_params";
    shd_desc.uniform_blocks[1].glsl_uniforms[0].type = SG_UNIFORMTYPE_FLOAT4;

    shader = sg_make_shader(&shd_desc);

    // Pipeline description
    sg_pipeline_desc pip_desc{};
    pip_desc.shader = shader;
    pip_desc.layout.attrs[0].format = SG_VERTEXFORMAT_FLOAT2;  // p0
    pip_desc.layout.attrs[1].format = SG_VERTEXFORMAT_FLOAT2;  // p1
    pip_desc.layout.attrs[2].format = SG_VERTEXFORMAT_FLOAT4;  // color
    pip_desc.layout.attrs[3].format = SG_VERTEXFORMAT_FLOAT;   // linewidth
    pip_desc.layout.attrs[4].format = SG_VERTEXFORMAT_FLOAT;   // vertex_id
    pip_desc.primitive_type = SG_PRIMITIVETYPE_TRIANGLES;
    pip_desc.index_type = SG_INDEXTYPE_UINT32;
    pip_desc.colors[0].blend.enabled = true;
    pip_desc.colors[0].blend.src_factor_rgb = SG_BLENDFACTOR_SRC_ALPHA;
    pip_desc.colors[0].blend.dst_factor_rgb = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    pip_desc.colors[0].blend.src_factor_alpha = SG_BLENDFACTOR_ONE;
    pip_desc.colors[0].blend.dst_factor_alpha = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    pip_desc.label = "splot-line-pipeline";

    pipeline = sg_make_pipeline(&pip_desc);
  }

  void createBuffers() {
    // Dynamic vertex buffer
    sg_buffer_desc vbuf_desc{};
    vbuf_desc.size = MAX_VERTICES * sizeof(LineVertex);
    vbuf_desc.usage.vertex_buffer = true;
    vbuf_desc.usage.stream_update = true;
    vbuf_desc.label = "splot-line-vertices";
    vertexBuffer = sg_make_buffer(&vbuf_desc);

    // Dynamic index buffer (uint32 for >65K vertices)
    sg_buffer_desc ibuf_desc{};
    ibuf_desc.size = MAX_INDICES * sizeof(uint32_t);
    ibuf_desc.usage.index_buffer = true;
    ibuf_desc.usage.stream_update = true;
    ibuf_desc.label = "splot-line-indices";
    indexBuffer = sg_make_buffer(&ibuf_desc);

    bindings.vertex_buffers[0] = vertexBuffer;
    bindings.index_buffer = indexBuffer;

    stagedVertices.reserve(MAX_VERTICES);
  }

  void addSegmentInternal(float x0, float y0, float x1, float y1, float r, float g, float b,
                          float a, float width) {
    // Add 4 vertices (quad corners) per segment
    for (int i = 0; i < 4; ++i) {
      LineVertex v;
      v.p0_x = x0;
      v.p0_y = y0;
      v.p1_x = x1;
      v.p1_y = y1;
      v.r = r;
      v.g = g;
      v.b = b;
      v.a = a;
      v.linewidth = width;
      v.vertex_id = static_cast<float>(i);
      stagedVertices.push_back(v);
    }

    // Indices are generated in draw() to support chunked rendering
    ++segmentCount;
  }
};

LineRenderer::LineRenderer() : impl_(std::make_unique<Impl>()) {
}

LineRenderer::~LineRenderer() {
  if (impl_ && impl_->initialized) {
    shutdown();
  }
}

LineRenderer::LineRenderer(LineRenderer&&) noexcept = default;
LineRenderer& LineRenderer::operator=(LineRenderer&&) noexcept = default;

void LineRenderer::init() {
  if (impl_->initialized) {
    return;
  }

  impl_->createPipeline();
  impl_->createBuffers();
  impl_->initialized = true;
}

void LineRenderer::shutdown() {
  if (!impl_->initialized) {
    return;
  }

  sg_destroy_buffer(impl_->indexBuffer);
  sg_destroy_buffer(impl_->vertexBuffer);
  sg_destroy_pipeline(impl_->pipeline);
  sg_destroy_shader(impl_->shader);

  impl_->initialized = false;
}

bool LineRenderer::isInitialized() const {
  return impl_->initialized;
}

void LineRenderer::setLineCap(LineCap cap) {
  impl_->lineCap = cap;
}

LineCap LineRenderer::lineCap() const {
  return impl_->lineCap;
}

void LineRenderer::setAntialias(float antialias) {
  // Clamp to minimum to prevent division by zero in shader
  impl_->antialias = std::fmax(antialias, 0.001f);
}

float LineRenderer::antialias() const {
  return impl_->antialias;
}

void LineRenderer::beginBatch() {
  impl_->stagedVertices.clear();
  impl_->segmentCount = 0;
}

void LineRenderer::addSegment(const LineSegment& segment) {
  impl_->addSegmentInternal(segment.x0, segment.y0, segment.x1, segment.y1, segment.r, segment.g,
                            segment.b, segment.a, segment.width);
}

void LineRenderer::addSegment(float x0, float y0, float x1, float y1, float r, float g, float b,
                              float a, float width) {
  impl_->addSegmentInternal(x0, y0, x1, y1, r, g, b, a, width);
}

void LineRenderer::addLineStrip(const float* points, uint32_t pointCount, float r, float g, float b,
                                float a, float width) {
  if (pointCount < 2) {
    return;
  }

  for (uint32_t i = 0; i < pointCount - 1; ++i) {
    float x0 = points[i * 2];
    float y0 = points[i * 2 + 1];
    float x1 = points[(i + 1) * 2];
    float y1 = points[(i + 1) * 2 + 1];
    impl_->addSegmentInternal(x0, y0, x1, y1, r, g, b, a, width);
  }
}

void LineRenderer::addSegment(float x0, float y0, float x1, float y1, const Color& color,
                              float width) {
  impl_->addSegmentInternal(x0, y0, x1, y1, color.r, color.g, color.b, color.a, width);
}

void LineRenderer::addLineStrip(const float* points, uint32_t pointCount, const Color& color,
                                float width) {
  addLineStrip(points, pointCount, color.r, color.g, color.b, color.a, width);
}

void LineRenderer::draw(int canvas_width, int canvas_height) {
  if (impl_->stagedVertices.empty()) {
    return;
  }

  assert(impl_->initialized && "LineRenderer not initialized");

  // Set up uniforms (same for all chunks)
  float params[4] = { static_cast<float>(canvas_width), static_cast<float>(canvas_height),
                      impl_->antialias, static_cast<float>(static_cast<int>(impl_->lineCap)) };
  sg_range params_range{ params, sizeof(params) };

  // Process in chunks of MAX_SEGMENTS to fit the GPU buffer
  uint32_t total_segments = impl_->segmentCount;
  uint32_t offset = 0;

  while (offset < total_segments) {
    uint32_t chunk_segments = std::min(MAX_SEGMENTS, total_segments - offset);
    uint32_t chunk_vertices = chunk_segments * 4;
    uint32_t chunk_indices = chunk_segments * 6;

    // Upload vertex chunk
    sg_range vrange{};
    vrange.ptr = impl_->stagedVertices.data() + offset * 4;
    vrange.size = chunk_vertices * sizeof(LineVertex);
    sg_update_buffer(impl_->vertexBuffer, &vrange);

    // Rebuild index buffer for this chunk (indices must be relative to 0)
    // Each segment: base+0, base+1, base+2, base+2, base+3, base+0
    std::vector<uint32_t> chunk_idx(chunk_indices);
    for (uint32_t s = 0; s < chunk_segments; ++s) {
      uint32_t base = s * 4;
      uint32_t i = s * 6;
      chunk_idx[i + 0] = base + 0;
      chunk_idx[i + 1] = base + 1;
      chunk_idx[i + 2] = base + 2;
      chunk_idx[i + 3] = base + 2;
      chunk_idx[i + 4] = base + 3;
      chunk_idx[i + 5] = base + 0;
    }

    sg_range irange{};
    irange.ptr = chunk_idx.data();
    irange.size = chunk_indices * sizeof(uint32_t);
    sg_update_buffer(impl_->indexBuffer, &irange);

    // Draw this chunk
    sg_apply_pipeline(impl_->pipeline);
    sg_apply_bindings(&impl_->bindings);
    sg_apply_uniforms(0, &params_range);
    sg_apply_uniforms(1, &params_range);
    sg_draw(0, static_cast<int>(chunk_indices), 1);

    offset += chunk_segments;
  }

  // Clear for next batch
  impl_->stagedVertices.clear();
  impl_->segmentCount = 0;
}

uint32_t LineRenderer::segmentCount() const {
  return impl_->segmentCount;
}

}  // namespace splot
