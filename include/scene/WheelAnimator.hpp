#pragma once

#include "Car.hpp"
#include <threepp/threepp.hpp>
#include <vector>

// WheelAnimator
// -------------
// Manages visual wheel rotation for a car based on movement and input.
// Calculates rotation angles from position delta and adds visual feedback
// when the player is accelerating or braking (even when stationary).
//
// Features:
//   - Movement-based rotation (distance / radius)
//   - Input-driven visual spin for responsiveness
//   - Per-wheel tracking with individual radius
//   - Direction-aware (forward/backward detection)
//
// Usage:
//   1. Create animator and call setWheels() with wheel pivot data
//   2. Call update() each frame with car position, yaw, input, and delta time
//   3. Wheels automatically rotate based on physics and input
class WheelAnimator {
public:
    struct WheelRef {
        threepp::Object3D* pivot{nullptr};
        threepp::Vector3 axisLocal{1,0,0};
        float radius{0.35f};
        float rot{0.0f};
    };

    WheelAnimator() = default;

    // Update wheel data from a car build
    void setWheels(const std::vector<std::tuple<threepp::Object3D*, threepp::Vector3, float>>& wheelData);

    // Animate wheels based on car movement and input
    void update(const threepp::Vector3& carPos, float carYaw, const CarInput& input, float dt);

    // Get wheel count
    size_t wheelCount() const { return wheels_.size(); }

private:
    std::vector<WheelRef> wheels_;
    threepp::Vector3 lastCarPos_{0, 0, 0};
    float wheelSpinScale_{6.0f};
};

