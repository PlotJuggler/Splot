/**
 * @file qt_adapter.cpp
 * @brief Implementation of Qt event adapters
 *
 * Converts Qt event structures to backend-agnostic splot event structures.
 * Part of the splot_qt library (built only when Qt6 is available).
 */

#include "splot/qt_adapter.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QWheelEvent>

namespace splot::adapters {

ScrollEvent fromQt(const QWheelEvent* e) {
    ScrollEvent evt{};

    // Qt 5.15+ and Qt6 both support position()
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    evt.x = e->position().x();
    evt.y = e->position().y();
#else
    evt.x = static_cast<double>(e->pos().x());
    evt.y = static_cast<double>(e->pos().y());
#endif

    // Qt wheel deltas are in eighths of a degree
    // Standard wheel "notch" is 15 degrees = 120 units
    // Convert to normalized scroll amount: positive = up/away from user
    evt.dx = e->angleDelta().x() / 120.0;
    evt.dy = e->angleDelta().y() / 120.0;

    evt.timestamp = e->timestamp();
    return evt;
}

MouseButtonEvent mouseButtonFromQt(const QMouseEvent* e, bool pressed) {
    MouseButtonEvent evt{};

    // Qt 5.15+ and Qt6 support position(); older Qt uses localPos()
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    evt.x = e->position().x();
    evt.y = e->position().y();
#elif QT_VERSION >= QT_VERSION_CHECK(5, 0, 0)
    evt.x = e->localPos().x();
    evt.y = e->localPos().y();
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
    evt.timestamp = e->timestamp();
    return evt;
}

MouseMoveEvent mouseMoveFromQt(const QMouseEvent* e) {
    MouseMoveEvent evt{};

    // Qt 5.15+ and Qt6 support position(); older Qt uses localPos()
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    evt.x = e->position().x();
    evt.y = e->position().y();
#elif QT_VERSION >= QT_VERSION_CHECK(5, 0, 0)
    evt.x = e->localPos().x();
    evt.y = e->localPos().y();
#else
    evt.x = static_cast<double>(e->pos().x());
    evt.y = static_cast<double>(e->pos().y());
#endif
    // dx/dy not readily available; would need to track previous position
    evt.dx = 0.0;
    evt.dy = 0.0;

    evt.timestamp = e->timestamp();
    return evt;
}

KeyEvent keyFromQt(const QKeyEvent* e, bool pressed) {
    KeyEvent evt{};

    int qt_key = e->key();

    // Map navigation keys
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
        evt.key = KEY_PLUS;
    } else if (qt_key == Qt::Key_Minus) {
        evt.key = KEY_MINUS;
    } else if (qt_key == Qt::Key_Equal) {
        evt.key = KEY_EQUAL;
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
    // All other keys (including ASCII letters, numbers) - pass through
    else {
        evt.key = qt_key;
    }

    evt.pressed = pressed;
    evt.ctrl = (e->modifiers() & Qt::ControlModifier) != 0;
    evt.shift = (e->modifiers() & Qt::ShiftModifier) != 0;
    evt.alt = (e->modifiers() & Qt::AltModifier) != 0;
    evt.timestamp = e->timestamp();

    return evt;
}

}  // namespace splot::adapters
