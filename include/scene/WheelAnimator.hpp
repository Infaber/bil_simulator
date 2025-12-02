/**
 * Wheel Animation System
 * Animates wheel rotation based on car speed.
 * Purely visual, physics handled separately by Bullet.
 */

#pragma once
#include "Car.hpp"
#include <threepp/threepp.hpp>
#include <vector>

class WheelAnimator {
public:
    // A reference to a wheel mesh and its properties
    struct WheelRef {
        threepp::Object3D* pivot{};        // Parent object (for steering)
        threepp::Vector3 axisLocal{1,0,0}; // Rotation axis
        float radius{0.35f};               // Wheel radius (for speed calculation)
        float rot{};                       // Current rotation angle
        bool steer{false};                 // True for steerable (front) wheels
    };

    // Initialize with wheel data from car mesh
    void setWheels(const std::vector<std::tuple<threepp::Object3D*, threepp::Vector3, float>>& wheelData);

    // Update wheel rotation based on car velocity and steering angle
    void update(const threepp::Vector3& carPos, float carYaw, float carSpeed, float steerAngle, float dt);

    [[nodiscard]] size_t wheelCount() const { return wheels_.size(); }

private:
    std::vector<WheelRef> wheels_;
    threepp::Vector3 lastCarPos_{};
    float wheelSpinScale_{6.f};  // Rotation speed multiplier
};
