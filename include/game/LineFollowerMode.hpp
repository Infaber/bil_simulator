#pragma once

#include <threepp/threepp.hpp>
#include <memory>
#include "scene/Environment.hpp"

class PhysicsWorld;

// LineFollowerMode
// ----------------
// Uses computer vision (OpenCV) to detect lane markings and automatically
// steer the car to follow the road centerline.
//
// Features:
//   - Edge detection and lane line extraction
//   - Calculates steering angle based on lane position
//   - Returns autonomous driving inputs
//
// Usage:
//   1. Create with camera and renderer references
//   2. Call update() each frame to get autonomous driving inputs
//   3. Enable/disable as needed
class LineFollowerMode {
public:
    struct DriveInput {
        float steer{0.0f};      // -1.0 to 1.0
        float throttle{0.0f};   // 0.0 to 1.0
        float brake{0.0f};      // 0.0 to 1.0
        bool valid{false};      // Whether lane detection succeeded
    };

    LineFollowerMode(
        std::shared_ptr<threepp::PerspectiveCamera> camera,
        threepp::GLRenderer& renderer,
        const EnvironmentConfig& cfg
    );

    // World-based lane following: computes steering & throttle each frame
    DriveInput update(const PhysicsWorld& world, float dt);

    // Enable/disable autonomous mode
    void setEnabled(bool enabled) {
        if (enabled != enabled_) {
            // Reset steering smoothing when toggling mode
            previousSteer_ = 0.0f;
        }
        enabled_ = enabled;
    }
    bool isEnabled() const { return enabled_; }

    // Configuration
    void setTargetSpeed(float speed) { targetSpeed_ = speed; }
    void setSteeringGain(float gain) { steeringGain_ = gain; }

private:
    std::shared_ptr<threepp::PerspectiveCamera> camera_;
    threepp::GLRenderer& renderer_;
    EnvironmentConfig cfg_{};

    bool enabled_{false};
    float targetSpeed_{20.0f};
    float steeringGain_{1.2f};

    // Steering smoothing
    float previousSteer_{0.0f};
    float smoothing_{0.35f};
};
