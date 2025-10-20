#pragma once

#include <threepp/threepp.hpp>
#include <memory>
#include <utility> // for std::move
#include <cmath>   // for std::sin, std::cos

class CameraController {
public:
    // Public state (course constraint: use public scope only)
    std::shared_ptr<threepp::PerspectiveCamera> camera_;
    std::shared_ptr<threepp::Object3D> target_;
    float distance_;
    float height_;
    float speed_;

    CameraController(std::shared_ptr<threepp::PerspectiveCamera> camera,
                     std::shared_ptr<threepp::Object3D> target,
                     float distance = 10.f,
                     float height = 5.f,
                     float followSpeed = 3.f)
        : camera_(std::move(camera)), target_(std::move(target)),
          distance_(distance), height_(height), speed_(followSpeed) {}

    void setTarget(std::shared_ptr<threepp::Object3D> target) { target_ = std::move(target); }

    void update(float dt) {
        if (!camera_ || !target_) return;

        // Use target yaw (rotation.y) to position camera behind it
        const float yaw = target_->rotation.y;
        const threepp::Vector3 desired = target_->position +
                threepp::Vector3(std::sin(yaw) * -distance_, height_, std::cos(yaw) * -distance_);

        camera_->position.lerp(desired, speed_ * dt);
        camera_->lookAt(target_->position);
    }

    // Optional live tuning
    void setParams(float distance, float height, float speed) {
        distance_ = distance; height_ = height; speed_ = speed;
    }
};
