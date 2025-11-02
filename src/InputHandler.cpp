#include "InputHandler.hpp"

using namespace threepp;

void InputHandler::onKeyPressed(KeyEvent event) {
    switch (event.key) {
        // Driving controls
        case Key::W:
            if (onForward) onForward(true);
            break;

        case Key::S:
            if (onBackward) onBackward(true);
            break;

        case Key::A:
            if (onLeft) onLeft(true);
            if (onSelectPrev) onSelectPrev(); // Menu navigation
            break;

        case Key::D:
            if (onRight) onRight(true);
            if (onSelectNext) onSelectNext(); // Menu navigation
            break;

        // Camera controls
        case Key::Q:
            if (onCycleCamera) onCycleCamera();
            break;

        // Menu controls
        case Key::C:
            if (onSelectConfirm) onSelectConfirm();
            break;

        // Reset car position and velocity
        case Key::R:
            if (onReset) onReset();
            break;

        // Activate powerup
        case Key::SPACE:
            if (onUsePowerup) onUsePowerup();
            break;

        default:
            break;
    }
}

void InputHandler::onKeyReleased(KeyEvent event) {
    switch (event.key) {
        // Release driving controls
        case Key::W:
            if (onForward) onForward(false);
            break;

        case Key::S:
            if (onBackward) onBackward(false);
            break;

        case Key::A:
            if (onLeft) onLeft(false);
            break;

        case Key::D:
            if (onRight) onRight(false);
            break;

        default:
            break;
    }
}
