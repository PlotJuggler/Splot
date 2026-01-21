/**
 * @file qt_adapter.h
 * @brief Adapters to convert Qt events to splot events
 *
 * Converts Qt event structures to backend-agnostic splot event structures.
 */

#pragma once

#include "input_events.h"
#include <cstdint>

// Forward declare Qt types to avoid including Qt headers in this header
class QWheelEvent;
class QMouseEvent;
class QKeyEvent;

namespace splot {
namespace adapters {

/**
 * @brief Convert Qt wheel event to splot ScrollEvent
 * @param e Qt wheel event
 * @return splot ScrollEvent
 */
inline ScrollEvent fromQt(const QWheelEvent* e) {
  ScrollEvent evt{};

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
  // Qt6 uses QPointF for position()
  evt.x = e->position().x();
  evt.y = e->position().y();
#else
  // Qt5 uses QPoint for pos()
  evt.x = static_cast<double>(e->pos().x());
  evt.y = static_cast<double>(e->pos().y());
#endif

  // Qt wheel deltas are in eighths of a degree
  // Standard wheel "notch" is 15 degrees = 120 units
  // Convert to normalized scroll amount: positive = up/away from user
  evt.dx = e->angleDelta().x() / 120.0;
  evt.dy = e->angleDelta().y() / 120.0;

  evt.timestamp = static_cast<uint64_t>(e->timestamp());
  return evt;
}

/**
 * @brief Convert Qt mouse event to splot MouseButtonEvent
 * @param e Qt mouse event
 * @param pressed true if button pressed, false if released
 * @return splot MouseButtonEvent
 */
inline MouseButtonEvent mouseButtonFromQt(const QMouseEvent* e, bool pressed) {
  MouseButtonEvent evt{};

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
  evt.x = e->position().x();
  evt.y = e->position().y();
#else
  evt.x = static_cast<double>(e->pos().x());
  evt.y = static_cast<double>(e->pos().y());
#endif

  // Map Qt::MouseButton to 0=left, 1=right, 2=middle
  switch (e->button()) {
    case Qt::LeftButton:
      evt.button = 0;
      break;
    case Qt::RightButton:
      evt.button = 1;
      break;
    case Qt::MiddleButton:
      evt.button = 2;
      break;
    default:
      evt.button = -1;
      break;
  }

  evt.pressed = pressed;
  evt.timestamp = static_cast<uint64_t>(e->timestamp());
  return evt;
}

/**
 * @brief Convert Qt mouse event to splot MouseMoveEvent
 * @param e Qt mouse event
 * @return splot MouseMoveEvent
 */
inline MouseMoveEvent mouseMoveFromQt(const QMouseEvent* e) {
  MouseMoveEvent evt{};

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
  evt.x = e->position().x();
  evt.y = e->position().y();
  // Qt6 doesn't have global position delta easily accessible
  // Would need to track previous position manually
  evt.dx = 0.0;
  evt.dy = 0.0;
#else
  evt.x = static_cast<double>(e->pos().x());
  evt.y = static_cast<double>(e->pos().y());
  evt.dx = static_cast<double>(e->x() - e->globalX());
  evt.dy = static_cast<double>(e->y() - e->globalY());
#endif

  evt.timestamp = static_cast<uint64_t>(e->timestamp());
  return evt;
}

/**
 * @brief Convert Qt key event to splot KeyEvent
 * @param e Qt key event
 * @param pressed true if key pressed, false if released
 * @return splot KeyEvent
 */
inline KeyEvent keyFromQt(const QKeyEvent* e, bool pressed) {
  KeyEvent evt{};

  // Translate Qt key codes to splot semantic keys
  // Qt provides layout-aware keys (Qt::Key_Plus is '+' symbol regardless of keyboard)
  // Map to splot::Key enum for consistency with Sokol adapter

  int qt_key = e->key();

  // Map navigation keys to semantic values
  if (qt_key == Qt::Key_Up) {
    evt.key = KEY_UP;
  } else if (qt_key == Qt::Key_Down) {
    evt.key = KEY_DOWN;
  } else if (qt_key == Qt::Key_Left) {
    evt.key = KEY_LEFT;
  } else if (qt_key == Qt::Key_Right) {
    evt.key = KEY_RIGHT;
  }
  // Map semantic symbol keys (Qt provides layout-aware keys)
  else if (qt_key == Qt::Key_Plus) {
    evt.key = KEY_PLUS;  // Layout-aware '+' symbol
  } else if (qt_key == Qt::Key_Minus) {
    evt.key = KEY_MINUS;  // Layout-aware '-' symbol
  } else if (qt_key == Qt::Key_Equal) {
    evt.key = KEY_EQUAL;  // '=' symbol
  }
  // Map keypad keys to semantic values (distinct from main keyboard)
  else if (qt_key == Qt::Key_Plus && (e->modifiers() & Qt::KeypadModifier)) {
    evt.key = KEY_KP_ADD;  // Numpad '+' (if Qt provides modifier)
  } else if (qt_key == Qt::Key_Minus && (e->modifiers() & Qt::KeypadModifier)) {
    evt.key = KEY_KP_SUBTRACT;  // Numpad '-' (if Qt provides modifier)
  } else if (qt_key == Qt::Key_Asterisk) {
    evt.key = KEY_KP_MULTIPLY;
  } else if (qt_key == Qt::Key_Slash && (e->modifiers() & Qt::KeypadModifier)) {
    evt.key = KEY_KP_DIVIDE;
  }
  // Map special keys
  else if (qt_key == Qt::Key_Escape) {
    evt.key = KEY_ESCAPE;
  } else if (qt_key == Qt::Key_Return || qt_key == Qt::Key_Enter) {
    evt.key = KEY_ENTER;
  } else if (qt_key == Qt::Key_Tab) {
    evt.key = KEY_TAB;
  } else if (qt_key == Qt::Key_Backspace) {
    evt.key = KEY_BACKSPACE;
  }
  // ASCII range (letters, numbers)
  else if (qt_key >= Qt::Key_A && qt_key <= Qt::Key_Z) {
    evt.key = qt_key;  // Qt::Key_A = 0x41 = ASCII 'A'
  } else if (qt_key >= Qt::Key_0 && qt_key <= Qt::Key_9) {
    evt.key = qt_key;  // Qt::Key_0 = 0x30 = ASCII '0'
  }
  // Other keys - pass through Qt key code
  else {
    evt.key = qt_key;
  }

  evt.pressed = pressed;
  evt.ctrl = (e->modifiers() & Qt::ControlModifier) != 0;
  evt.shift = (e->modifiers() & Qt::ShiftModifier) != 0;
  evt.alt = (e->modifiers() & Qt::AltModifier) != 0;
  evt.timestamp = static_cast<uint64_t>(e->timestamp());

  return evt;
}

}  // namespace adapters
}  // namespace splot
