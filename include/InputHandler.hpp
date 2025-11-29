#pragma once

#include <threepp/threepp.hpp>
#include <functional>

class InputHandler : public threepp::KeyListener {
public:
    std::function<void(bool)> onForward, onBackward, onLeft, onRight, onDrift;
    std::function<void()> onReset, onCycleCamera, onUsePowerup, onToggleLineFollower;
    std::function<void()> onSelectPrev, onSelectNext, onSelectConfirm;
    void onKeyPressed(threepp::KeyEvent event) override;
    void onKeyReleased(threepp::KeyEvent event) override;
};
