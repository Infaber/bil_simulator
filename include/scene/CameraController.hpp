#pragma once

#include <threepp/threepp.hpp>
#include <memory>
#include <utility> // for std::move
#include <cmath>   // for std::sin, std::cos
 #include <algorithm> // for std::clamp

// CameraController
// ----------------
// Dynamic camera system with multiple view modes for cinematic gameplay.
//
// Camera Modes:
//   - ThirdPersonBack: Chase camera behind the car (default)
//   - ThirdPersonFront: Forward-facing camera looking back at car
//   - FirstPerson: Side view of the car (repurposed mode)
//
// Features:
//   - Smooth camera interpolation for natural movement
//   - Axis-aligned smoothing (snap forward/back, smooth lateral/vertical)
//   - Automatic target following
//   - Configurable distance, height, and follow speed
//
// Usage:
//   1. Create with camera, target, and parameters
//   2. Call update() each frame with delta time
//   3. Use cycleMode() to switch between views (Q key)
class CameraController {
public:
    /// Available camera modes
    enum class CameraMode { ThirdPersonBack, ThirdPersonFront, FirstPerson };

    // Public members for easy runtime tuning
    std::shared_ptr<threepp::PerspectiveCamera> camera_; ///< Controlled camera
    std::shared_ptr<threepp::Object3D> target_;          ///< Target to follow

    // Follow parameters
    float distance_;  ///< Distance from target
    float height_;    ///< Height above target
    float speed_;     ///< Interpolation speed (higher = snappier)

    // Legacy alternate mode parameters
    float altDistance_ = 10.f;
    float altHeight_ = 4.f;
    float defaultFov_ = 60.f;
    float altFov_ = 80.f;

    /// Construct camera controller
    /// @param camera The camera to control
    /// @param target The object to follow
    /// @param distance Distance from target
    /// @param height Height above target
    /// @param followSpeed Interpolation speed (higher = faster following)
    CameraController(std::shared_ptr<threepp::PerspectiveCamera> camera,
                     std::shared_ptr<threepp::Object3D> target,
                     float distance = 10.f,
                     float height = 5.f,
                     float followSpeed = 3.f)
        : camera_(std::move(camera)), target_(std::move(target)),
          distance_(distance), height_(height), speed_(followSpeed),
          thirdDistance_(distance), thirdHeight_(height) {}

    /// Change the follow target at runtime
    /// @param target New target object
    void setTarget(std::shared_ptr<threepp::Object3D> target) {
        target_ = std::move(target);
    }

