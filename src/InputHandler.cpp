#include "InputHandler.hpp"

using namespace threepp;

void InputHandler::onKeyPressed(KeyEvent event) {
    switch (event.key) {
        case Key::W: if (onForward) onForward(true); break;
        case Key::S: if (onBackward) onBackward(true); break;
        case Key::A: if (onLeft) onLeft(true); break;
        case Key::D: if (onRight) onRight(true); break;
        case Key::R: if (onReset) onReset(); break;
        case Key::G: if (onRegenerate) onRegenerate(); break; // regenerate environment
        case Key::T: if (onToggleAuto) onToggleAuto(); break; // toggle auto-regeneration
        default: break;
    }
}

void InputHandler::onKeyReleased(KeyEvent event) {
    switch (event.key) {
        case Key::W: if (onForward) onForward(false); break;
        case Key::S: if (onBackward) onBackward(false); break;
        case Key::A: if (onLeft) onLeft(false); break;
        case Key::D: if (onRight) onRight(false); break;
        default: break;
    }
}
