#pragma once

#include <threepp/threepp.hpp>
#include <btBulletDynamicsCommon.h>
#include <vector>
#include <memory>

class PhysicsWorld;
class TerrainStreamer;
struct EnvironmentConfig;

namespace sensors {

struct Sample {
    bool hit{false};
    btVector3 point{0, 0, 0};
    btVector3 normal{0, 1, 0};
    float distance{0.f};
};

// DistanceSensor: casts a ray from origin in direction, returns hit info
class DistanceSensor {
public:
    DistanceSensor() = default;
    explicit DistanceSensor(const PhysicsWorld* world) : world_(world) {}

    void setWorld(const PhysicsWorld* world) { world_ = world; }
    Sample raycast(const btVector3& origin, const btVector3& dir, float maxDist) const;

private:
    const PhysicsWorld* world_{nullptr};
};

// LidarSensor: simple planar sweep in XZ around car
class LidarSensor {
public:
    LidarSensor() = default;
    explicit LidarSensor(const PhysicsWorld* world) : world_(world) {}

    void setWorld(const PhysicsWorld* world) { world_ = world; }
    std::vector<float> sweep(const btTransform& carTr, float arcDeg, int samples, float maxDist) const;

private:
    const PhysicsWorld* world_{nullptr};
};

// ColorSensor: samples color of ground by reading material color on the scene mesh below
// Here we approximate using EnvironmentConfig: white center line at road center.
class ColorSensor {
public:
    ColorSensor() = default;
    ColorSensor(const TerrainStreamer* streamer, const EnvironmentConfig* cfg)
        : streamer_(streamer), cfg_(cfg) {}

    void setStreamer(const TerrainStreamer* streamer) { streamer_ = streamer; }
    void setConfig(const EnvironmentConfig* cfg) { cfg_ = cfg; }

    // Returns [0,1] intensity representing how close (x,z) is to the white center line
    float sampleCenterLine(float x, float z) const;

private:
    const TerrainStreamer* streamer_{nullptr};
    const EnvironmentConfig* cfg_{nullptr};
};

// CameraSensor: minimal wrapper around threepp camera to get forward vector
class CameraSensor {
public:
    explicit CameraSensor(std::shared_ptr<threepp::PerspectiveCamera> cam) : cam_(std::move(cam)) {}

    threepp::Vector3 forward() const;
    std::shared_ptr<threepp::PerspectiveCamera> camera() const { return cam_; }

private:
    std::shared_ptr<threepp::PerspectiveCamera> cam_;
};

} // namespace sensors
