#include "game/LineFollowerMode.hpp"
#include "physics/PhysicsWorld.hpp"
#include <threepp/threepp.hpp>
#include <algorithm>
#include <cmath>
#include <btBulletDynamicsCommon.h>

using namespace threepp;

namespace {
    inline float clampf(float v, float a, float b){ return std::max(a, std::min(b, v)); }
}

LineFollowerMode::LineFollowerMode(std::shared_ptr<PerspectiveCamera> camera, GLRenderer& renderer, const EnvironmentConfig& cfg)
    : camera_(std::move(camera)), renderer_(renderer), cfg_(cfg) {}

LineFollowerMode::DriveInput LineFollowerMode::update(const PhysicsWorld& world, float /*dt*/) {
    DriveInput out{};
    if (!enabled_) return out;

    // Acquire car transform
    btTransform tr;
    if (!world.getCarTransform(tr)) return out;
    btVector3 pos = tr.getOrigin();

    // Road center function x = curveAmp * sin(curveFreq * z)
    float roadCenterX = cfg_.curveAmp * std::sin(cfg_.curveFreq * pos.z());
    float lateralError = pos.x() - roadCenterX; // +right, -left

    // Normalize by half road width for scale invariance
    float halfRoad = std::max(1.f, cfg_.roadWidth * 0.5f);
    float normalizedError = lateralError / halfRoad; // typically in [-1,1]

    // Simple proportional steering with smoothing
    float rawSteer = -normalizedError * steeringGain_; // negative to steer back towards center
    rawSteer = clampf(rawSteer, -1.f, 1.f);
    float blended = previousSteer_ + (rawSteer - previousSteer_) * (1.f - smoothing_);
    previousSteer_ = blended;

    // Throttle logic: reduce when error large
    float errorMag = std::abs(normalizedError);
    float throttle = (errorMag < 0.2f) ? 0.6f : (errorMag < 0.5f ? 0.4f : 0.25f);

    out.valid = true;
    out.steer = blended;
    out.throttle = throttle;
    out.brake = 0.f;
    return out;
}
