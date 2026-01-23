/**
 * @file text_renderer.cpp
 * @brief TextRenderer implementation using sokol_fontstash
 */

#include "splot/text_renderer.h"

// Disable warnings for third-party headers
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4100)  // unreferenced formal parameter
#pragma warning(disable : 4244)  // conversion, possible loss of data
#pragma warning(disable : 4245)  // signed/unsigned mismatch in initialization
#pragma warning(disable : 4267)  // conversion from size_t, possible loss of data
#pragma warning(disable : 4456)  // declaration hides previous local declaration
#pragma warning(disable : 4457)  // declaration hides function parameter
#pragma warning(disable : 4701)  // potentially uninitialized local variable
#pragma warning(disable : 4702)  // unreachable code
#pragma warning(disable : 4706)  // assignment within conditional expression
#endif

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wold-style-cast"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wcast-align"
#pragma GCC diagnostic ignored "-Wdouble-promotion"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wnull-dereference"
#pragma GCC diagnostic ignored "-Wfloat-conversion"
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic ignored "-Wuseless-cast"
#pragma GCC diagnostic ignored "-Wduplicated-branches"
#endif
#endif

// Must include Sokol headers before fontstash
#include "sokol_gfx.h"

// sokol_gl is required by sokol_fontstash - define implementation
#define SOKOL_GL_IMPL
#include "sokol_gl.h"

// Fontstash headers - define implementation
#define FONTSTASH_IMPLEMENTATION
#include "fontstash.h"

#define SOKOL_FONTSTASH_IMPL
#include "sokol_fontstash.h"

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

#ifdef _MSC_VER
#pragma warning(pop)
#endif

// Embedded font
#include "fonts/roboto_regular.h"

#include <cassert>

namespace splot {

struct TextRenderer::Impl {
  FONScontext* fons_context = nullptr;
  int font_normal = FONS_INVALID;
  bool initialized = false;
};

TextRenderer::TextRenderer() : impl_(std::make_unique<Impl>()) {
}

TextRenderer::~TextRenderer() {
  shutdown();
}

TextRenderer::TextRenderer(TextRenderer&&) noexcept = default;
TextRenderer& TextRenderer::operator=(TextRenderer&&) noexcept = default;

void TextRenderer::init() {
  if (impl_->initialized) {
    return;
  }

  // Initialize sokol_gl (required for fontstash)
  sgl_desc_t sgl_desc = {};
  sgl_setup(&sgl_desc);

  // Create fontstash context with larger atlas for HD rendering
  // 2048x2048 provides better glyph quality at high resolutions
  sfons_desc_t sfons_desc = {};
  sfons_desc.width = 2048;
  sfons_desc.height = 2048;
  impl_->fons_context = sfons_create(&sfons_desc);
  assert(impl_->fons_context);

  // Load embedded font
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast) - fontstash API requires non-const
  impl_->font_normal = fonsAddFontMem(impl_->fons_context, "roboto",
                                      const_cast<unsigned char*>(fonts::roboto_regular_ttf),
                                      static_cast<int>(fonts::roboto_regular_ttf_len),
                                      0  // Don't free - it's static data
  );
  assert(impl_->font_normal != FONS_INVALID);

  impl_->initialized = true;
}

void TextRenderer::shutdown() {
  if (!impl_ || !impl_->initialized) {
    return;
  }

  if (impl_->fons_context != nullptr) {
    sfons_destroy(impl_->fons_context);
    impl_->fons_context = nullptr;
  }

  sgl_shutdown();
  impl_->initialized = false;
}

bool TextRenderer::isInitialized() const {
  return impl_->initialized;
}

void TextRenderer::beginFrame(int canvas_width, int canvas_height) {
  if (!impl_->initialized) {
    return;
  }

  // Set up projection matrix for text rendering
  // This must be called before any drawText() calls in the frame
  sgl_defaults();
  sgl_matrix_mode_projection();
  sgl_ortho(0.0F, static_cast<float>(canvas_width), static_cast<float>(canvas_height), 0.0F, -1.0F,
            1.0F);
}

void TextRenderer::drawText(const char* text, float x, float y, float font_size, const Color& color,
                            TextAlign align, TextBaseline baseline) {
  if (!impl_->initialized || text == nullptr || text[0] == '\0') {
    return;
  }

  fonsClearState(impl_->fons_context);
  fonsSetFont(impl_->fons_context, impl_->font_normal);
  fonsSetSize(impl_->fons_context, font_size);

  // Convert Color to fontstash color (ABGR)
  uint32_t rgba = color.toUint32();
  auto r = static_cast<unsigned char>((rgba >> 24U) & 0xFFU);
  auto g = static_cast<unsigned char>((rgba >> 16U) & 0xFFU);
  auto b = static_cast<unsigned char>((rgba >> 8U) & 0xFFU);
  auto a = static_cast<unsigned char>(rgba & 0xFFU);
  fonsSetColor(impl_->fons_context, sfons_rgba(r, g, b, a));

  // Set alignment
  unsigned int fons_align = 0;
  switch (align) {
    case TextAlign::LEFT:
      fons_align |= FONS_ALIGN_LEFT;
      break;
    case TextAlign::CENTER:
      fons_align |= FONS_ALIGN_CENTER;
      break;
    case TextAlign::RIGHT:
      fons_align |= FONS_ALIGN_RIGHT;
      break;
  }
  switch (baseline) {
    case TextBaseline::TOP:
      fons_align |= FONS_ALIGN_TOP;
      break;
    case TextBaseline::MIDDLE:
      fons_align |= FONS_ALIGN_MIDDLE;
      break;
    case TextBaseline::BOTTOM:
      fons_align |= FONS_ALIGN_BOTTOM;
      break;
  }
  fonsSetAlign(impl_->fons_context, static_cast<int>(fons_align));

  fonsDrawText(impl_->fons_context, x, y, text, nullptr);
}

float TextRenderer::textWidth(const char* text, float font_size) {
  if (!impl_->initialized || text == nullptr || text[0] == '\0') {
    return 0.0F;
  }

  fonsClearState(impl_->fons_context);
  fonsSetFont(impl_->fons_context, impl_->font_normal);
  fonsSetSize(impl_->fons_context, font_size);

  return fonsTextBounds(impl_->fons_context, 0, 0, text, nullptr, nullptr);
}

void TextRenderer::flush(int /*canvas_width*/, int /*canvas_height*/) {
  if (!impl_->initialized) {
    return;
  }

  sfons_flush(impl_->fons_context);
  sgl_draw();
}

}  // namespace splot