    /// Update camera position and orientation
    /// @param dt Delta time in seconds
    void update(float dt) const {
        if (!camera_ || !target_) return;

        const float yaw = target_->rotation.y; // assumed radians
        const float s = std::sin(yaw);
        const float c = std::cos(yaw);
        const threepp::Vector3 forward(s, 0.f, c);            // vehicle forward (normalized)
        const threepp::Vector3 right(c, 0.f, -s);             // vehicle right in XZ plane
        const threepp::Vector3 up(0.f, 1.f, 0.f);             // world up

        threepp::Vector3 desired; // target camera position per mode
        threepp::Vector3 lookTarget = target_->position; // where the camera should look
         bool useAxisSmoothing = true;

         switch (mode_) {
             case CameraMode::ThirdPersonBack: {
                desired = target_->position + threepp::Vector3(0.f, thirdHeight_, 0.f) + threepp::Vector3(forward.x * -thirdDistance_, 0.f, forward.z * -thirdDistance_);
                lookTarget = target_->position + threepp::Vector3(0.f, 1.5f, 0.f); // look slightly upward by raising target
                 break;
             }
             case CameraMode::ThirdPersonFront: {
                desired = target_->position + threepp::Vector3(0.f, frontHeight_, 0.f) + threepp::Vector3(forward.x * frontDistance_, 0.f, forward.z * frontDistance_);
                lookTarget = target_->position;
                 break;
             }
             case CameraMode::FirstPerson: { // repurposed as Side view
                 // Lateral offset to the car's right side with some height
                 desired = target_->position + threepp::Vector3(0.f, fpHeight_, 0.f) + threepp::Vector3(right.x * fpForward_, 0.f, right.z * fpForward_);
                // Look directly at the car from the side
                lookTarget = target_->position;
                 useAxisSmoothing = true; // smooth like third-person
                 break;
             }
         }

         if (useAxisSmoothing) {
            // Decompose motion into vehicle-local axes; snap forward/back, smooth side/up.
            const threepp::Vector3 curr = camera_->position;
            const threepp::Vector3 delta = desired - curr;

            const float dFwd = delta.dot(forward);
            const float dLat = delta.dot(right);
            const float dUp = delta.dot(up);

            const float alpha = std::clamp(speed_ * dt, 0.f, 1.f);

            const threepp::Vector3 step =
                    threepp::Vector3(forward.x * dFwd, 0.f, forward.z * dFwd) +
                    threepp::Vector3(right.x * (dLat * alpha), 0.f, right.z * (dLat * alpha)) +
                    threepp::Vector3(0.f, dUp * alpha, 0.f);

            const threepp::Vector3 next = curr + step;
            camera_->position.set(next.x, next.y, next.z);
            camera_->lookAt(lookTarget);
         } else {
            // Legacy branch (unused now)
            camera_->position.set(desired.x, desired.y, desired.z);
            const threepp::Vector3 lookPoint = desired + threepp::Vector3(forward.x * 10.f, 0.f, forward.z * 10.f);
            camera_->lookAt(lookPoint);
         }
    }

    // Quick live tuning of follow parameters
    void setParams(float distance, float height, float speed) {
        distance_ = distance; height_ = height; speed_ = speed;
        thirdDistance_ = distance; thirdHeight_ = height; // keep third-person back in sync
    }

    // Cycle camera mode: third-back -> third-front -> side -> ...
    void cycleMode() {
        if (mode_ == CameraMode::ThirdPersonBack) {
            setMode(CameraMode::ThirdPersonFront);
        } else if (mode_ == CameraMode::ThirdPersonFront) {
            setMode(CameraMode::FirstPerson);
        } else { // Side view
            setMode(CameraMode::ThirdPersonBack);
        }
    }

    // Explicitly set mode and apply FOV/profile immediately
    void setMode(CameraMode m) {
        mode_ = m;
        if (!camera_) return;
        switch (mode_) {
            case CameraMode::ThirdPersonBack:
                camera_->fov = thirdFov_;
                break;
            case CameraMode::ThirdPersonFront:
                camera_->fov = frontFov_;
                break;
            case CameraMode::FirstPerson: // Side view FOV
                camera_->fov = fpFov_;
                break;
        }
        camera_->updateProjectionMatrix();
    }

    // Backward-compatible toggle: switches between default and alt third-person back profile
    void togglePerspective() {
        useAlt_ = !useAlt_;
        if (useAlt_) {
            thirdDistance_ = altDistance_;
            thirdHeight_ = altHeight_;
            thirdFov_ = altFov_;
        } else {
            thirdDistance_ = distance_;
            thirdHeight_ = height_;
            thirdFov_ = defaultFov_;
        }
        setMode(mode_); // re-apply FOV for current mode
    }

    // Mode parameters (public for quick tuning if desired)
    float thirdDistance_ = 9.f;
    float thirdHeight_ = -3.f;  // lowered from 3.5f
    float thirdFov_ = 60.f;

    float frontDistance_ = 7.f;
    float frontHeight_ = 4.2f;
    float frontFov_ = 60.f;

    // Side view parameters (reusing fp* names for compatibility)
    float fpHeight_ = 3.5f;   // vertical offset for side view
    float fpForward_ = 8.0f;  // lateral distance to the side (uses 'right' axis)
     float fpFov_ = 60.0f;     // narrower FOV for side view

private:
    bool useAlt_{false};
    mutable CameraMode mode_{CameraMode::ThirdPersonBack};
};
