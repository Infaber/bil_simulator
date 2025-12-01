#include "scene/WheelAnimator.hpp"
#include <cmath>

using namespace threepp;

void WheelAnimator::setWheels(const std::vector<std::tuple<Object3D*, Vector3, float>>& wheelData) {
    wheels_.clear(); wheels_.reserve(wheelData.size());
    for (const auto& [pivot, axisLocal, radius] : wheelData) {
        wheels_.push_back({pivot, axisLocal, radius, 0.0f});
    }
}

void WheelAnimator::update(const Vector3& carPos, float carYaw, const CarInput& input, float dt) {
    if (wheels_.empty()) return;

    Vector3 delta = carPos - lastCarPos_;
    float planarDist = std::sqrt(delta.x*delta.x + delta.z*delta.z);

    Vector3 fwd(std::sin(carYaw), 0, std::cos(carYaw));
    float moveSign = (delta.dot(fwd) >= 0.0f) ? 1.0f : -1.0f;

    constexpr float kAccelSpinRate = 6.0f;
    float inputSpin = 0.0f;
    if (input.forward) inputSpin += kAccelSpinRate * dt;
    if (input.backward) inputSpin -= kAccelSpinRate * dt;

    for (auto& w : wheels_) {
        if (!w.pivot || w.radius <= 1e-4f) continue;

        float dTheta = inputSpin;
        if (planarDist > 1e-6f) dTheta += moveSign * (planarDist / w.radius) * wheelSpinScale_;

        dTheta = std::clamp(dTheta, -2.0f*math::PI, 2.0f*math::PI);
        w.rot += dTheta;
        w.pivot->rotateOnAxis(w.axisLocal, dTheta);
    }

    lastCarPos_ = carPos;
}

