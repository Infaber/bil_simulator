#include "InputHandler.hpp"

using namespace threepp;

namespace {
constexpr int MOD_SHIFT = 0x0001;
}

void InputHandler::onKeyPressed(KeyEvent event) {
    switch (event.key) {
        case Key::W: if (onForward) onForward(true); break;
        case Key::S: if (onBackward) onBackward(true); break;
        case Key::A: if (onLeft) onLeft(true); if (onSelectPrev) onSelectPrev(); break;
        case Key::D: if (onRight) onRight(true); if (onSelectNext) onSelectNext(); break;
        case Key::X: if (onDrift) onDrift(true); break;
        case Key::Q: if (onCycleCamera) onCycleCamera(); break;
        case Key::C: if (onSelectConfirm) onSelectConfirm(); break;
        case Key::R: if (onReset) onReset(); break;
        case Key::SPACE: if (onUsePowerup) onUsePowerup(); break;
        case Key::L: if (onToggleLineFollower) onToggleLineFollower(); break;
        default: break;
    }
    if (event.mods & MOD_SHIFT) if (onDrift) onDrift(true);
}

void InputHandler::onKeyReleased(KeyEvent event) {
    switch (event.key) {
        case Key::W: if (onForward) onForward(false); break;
        case Key::S: if (onBackward) onBackward(false); break;
        case Key::A: if (onLeft) onLeft(false); break;
        case Key::D: if (onRight) onRight(false); break;
        case Key::X: if (onDrift) onDrift(false); break;
        default: break;
    }
    if ((event.mods & MOD_SHIFT) == 0) if (onDrift) onDrift(false);
}

