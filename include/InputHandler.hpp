#pragma once

#include <threepp/threepp.hpp>
#include <functional>

class InputHandler : public threepp::KeyListener {
public:
    // Callbacks set by App
    std::function<void(bool)> onForward;  // true on press, false on release
    std::function<void(bool)> onBackward;
    std::function<void(bool)> onLeft;
    std::function<void(bool)> onRight;
    std::function<void()> onReset;        // one-shot on press
    std::function<void()> onRegenerate;   // regenerate procedural environment
    std::function<void()> onToggleAuto;   // toggle auto-regeneration

    // threepp::KeyListener
    void onKeyPressed(threepp::KeyEvent event) override;
    void onKeyReleased(threepp::KeyEvent event) override;
};
