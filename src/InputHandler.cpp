#include "InputHandler.hpp"

using namespace threepp;

// onKeyPressed/onKeyReleased
// --------------------------
// Maps WASD/R keys to simple callbacks bound by App. On press, boolean
// callbacks are invoked with true; on release with false. Reset is one-shot.
void InputHandler::onKeyPressed(KeyEvent event) {
    switch (event.key) {
        case Key::W: if (onForward) onForward(true); break;
        case Key::S: if (onBackward) onBackward(true); break;
        case Key::A:
            if (onLeft) onLeft(true);
            if (onSelectPrev) onSelectPrev();
            break;
        case Key::D:
            if (onRight) onRight(true);
            if (onSelectNext) onSelectNext();
            break;
        case Key::Q: if (onLookBack) onLookBack(true); break; // hold
        case Key::C:
            if (onToggleCamera) onToggleCamera();
            if (onSelectConfirm) onSelectConfirm();
            break; // toggle/confirm
        case Key::R: if (onReset) onReset(); break;
        default: break;
    }
}

void InputHandler::onKeyReleased(KeyEvent event) {
    switch (event.key) {
        case Key::W: if (onForward) onForward(false); break;
        case Key::S: if (onBackward) onBackward(false); break;
        case Key::A: if (onLeft) onLeft(false); break;
        case Key::D: if (onRight) onRight(false); break;
        case Key::Q: if (onLookBack) onLookBack(false); break; // release
        default: break;
    }
}
