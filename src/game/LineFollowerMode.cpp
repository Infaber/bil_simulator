#include "game/LineFollowerMode.hpp"
#include "physics/PhysicsWorld.hpp"
#include "scene/TerrainStreamer.hpp"
#include <btBulletDynamicsCommon.h>
#include <algorithm>
#include <cmath>

using namespace threepp;

namespace {
constexpr float kMaxThrottle = 0.75f;
constexpr float kMinThrottle = 0.30f;
constexpr float kBrakeThreshold = 0.9f;
constexpr float kLookahead = 2.0f; // meters ahead for tag check
}

LineFollowerMode::LineFollowerMode(std::shared_ptr<threepp::PerspectiveCamera> camera,
                                   threepp::GLRenderer& /*renderer*/,
                                   const EnvironmentConfig& cfg,
                                   TerrainStreamer* streamer)
    : cfg_(cfg), streamer_(streamer), camera_(std::move(camera)) {}

LineFollowerMode::DriveInput LineFollowerMode::update(const PhysicsWorld& world, float dt) {
    DriveInput out{}; if (!enabled_) return out;

    btTransform carTr; if (!world.getCarTransform(carTr)) return out;
    btVector3 carPos = carTr.getOrigin();
    btVector3 carForward = carTr.getBasis().getColumn(2); carForward.setY(0); carForward.normalize();
    // Treat +Z as canonical forward; if your mesh faces -Z, flip here
    carForward = -carForward; // Option B: code-level flip to align with +Z road forward
    const float dirSign = (carForward.z() >= 0.f) ? 1.f : -1.f;

    // Desired center from streamer cache (fallback to formula internally)
    const float desiredCenterX = streamer_ ? streamer_->getCenterlineX(carPos.z())
                                           : (cfg_.curveAmp * std::sin(cfg_.curveFreq * carPos.z()));
    const float laneHalf = std::max(1.f, cfg_.roadWidth * 0.5f);

    // Physics confidence: raycast down slightly ahead along car's forward to detect centerline collider (userIndex==42)
    const btVector3 lookaheadPos = carPos + carForward * kLookahead;
    const int tag = world.raycastDownTag(lookaheadPos, 2.0f);
    const bool onCenterline = (tag == 42);

    // Error & PID (direction-aware)
    float error = dirSign * ((carPos.x() - desiredCenterX) / laneHalf);
    lastError_ = error;
    integralError_ = std::clamp(integralError_ + error * dt, -1.f, 1.f);

    const float kp = 0.8f;
    const float ki = 0.15f;
    const float kd = 0.25f;
    static float prevError = 0.f;
    float derivative = (error - prevError) / std::max(0.0001f, dt);
    prevError = error;

    float steerCmd = -(kp * error + ki * integralError_ + kd * derivative);
    steerCmd = std::clamp(steerCmd, -1.0f, 1.0f);

    // Smooth steering
    const float smoothing = 0.25f;
    previousSteer_ += (steerCmd - previousSteer_) * (1.0f - smoothing);

    // Throttle/brake
    float absErr = std::fabs(error);
    float throttle = std::lerp(kMaxThrottle, kMinThrottle, absErr);
    if (!onCenterline) throttle = std::min(throttle, 0.4f);
    float brake = absErr > kBrakeThreshold ? 0.35f : 0.0f;

    out.steer = previousSteer_;
    out.throttle = std::clamp(throttle, 0.0f, kMaxThrottle);
    out.brake = brake;
    out.valid = true;
    return out;
}
