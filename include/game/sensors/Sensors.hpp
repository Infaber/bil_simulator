/**
 * Virtual Sensors for Line follwing
 * Distance sensor: single raycast
 * LIDAR: 360° sweep for obstacle detection
 * Color sensor: detect road markings
 * Camera: forward-facing direction
 */

#pragma once

#include <threepp/threepp.hpp>
#include <btBulletDynamicsCommon.h>
#include <vector>
#include <memory>

class PhysicsWorld;
class TerrainStreamer;
struct EnvironmentConfig;

namespace sensors {

// Raycast result with hit information
struct Sample {
    bool hit{};              // Did ray hit anything?
    btVector3 point{};       // World position of hit
    btVector3 normal{0,1,0}; // Surface normal at hit point
    float distance{};        // Distance from ray origin to hit
};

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
