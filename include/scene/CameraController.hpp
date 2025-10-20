#pragma once

#include <threepp/threepp.hpp>
#include <memory>
#include <utility> // for std::move
#include <cmath>   // for std::sin, std::cos

// CameraController
// ----------------
// Simple follow camera that trails behind a moving target (e.g., the car).
// - Positions the camera at a fixed distance behind the target based on its yaw
// - Smoothly lerps toward the desired position using a follow speed
// - Always looks at the target's current position
// - Extra: hold-to-look-back (places camera in front of the car, looking back)
// - Extra: toggle alternate perspective (changes FOV, distance and height)
class CameraController {
public:
    // Public state kept simple and explicit for quick tuning
    std::shared_ptr<threepp::PerspectiveCamera> camera_; // camera to control
    std::shared_ptr<threepp::Object3D> target_;           // object to follow (reads position.yaw)
    float distance_;  // trailing distance behind the target
    float height_;    // vertical offset above the target
    float speed_;     // interpolation speed toward the target position

    // Alternate perspective params (toggled with togglePerspective)
    float altDistance_ = 10.f;
    float altHeight_ = 4.f;
    float defaultFov_ = 60.f;
    float altFov_ = 80.f;

    // Construct a controller with the camera, target and tuning params.
    CameraController(std::shared_ptr<threepp::PerspectiveCamera> camera,
                     std::shared_ptr<threepp::Object3D> target,
                     float distance = 10.f,
                     float height = 5.f,
                     float followSpeed = 3.f)
        : camera_(std::move(camera)), target_(std::move(target)),
          distance_(distance), height_(height), speed_(followSpeed) {}

    // Swap target at runtime (e.g., when respawning a car)
    void setTarget(std::shared_ptr<threepp::Object3D> target) { target_ = std::move(target); }

    // Advance camera toward its desired trailing position.
    // dt: seconds since last update. Uses target_->rotation.y as yaw.
    void update(float dt) const {
        if (!camera_ || !target_) return;

        // Use target yaw (rotation.y) to position camera behind it
        const float yaw = target_->rotation.y;

        // Choose active perspective parameters
        const float dist = useAlt_ ? altDistance_ : distance_;
        const float h = useAlt_ ? altHeight_ : height_;

        // lookBack_ flips the camera to the front of the car (Mario Kart style)
        const float dirSign = lookBack_ ? 1.f : -1.f;

        const threepp::Vector3 desired = target_->position +
                threepp::Vector3(std::sin(yaw) * dirSign * dist, h, std::cos(yaw) * dirSign * dist);

        // Smoothly lerp to avoid abrupt camera movement
        camera_->position.lerp(desired, speed_ * dt);
        camera_->lookAt(target_->position);
    }

    // Quick live tuning of follow parameters
    void setParams(float distance, float height, float speed) {
        distance_ = distance; height_ = height; speed_ = speed;
    }

    // Hold-to-look-back (places camera in front of vehicle, still looks at target)
    void setLookBack(bool enable) { lookBack_ = enable; }

    // Toggle alternate perspective: adjusts FOV and follower offsets
    void togglePerspective() {
        useAlt_ = !useAlt_;
        if (camera_) {
            camera_->fov = useAlt_ ? altFov_ : defaultFov_;
            camera_->updateProjectionMatrix();
        }
    }

private:
    bool lookBack_{false};
    bool useAlt_{false};
};
