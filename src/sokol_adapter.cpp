/**
 * @file sokol_adapter.cpp
 * @brief Implementation of Sokol event adapters
 */

#include "sokol_app.h"
#include "sokol_gfx.h"
#include <splot/sokol_adapter.h>
#include <splot/plot_area.h>

namespace splot {
namespace adapters {

ScrollEvent fromSokol(const sapp_event* e) {
  ScrollEvent evt{};
  evt.x = static_cast<double>(e->mouse_x);
  evt.y = static_cast<double>(e->mouse_y);
  evt.dx = static_cast<double>(e->scroll_x);
  evt.dy = static_cast<double>(e->scroll_y);
  evt.timestamp = static_cast<uint64_t>(e->frame_count);
  return evt;
}

MouseButtonEvent mouseButtonFromSokol(const sapp_event* e) {
  MouseButtonEvent evt{};
  evt.x = static_cast<double>(e->mouse_x);
  evt.y = static_cast<double>(e->mouse_y);
  evt.button = static_cast<int>(e->mouse_button);
  evt.pressed = (e->type == SAPP_EVENTTYPE_MOUSE_DOWN);
  evt.timestamp = static_cast<uint64_t>(e->frame_count);
  return evt;
}

MouseMoveEvent mouseMoveFromSokol(const sapp_event* e) {
  MouseMoveEvent evt{};
  evt.x = static_cast<double>(e->mouse_x);
  evt.y = static_cast<double>(e->mouse_y);
  evt.dx = static_cast<double>(e->mouse_dx);
  evt.dy = static_cast<double>(e->mouse_dy);
  evt.timestamp = static_cast<uint64_t>(e->frame_count);
  return evt;
}

KeyEvent keyFromSokol(const sapp_event* e) {
  KeyEvent evt{};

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

void applyPlotAreaClip(const splot::PlotArea& area) {
  sg_apply_scissor_rect(area.left(), area.top(), area.width(), area.height(), true);
}

void clearPlotAreaClip(int canvas_width, int canvas_height) {
  sg_apply_scissor_rect(0, 0, canvas_width, canvas_height, true);
}

}  // namespace adapters
}  // namespace splot
