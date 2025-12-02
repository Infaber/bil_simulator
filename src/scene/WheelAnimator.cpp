#include "scene/WheelAnimator.hpp"
#include <cmath>

using namespace threepp;

void WheelAnimator::setWheels(const std::vector<std::tuple<Object3D*, Vector3, float>>& wheelData) {
    wheels_.clear(); wheels_.reserve(wheelData.size());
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

        // Directly calculate rotation angle from speed
        float dTheta = (carSpeed / w.radius) * dt;

        dTheta = std::clamp(dTheta, -2.0f*math::PI, 2.0f*math::PI);
        w.rot += dTheta;
        w.pivot->rotateOnAxis(w.axisLocal, dTheta);
    }

    lastCarPos_ = carPos;
}
