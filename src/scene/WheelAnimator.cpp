#include "scene/WheelAnimator.hpp"
#include <cmath>

using namespace threepp;

void WheelAnimator::setWheels(const std::vector<std::tuple<threepp::Object3D*, threepp::Vector3, float>>& wheelData) {
    wheels_.clear();
    wheels_.reserve(wheelData.size());

    for (const auto& w : wheelData) {
        threepp::Object3D* pivot;
        threepp::Vector3 axisLocal;
        float radius;
        std::tie(pivot, axisLocal, radius) = w;

        WheelRef ref;
        ref.pivot = pivot;
        ref.axisLocal = axisLocal;
        ref.radius = radius;
        ref.rot = 0.0f;
        wheels_.push_back(ref);
    }
}

void WheelAnimator::update(const threepp::Vector3& carPos, float carYaw, const CarInput& input, float dt) {
    if (wheels_.empty()) return;

    // Calculate movement distance
    Vector3 delta = Vector3(carPos.x - lastCarPos_.x,
                           carPos.y - lastCarPos_.y,
                           carPos.z - lastCarPos_.z);
    float planarDist = std::sqrt(delta.x * delta.x + delta.z * delta.z);

    // Determine movement direction relative to car forward
    Vector3 fwd(std::sin(carYaw), 0, std::cos(carYaw));
    float proj = delta.x * fwd.x + delta.z * fwd.z;
    float moveSign = (proj >= 0.0f) ? 1.0f : -1.0f;

    // Input-driven spin component (visual feedback when accelerating/braking)
    constexpr float kAccelSpinRate = 6.0f; // rad/s when held
    float inputSpin = 0.0f;
    if (input.forward) inputSpin += kAccelSpinRate * dt;
    if (input.backward) inputSpin -= kAccelSpinRate * dt;

    // Animate each wheel
    for (auto& w : wheels_) {
        if (!w.pivot || w.radius <= 1e-4f) continue;

        float dTheta = 0.0f;

        // Movement-based rotation
        if (planarDist > 1e-6f) {
            dTheta += moveSign * (planarDist / w.radius) * wheelSpinScale_;
        }

        // Add visual spin from input
        dTheta += inputSpin;

        // Clamp to avoid excessive rotation per frame
        const float maxStep = 2.0f * math::PI;
        if (dTheta > maxStep) dTheta = maxStep;
        else if (dTheta < -maxStep) dTheta = -maxStep;

        w.rot += dTheta;
        w.pivot->rotateOnAxis(w.axisLocal, dTheta);
    }

    lastCarPos_ = carPos;
}

