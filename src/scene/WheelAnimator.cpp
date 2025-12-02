#include "scene/WheelAnimator.hpp"
#include <cmath>

using namespace threepp;

void WheelAnimator::setWheels(const std::vector<std::tuple<Object3D*, Vector3, float>>& wheelData) {
    wheels_.clear(); wheels_.reserve(wheelData.size());
    // Store references to each wheel's pivot, axis, and radius for animation
    for (const auto& [pivot, axisLocal, radius] : wheelData) {
        wheels_.push_back({pivot, axisLocal, radius, 0.0f});
    }
}

void WheelAnimator::update(const Vector3& carPos, float carYaw, float carSpeed, float dt) {
    if (wheels_.empty()) return;

    // Calculate angular velocity based on linear speed and wheel radius
    // ω = v / r (angular velocity = linear velocity / radius)
    for (auto& w : wheels_) {
        if (!w.pivot || w.radius <= 1e-4f) continue;

        // Physics formula: rotation angle = (linear_speed / wheel_radius) × time
        // This ensures wheels spin exactly as fast as the car moves
        float dTheta = (carSpeed / w.radius) * dt;

        dTheta = std::clamp(dTheta, -2.0f*math::PI, 2.0f*math::PI);  // Prevent overflow
        w.rot += dTheta;  // Accumulate total rotation
        w.pivot->rotateOnAxis(w.axisLocal, dTheta);  // Apply to 3D mesh
    }

    lastCarPos_ = carPos;
}

