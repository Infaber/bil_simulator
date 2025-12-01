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
    constexpr float SPEED_REF     = 45.0f;

    constexpr float LOOKAHEAD_MIN = 4.0f;
    constexpr float LOOKAHEAD_MAX = 14.0f;

    constexpr float STEER_SMOOTH  = 0.6f;
    constexpr float CURVATURE_GAIN = 1.2f; // stronger steering
}

LineFollowerMode::LineFollowerMode(std::shared_ptr<threepp::PerspectiveCamera> camera,
                                   threepp::GLRenderer&,
                                   const EnvironmentConfig& cfg,
                                   TerrainStreamer* streamer)
        : cfg_(cfg), streamer_(streamer), camera_(std::move(camera)) {}

LineFollowerMode::DriveInput LineFollowerMode::update(const PhysicsWorld& world, float dt) {

    DriveInput out{};
    if (!enabled_) return out;

    btTransform tr;
    if (!world.getCarTransform(tr)) return out;

    btVector3 pos = tr.getOrigin();

    // Car forward vector (+Z in mesh)
    btVector3 fwd = tr.getBasis().getColumn(2);
    fwd.setY(0);
    fwd.normalize();
    fwd = fwd; // your game uses -Z as forward

    btVector3 up(0,1,0);
    btVector3 right = up.cross(fwd);
    right.normalize();

    // ---- Speed-based lookahead ----
    float speed = world.getCarLinearVelocity().length();
    float speedNorm = std::clamp(speed / SPEED_REF, 0.f, 1.f);
    float lookahead = LOOKAHEAD_MIN + (LOOKAHEAD_MAX - LOOKAHEAD_MIN) * speedNorm;

    // ---- The key fix: sample centerline in WORLD FORWARD, not constant +Z ----
    float targetZ = pos.z() + fwd.z() * lookahead;
    float targetX = streamer_
                    ? streamer_->getCenterlineX(targetZ)
                    : cfg_.curveAmp * std::sin(cfg_.curveFreq * targetZ);

    btVector3 target(targetX, pos.y(), targetZ);

    // Local coordinates
    btVector3 to = target - pos;
    float xLocal = to.dot(right);
    float zLocal = to.dot(fwd);

    if (zLocal < 1.0f) {
        out.steer = 0.f;
        out.throttle = kMaxThrottle * 0.6f;
        out.valid = true;
        return out;
    }

    // Pure Pursuit curvature
    float L = std::max(1.f, std::sqrt(xLocal * xLocal + zLocal * zLocal));
    float curvature = 2.f * xLocal / (L * L);

    float steerCmd = std::clamp(-CURVATURE_GAIN * curvature, -1.f, 1.f);

    previousSteer_ += (steerCmd - previousSteer_) * (1.f - STEER_SMOOTH);

    float absCurv = std::fabs(curvature);
    float throttle = std::lerp(kMaxThrottle, kMinThrottle, std::clamp(absCurv * 15.f, 0.f, 1.f));

    out.steer = previousSteer_;
    out.throttle = throttle;
    out.brake = 0.f;
    out.valid = true;

    return out;
}
