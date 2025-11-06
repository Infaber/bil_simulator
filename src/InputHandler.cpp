#include "InputHandler.hpp"

using namespace threepp;

namespace {
    // GLFW modifier bit for SHIFT is 0x0001. threepp forwards mods int from GLFW.
    constexpr int MOD_SHIFT = 0x0001;
}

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

        case Key::X:
            if (onDrift) onDrift(true);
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

        // Toggle line follower mode
        case Key::L:
            if (onToggleLineFollower) onToggleLineFollower();
            break;

        default:
            break;
    }

    // Also treat Shift as a drift/handbrake modifier
    if (event.mods & MOD_SHIFT) {
        if (onDrift) onDrift(true);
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

        case Key::X:
            if (onDrift) onDrift(false);
            break;

        default:
            break;
    }

    // If Shift is not held anymore, clear drift
    if ((event.mods & MOD_SHIFT) == 0) {
        if (onDrift) onDrift(false);
    }
}
