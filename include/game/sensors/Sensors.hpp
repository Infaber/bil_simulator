#pragma once

#include <threepp/threepp.hpp>
#include <btBulletDynamicsCommon.h>
#include <vector>
#include <memory>

class PhysicsWorld;
class TerrainStreamer;
struct EnvironmentConfig;

namespace sensors {

struct Sample { bool hit{}; btVector3 point{}, normal{0,1,0}; float distance{}; };

// Ray-based distance measurement
class DistanceSensor {
public:
    explicit DistanceSensor(const PhysicsWorld* w = nullptr) : world_(w) {}
    void setWorld(const PhysicsWorld* w) { world_ = w; }
    Sample raycast(const btVector3& origin, const btVector3& dir, float maxDist) const;
private:
    const PhysicsWorld* world_{};
};

// Planar LIDAR sweep around vehicle
class LidarSensor {
public:
    explicit LidarSensor(const PhysicsWorld* w = nullptr) : world_(w) {}
    void setWorld(const PhysicsWorld* w) { world_ = w; }
    std::vector<float> sweep(const btTransform& carTr, float arcDeg, int samples, float maxDist) const;
private:
    const PhysicsWorld* world_{};
};

// Detect white centerline proximity
class ColorSensor {
public:
    ColorSensor(const TerrainStreamer* s = nullptr, const EnvironmentConfig* c = nullptr) : streamer_(s), cfg_(c) {}
    void setStreamer(const TerrainStreamer* s) { streamer_ = s; }
    void setConfig(const EnvironmentConfig* c) { cfg_ = c; }
    float sampleCenterLine(float x, float z) const; // [0,1] white line intensity
private:
    const TerrainStreamer* streamer_{}; const EnvironmentConfig* cfg_{};
};

// Camera forward vector
class CameraSensor {
public:
    explicit CameraSensor(std::shared_ptr<threepp::PerspectiveCamera> c) : cam_(std::move(c)) {}
    threepp::Vector3 forward() const;
    std::shared_ptr<threepp::PerspectiveCamera> camera() const { return cam_; }
private:
    std::shared_ptr<threepp::PerspectiveCamera> cam_;
};

}
