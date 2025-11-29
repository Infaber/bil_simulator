#pragma once

#include <threepp/threepp.hpp>
#include <memory>
#include "scene/Environment.hpp"

class PhysicsWorld;
class TerrainStreamer;

// LineFollowerMode
// -----------------
// Sensor-driven lane following that samples lane edges via raycasts and
// optionally uses the streamed centerline data for guidance.
class LineFollowerMode {
public:
    struct DriveInput {
        float steer{0.0f};
        float throttle{0.0f};
        float brake{0.0f};
        bool valid{false};
    };

    LineFollowerMode(
        std::shared_ptr<threepp::PerspectiveCamera> camera,
        threepp::GLRenderer& renderer,
        const EnvironmentConfig& cfg,
        TerrainStreamer* streamer
    );

    DriveInput update(const PhysicsWorld& world, float dt);

    void setEnabled(bool enabled) { enabled_ = enabled; }
    [[nodiscard]] bool isEnabled() const { return enabled_; }

private:
    EnvironmentConfig cfg_{};
    TerrainStreamer* streamer_{nullptr};
    std::shared_ptr<threepp::PerspectiveCamera> camera_;
    bool enabled_{false};
    float previousSteer_{0.0f};
    float integralError_{0.0f};
    float lastError_{0.0f};
};
