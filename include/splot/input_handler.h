/**
 * @file input_handler.h
 * @brief Base class for input interaction handlers
 *
 * Provides a common interface for handling user input events
 * (scroll, mouse buttons, mouse move, keyboard).
 */

#pragma once

#include "input_events.h"

namespace splot {

/**
 * @brief Base class for all interaction handlers
 *
 * Derived classes implement specific interaction behaviors:
 * - PlotMagnifier: Zoom via mouse wheel
 * - PlotPanner: Pan via mouse drag
 * - PlotPicker: Select points or regions
 * - PlotZoomer: Rectangle zoom
 *
 * Handlers return true if they consumed the event (stop propagation),
 * false to allow other handlers to process it.
 */
class InputHandler {
public:
  virtual ~InputHandler() = default;

  /**
   * @brief Handle scroll event (mouse wheel)
   * @param event Scroll event details
   * @return true if event was consumed, false to propagate
   */
  virtual bool onScroll(const ScrollEvent& event) {
    (void)event;
    return false;
  }

  /**
   * @brief Handle mouse button event (press/release)
   * @param event Mouse button event details
   * @return true if event was consumed, false to propagate
   */
  virtual bool onMouseButton(const MouseButtonEvent& event) {
    (void)event;
    return false;
  }

  /**
   * @brief Handle mouse move event
   * @param event Mouse move event details
   * @return true if event was consumed, false to propagate
   */
  virtual bool onMouseMove(const MouseMoveEvent& event) {
    (void)event;
    return false;
  }

  /**
   * @brief Handle keyboard event
   * @param event Keyboard event details
   * @return true if event was consumed, false to propagate
   */
  virtual bool onKey(const KeyEvent& event) {
    (void)event;
    return false;
  }
};

}  // namespace splot
