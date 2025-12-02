/**
 * Keyboard Input Handler
 * Supports both WASD and Arrow keys for driving controls.
 */

#pragma once

#include <threepp/threepp.hpp>
#include <functional>

class InputHandler : public threepp::KeyListener {
public:
    // Driving controls (bool = pressed/released)
    std::function<void(bool)> onForward, onBackward, onLeft, onRight;

    // Action buttons (single press)
    std::function<void()> onReset, onCycleCamera, onUsePowerup, onToggleLineFollower;

    // UI navigation (unused, reserved for menu system)
    std::function<void()> onSelectPrev, onSelectNext, onSelectConfirm;

    void onKeyPressed(threepp::KeyEvent event) override;
    void onKeyReleased(threepp::KeyEvent event) override;
};
