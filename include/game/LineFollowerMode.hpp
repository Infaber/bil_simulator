#pragma once
#include <threepp/threepp.hpp>
#include <memory>
#include "scene/Environment.hpp"

class PhysicsWorld;
class TerrainStreamer;

// Sensor-driven lane-following AI
class LineFollowerMode {
public:
    struct DriveInput { float steer{}, throttle{}, brake{}; bool valid{}; };

    LineFollowerMode(std::shared_ptr<threepp::PerspectiveCamera> camera,
                     threepp::GLRenderer& renderer, const EnvironmentConfig& cfg,
                     TerrainStreamer* streamer);

    DriveInput update(const PhysicsWorld& world, float dt);
    void setEnabled(bool enabled) { enabled_ = enabled; }
    [[nodiscard]] bool isEnabled() const { return enabled_; }

private:
    EnvironmentConfig cfg_;
    TerrainStreamer* streamer_{};
    std::shared_ptr<threepp::PerspectiveCamera> camera_;
    bool enabled_{};
    float previousSteer_{}, integralError_{}, lastError_{};
    float smoothSteer_{}, integral_{}, prevError_{};
};
