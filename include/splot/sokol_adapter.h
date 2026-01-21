/**
 * @file sokol_adapter.h
 * @brief Adapters to convert Sokol events to splot events
 *
 * Converts sokol_app.h event structures to backend-agnostic splot event structures.
 */

#pragma once

#include "input_events.h"
#include <cstdint>

// Forward declare sokol types to avoid including sokol_app.h in this header
struct sapp_event;

namespace splot {
namespace adapters {

/**
 * @brief Convert Sokol scroll event to splot ScrollEvent
 * @param e Sokol event (must be SAPP_EVENTTYPE_MOUSE_SCROLL)
 * @return splot ScrollEvent
 */
inline ScrollEvent fromSokol(const sapp_event* e) {
  ScrollEvent evt{};
  evt.x = static_cast<double>(e->mouse_x);
  evt.y = static_cast<double>(e->mouse_y);
  evt.dx = static_cast<double>(e->scroll_x);
  evt.dy = static_cast<double>(e->scroll_y);
  evt.timestamp = static_cast<uint64_t>(e->frame_count);  // Use frame count as proxy for timestamp
  return evt;
}

/**
 * @brief Convert Sokol mouse button event to splot MouseButtonEvent
 * @param e Sokol event (must be SAPP_EVENTTYPE_MOUSE_DOWN or MOUSE_UP)
 * @return splot MouseButtonEvent
 */
inline MouseButtonEvent mouseButtonFromSokol(const sapp_event* e) {
  MouseButtonEvent evt{};
  evt.x = static_cast<double>(e->mouse_x);
  evt.y = static_cast<double>(e->mouse_y);
  evt.button = static_cast<int>(e->mouse_button);
  evt.pressed = (e->type == 2);  // SAPP_EVENTTYPE_MOUSE_DOWN = 2
  evt.timestamp = static_cast<uint64_t>(e->frame_count);
  return evt;
}

/**
 * @brief Convert Sokol mouse move event to splot MouseMoveEvent
 * @param e Sokol event (must be SAPP_EVENTTYPE_MOUSE_MOVE)
 * @return splot MouseMoveEvent
 */
inline MouseMoveEvent mouseMoveFromSokol(const sapp_event* e) {
  MouseMoveEvent evt{};
  evt.x = static_cast<double>(e->mouse_x);
  evt.y = static_cast<double>(e->mouse_y);
  evt.dx = static_cast<double>(e->mouse_dx);
  evt.dy = static_cast<double>(e->mouse_dy);
  evt.timestamp = static_cast<uint64_t>(e->frame_count);
  return evt;
}

/**
 * @brief Convert Sokol key event to splot KeyEvent
 * @param e Sokol event (must be SAPP_EVENTTYPE_KEY_DOWN or KEY_UP)
 * @return splot KeyEvent
 */
inline KeyEvent keyFromSokol(const sapp_event* e) {
  KeyEvent evt{};

  // Map Sokol key codes to ASCII where possible
  // For letters/numbers, Sokol uses SAPP_KEYCODE_* which match ASCII
  // For special keys, we need to handle specific cases
  int key_code = static_cast<int>(e->key_code);

  // Sokol key codes for common keys:
  // A-Z: SAPP_KEYCODE_A (65) to SAPP_KEYCODE_Z (90) - match ASCII
  // 0-9: SAPP_KEYCODE_0 (48) to SAPP_KEYCODE_9 (57) - match ASCII
  // SAPP_KEYCODE_EQUAL = 61 (ASCII '=')
  // SAPP_KEYCODE_MINUS = 45 (ASCII '-')

  // Check modifiers first
  bool shift = (e->modifiers & 0x1) != 0;  // SAPP_MODIFIER_SHIFT

  // Handle special case: Shift+Equal = '+'
  if (key_code == 61 && shift) {  // SAPP_KEYCODE_EQUAL = 61
    evt.key = 43;                 // ASCII '+'
  } else {
    evt.key = key_code;
  }

  evt.pressed = (e->type == 0);          // SAPP_EVENTTYPE_KEY_DOWN = 0
  evt.ctrl = (e->modifiers & 0x2) != 0;  // SAPP_MODIFIER_CTRL = 0x2
  evt.shift = shift;
  evt.alt = (e->modifiers & 0x4) != 0;  // SAPP_MODIFIER_ALT = 0x4
  evt.timestamp = static_cast<uint64_t>(e->frame_count);

  return evt;
}

}  // namespace adapters
}  // namespace splot
