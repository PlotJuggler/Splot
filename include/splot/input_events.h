/**
 * @file input_events.h
 * @brief Backend-agnostic input event structures
 *
 * Plain Old Data (POD) event structs that can be created from any backend
 * (Sokol, Qt, GLFW, etc.) and consumed by interaction handlers.
 */

#pragma once

#include <cstdint>

namespace splot {

/**
 * @brief Semantic key codes (backend-agnostic)
 *
 * These are layout-independent key codes that work across all keyboard layouts.
 * Adapters translate backend-specific codes (Sokol, Qt, etc.) to these values.
 *
 * Design:
 * - ASCII range (0-127): Standard ASCII characters
 * - 256+: Special/navigation keys (layout-independent)
 *
 * These codes are chosen to:
 * - Avoid conflicts with ASCII (< 256)
 * - Be memorable and organized
 * - Match common patterns (Qt uses 0x1000+, we use simpler 256+)
 */
enum Key {
  // Navigation keys (layout-independent - same physical position worldwide)
  KEY_UP = 256,
  KEY_DOWN = 257,
  KEY_LEFT = 258,
  KEY_RIGHT = 259,

  // Keypad keys (layout-independent - always numeric keypad)
  KEY_KP_ADD = 260,       // Numpad +
  KEY_KP_SUBTRACT = 261,  // Numpad -
  KEY_KP_MULTIPLY = 262,  // Numpad *
  KEY_KP_DIVIDE = 263,    // Numpad /

  // Semantic symbol keys (layout-aware - adapters resolve from backend)
  KEY_PLUS = 264,   // '+' symbol (main keyboard, layout-aware)
  KEY_MINUS = 265,  // '-' symbol (main keyboard, layout-aware)
  KEY_EQUAL = 266,  // '=' symbol

  // Special keys
  KEY_ESCAPE = 270,
  KEY_ENTER = 271,
  KEY_TAB = 272,
  KEY_BACKSPACE = 273,
  KEY_INSERT = 274,
  KEY_DELETE = 275,
  KEY_HOME = 276,
  KEY_END = 277,
  KEY_PAGE_UP = 278,
  KEY_PAGE_DOWN = 279,

  // Function keys
  KEY_F1 = 290,
  KEY_F2 = 291,
  KEY_F3 = 292,
  KEY_F4 = 293,
  KEY_F5 = 294,
  KEY_F6 = 295,
  KEY_F7 = 296,
  KEY_F8 = 297,
  KEY_F9 = 298,
  KEY_F10 = 299,
  KEY_F11 = 300,
  KEY_F12 = 301,
};

/**
 * @brief Mouse scroll event (mouse wheel)
 *
 * POD struct - no virtuals, trivially copyable
 */
struct ScrollEvent {
  double x;            ///< Mouse X position (pixels, window coordinates)
  double y;            ///< Mouse Y position (pixels, window coordinates)
  double dx;           ///< Scroll delta X (typically 0 for vertical wheel)
  double dy;           ///< Scroll delta Y (scroll wheel ticks, positive = up)
  uint64_t timestamp;  ///< Timestamp in milliseconds (for velocity calculations)
};

/**
 * @brief Mouse button event
 *
 * POD struct - no virtuals, trivially copyable
 */
struct MouseButtonEvent {
  double x;            ///< Mouse X position (pixels, window coordinates)
  double y;            ///< Mouse Y position (pixels, window coordinates)
  int button;          ///< Button index (0=left, 1=right, 2=middle)
  bool pressed;        ///< true=button down, false=button up
  uint64_t timestamp;  ///< Timestamp in milliseconds
};

/**
 * @brief Mouse move event
 *
 * POD struct - no virtuals, trivially copyable
 */
struct MouseMoveEvent {
  double x;            ///< Mouse X position (pixels, window coordinates)
  double y;            ///< Mouse Y position (pixels, window coordinates)
  double dx;           ///< Delta from previous position (pixels)
  double dy;           ///< Delta from previous position (pixels)
  uint64_t timestamp;  ///< Timestamp in milliseconds
};

/**
 * @brief Keyboard event
 *
 * POD struct - no virtuals, trivially copyable
 */
struct KeyEvent {
  int key;             ///< Platform-agnostic key code (ASCII for letters/numbers)
  bool pressed;        ///< true=key down, false=key up
  bool ctrl;           ///< Ctrl modifier active
  bool shift;          ///< Shift modifier active
  bool alt;            ///< Alt modifier active
  uint64_t timestamp;  ///< Timestamp in milliseconds
};

}  // namespace splot
