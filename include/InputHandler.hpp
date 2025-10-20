#pragma once

#include <threepp/threepp.hpp>
#include <functional>

// InputHandler
// -------------
// Thin adapter between keyboard input (threepp::KeyListener) and the App.
// Exposes simple callbacks the App can bind to control systems (car, reset, etc.).
// W/A/S/D drive booleans on press/release; R triggers a one-shot reset.
class InputHandler : public threepp::KeyListener {
public:
    // Callbacks set by App
    std::function<void(bool)> onForward;  // true on press, false on release (W)
    std::function<void(bool)> onBackward; // (S)
    std::function<void(bool)> onLeft;     // (A)
    std::function<void(bool)> onRight;    // (D)
    std::function<void()> onReset;        // one-shot on press (R)

    // threepp::KeyListener
    void onKeyPressed(threepp::KeyEvent event) override;
    void onKeyReleased(threepp::KeyEvent event) override;
};
