#pragma once

#include <threepp/threepp.hpp>
#include <functional>

// InputHandler
// -------------
// Thin adapter between keyboard input (threepp::KeyListener) and the App.
// Exposes simple callbacks the App can bind to control systems (car, reset, etc.).
// W/A/S/D drive booleans on press/release; R triggers a one-shot reset.
// Q: hold to look back; C: toggle camera perspective (or confirm in selection)
class InputHandler : public threepp::KeyListener {
public:
    // Driving callbacks
    std::function<void(bool)> onForward;  // true on press, false on release (W)
    std::function<void(bool)> onBackward; // (S)
    std::function<void(bool)> onLeft;     // (A)
    std::function<void(bool)> onRight;    // (D)
    std::function<void()> onReset;        // one-shot on press (R)

    // Camera controls
    std::function<void(bool)> onLookBack;     // hold on press/release (Q)
    std::function<void()> onToggleCamera;     // one-shot on press (C)

    // Selection controls (used when App is in selection mode)
    std::function<void()> onSelectPrev;   // one-shot (A)
    std::function<void()> onSelectNext;   // one-shot (D)
    std::function<void()> onSelectConfirm; // one-shot (C)

    // threepp::KeyListener
    void onKeyPressed(threepp::KeyEvent event) override;
    void onKeyReleased(threepp::KeyEvent event) override;
};
