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
