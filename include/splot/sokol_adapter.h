/**
 * @file sokol_adapter.h
 * @brief Adapters to convert Sokol events to splot events
 *
 * Converts sokol_app.h event structures to backend-agnostic splot event structures.
 */

#pragma once

#include "input_events.h"

// Forward declare sokol types to avoid including sokol_app.h in this header
struct sapp_event;

namespace splot {

class PlotArea;  // Forward declaration

namespace adapters {

/**
 * @brief Convert Sokol scroll event to splot ScrollEvent
 * @param e Sokol event (must be SAPP_EVENTTYPE_MOUSE_SCROLL)
 * @return splot ScrollEvent
 */
ScrollEvent fromSokol(const sapp_event* e);

/**
 * @brief Convert Sokol mouse button event to splot MouseButtonEvent
 * @param e Sokol event (must be SAPP_EVENTTYPE_MOUSE_DOWN or MOUSE_UP)
 * @return splot MouseButtonEvent
 */
MouseButtonEvent mouseButtonFromSokol(const sapp_event* e);

/**
 * @brief Convert Sokol mouse move event to splot MouseMoveEvent
 * @param e Sokol event (must be SAPP_EVENTTYPE_MOUSE_MOVE)
 * @return splot MouseMoveEvent
 */
MouseMoveEvent mouseMoveFromSokol(const sapp_event* e);

/**
 * @brief Convert Sokol key event to splot KeyEvent
 * @param e Sokol event (must be SAPP_EVENTTYPE_KEY_DOWN or KEY_UP)
 * @return splot KeyEvent
 */
KeyEvent keyFromSokol(const sapp_event* e);

/**
 * @brief Apply scissor clipping to a PlotArea's plot region
 *
 * Use this before rendering content that should be clipped to the plot area
 * (curves, grid, markers, etc.). Call clearPlotAreaClip() after to reset.
 *
 * @param area The PlotArea defining the clip region
 */
void applyPlotAreaClip(const PlotArea& area);

/**
 * @brief Clear scissor clipping, allowing full-canvas rendering
 *
 * Use this after rendering clipped content, before rendering text labels
 * or other elements that should appear in the margins.
 *
 * @param canvas_width Canvas width in pixels
 * @param canvas_height Canvas height in pixels
 */
void clearPlotAreaClip(int canvas_width, int canvas_height);

}  // namespace adapters
}  // namespace splot
