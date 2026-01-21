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

  // Qt uses its own key codes (Qt::Key_*)
  // For ASCII characters, Qt::Key_* matches ASCII
  // For special keys, we need to map them

  int qt_key = e->key();

  // Map common keys to ASCII equivalents
  if (qt_key >= Qt::Key_A && qt_key <= Qt::Key_Z) {
    // Letters A-Z
    evt.key = qt_key;  // Qt::Key_A = 0x41 = ASCII 'A'
  } else if (qt_key >= Qt::Key_0 && qt_key <= Qt::Key_9) {
    // Numbers 0-9
    evt.key = qt_key;  // Qt::Key_0 = 0x30 = ASCII '0'
  } else if (qt_key == Qt::Key_Plus) {
    evt.key = 43;  // ASCII '+'
  } else if (qt_key == Qt::Key_Minus) {
    evt.key = 45;  // ASCII '-'
  } else if (qt_key == Qt::Key_Equal) {
    evt.key = 61;  // ASCII '='
  } else {
    // For other keys, pass through Qt key code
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
