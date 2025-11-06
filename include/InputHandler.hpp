#pragma once

#include <threepp/threepp.hpp>
#include <functional>

// InputHandler
// ------------
// Keyboard input adapter that translates key events into game actions.
//
// Key Bindings:
//   W - Forward/Accelerate
//   S - Backward/Brake
//   A - Turn Left / Menu Previous
//   D - Turn Right / Menu Next
//   Q - Cycle Camera Mode
//   R - Reset Car
//   C - Confirm Selection
//   X or Shift - Drift/Handbrake (hold)
//
// Usage:
//   1. Create InputHandler and register with canvas
//   2. Bind callback functions for each action
//   3. Callbacks are invoked automatically on key events
class InputHandler : public threepp::KeyListener {
public:
    // Driving Controls (bool indicates pressed state)
    std::function<void(bool)> onForward;   ///< W key - accelerate
    std::function<void(bool)> onBackward;  ///< S key - brake/reverse
    std::function<void(bool)> onLeft;      ///< A key - turn left
    std::function<void(bool)> onRight;     ///< D key - turn right
    std::function<void(bool)> onDrift;     ///< X key or Shift mod - drift/handbrake (hold)

    // Action Controls (one-shot on press)
    std::function<void()> onReset;         ///< R key - reset car position
    std::function<void()> onCycleCamera;   ///< Q key - cycle camera modes
    std::function<void()> onUsePowerup;    ///< SPACE key - activate held powerup
    std::function<void()> onToggleLineFollower; ///< L key - toggle autonomous driving

    // Menu/Selection Controls (one-shot on press)
    std::function<void()> onSelectPrev;    ///< A key - previous menu item
    std::function<void()> onSelectNext;    ///< D key - next menu item
    std::function<void()> onSelectConfirm; ///< C key - confirm selection

    // threepp::KeyListener
    void onKeyPressed(threepp::KeyEvent event) override;
    void onKeyReleased(threepp::KeyEvent event) override;
};
