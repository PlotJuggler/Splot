/**
 * @file sokol_impl_stub.cpp
 * @brief Provides Sokol implementation symbols for unit tests
 *
 * Tests that link against the full splot library need Sokol symbols to be defined.
 * This file provides those symbols by including Sokol with SOKOL_IMPL.
 */

#if defined(__linux__)
#define SOKOL_GLCORE
#elif defined(__APPLE__)
#define SOKOL_METAL
#elif defined(_WIN32)
#define SOKOL_D3D11
#endif

#define SOKOL_GFX_IMPL
#include "sokol_gfx.h"
