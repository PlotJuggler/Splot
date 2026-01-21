/**
 * @file qt_adapter.h
 * @brief Adapters to convert Qt events to splot events
 *
 * Converts Qt event structures to backend-agnostic splot event structures.
 */

#pragma once

#include <splot/input_events.h>

// Forward declare Qt types to avoid including Qt headers in this header
class QWheelEvent;
class QMouseEvent;
class QKeyEvent;

namespace splot::adapters {

/**
 * @brief Convert Qt wheel event to splot ScrollEvent
 * @param e Qt wheel event
 * @return splot ScrollEvent
 */
ScrollEvent fromQt(const QWheelEvent* e);

/**
 * @brief Convert Qt mouse event to splot MouseButtonEvent
 * @param e Qt mouse event
 * @param pressed true if button pressed, false if released
 * @return splot MouseButtonEvent
 */
MouseButtonEvent mouseButtonFromQt(const QMouseEvent* e, bool pressed);

/**
 * @brief Convert Qt mouse event to splot MouseMoveEvent
 * @param e Qt mouse event
 * @return splot MouseMoveEvent
 */
MouseMoveEvent mouseMoveFromQt(const QMouseEvent* e);

/**
 * @brief Convert Qt key event to splot KeyEvent
 * @param e Qt key event
 * @param pressed true if key pressed, false if released
 * @return splot KeyEvent
 */
KeyEvent keyFromQt(const QKeyEvent* e, bool pressed);

}  // namespace splot::adapters
