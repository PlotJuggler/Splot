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

  // Translate Sokol key codes to splot semantic keys
  // For ASCII characters (A-Z, 0-9), Sokol codes match ASCII - pass through
  // For special/navigation keys, map to splot::Key enum values

  int key_code = static_cast<int>(e->key_code);

  // Map navigation keys to semantic values (layout-independent)
  if (key_code == SAPP_KEYCODE_UP) {
    evt.key = KEY_UP;
  } else if (key_code == SAPP_KEYCODE_DOWN) {
    evt.key = KEY_DOWN;
  } else if (key_code == SAPP_KEYCODE_LEFT) {
    evt.key = KEY_LEFT;
  } else if (key_code == SAPP_KEYCODE_RIGHT) {
    evt.key = KEY_RIGHT;
  }
  // Map keypad keys to semantic values (layout-independent)
  else if (key_code == SAPP_KEYCODE_KP_ADD) {
    evt.key = KEY_KP_ADD;
  } else if (key_code == SAPP_KEYCODE_KP_SUBTRACT) {
    evt.key = KEY_KP_SUBTRACT;
  } else if (key_code == SAPP_KEYCODE_KP_MULTIPLY) {
    evt.key = KEY_KP_MULTIPLY;
  } else if (key_code == SAPP_KEYCODE_KP_DIVIDE) {
    evt.key = KEY_KP_DIVIDE;
  }
  // Map special keys
  else if (key_code == SAPP_KEYCODE_ESCAPE) {
    evt.key = KEY_ESCAPE;
  } else if (key_code == SAPP_KEYCODE_ENTER) {
    evt.key = KEY_ENTER;
  } else if (key_code == SAPP_KEYCODE_TAB) {
    evt.key = KEY_TAB;
  } else if (key_code == SAPP_KEYCODE_BACKSPACE) {
    evt.key = KEY_BACKSPACE;
  }
  // ASCII range (letters, numbers, symbols) - pass through
  else {
    evt.key = key_code;
  }

  evt.pressed = (e->type == SAPP_EVENTTYPE_KEY_DOWN);
  evt.ctrl = (e->modifiers & SAPP_MODIFIER_CTRL) != 0;
  evt.shift = (e->modifiers & SAPP_MODIFIER_SHIFT) != 0;
  evt.alt = (e->modifiers & SAPP_MODIFIER_ALT) != 0;
  evt.timestamp = static_cast<uint64_t>(e->frame_count);

  return evt;
}

}  // namespace adapters
}  // namespace splot
