/**
 * Line-Following Controller using Pure Pursuit algorithm. (previously PID-based, which didnt work well)
 * This autonomous driving system keeps the car centered on lane marking.
 * by calculating steering commands to reach a point on the centerline.
 *
 * Algorithm overview:
 * 1. Pick a lookahead point ahead on the road centerline (distance varies with speed)
 * 2. Calculate curvature needed to reach that point from current position
 * 3. Convert curvature to steering angle
 * 4. Adjust throttle based on path curvature (slow down for sharp turns)
 *
 * All values are fine-tuned to get maximum smoothness.
 */

#include "game/LineFollowerMode.hpp"
#include "physics/PhysicsWorld.hpp"
#include "scene/TerrainStreamer.hpp"
#include <btBulletDynamicsCommon.h>
#include <algorithm>
#include <cmath>

using namespace threepp;

namespace {
    // Throttle limits - max speed on straights, minimum on tight curves
    constexpr float kMaxThrottle   = 0.75f;
    constexpr float kMinThrottle   = 0.30f;

    // Reference speed for forward look scaling (units/sec)
    constexpr float SPEED_REF      = 45.0f;

    // look distance range: closer at low speed, farther at high speed
    constexpr float LOOKAHEAD_MIN  = 4.0f;
    constexpr float LOOKAHEAD_MAX  = 14.0f;

    // Steering smoothing factor: 0 = instant, 1 = no change
    constexpr float STEER_SMOOTH   = 0.6f;

    // Gain for converting curvature to steering command
    constexpr float CURVATURE_GAIN = 1.2f;
}

LineFollowerMode::LineFollowerMode(std::shared_ptr<threepp::PerspectiveCamera> camera,
                                   threepp::GLRenderer&,
                                   const EnvironmentConfig& cfg,
                                   TerrainStreamer* streamer)
    : cfg_(cfg), streamer_(streamer), camera_(std::move(camera)) {}

    // Pure Pursuit Controller: classic path-following algorithm for autonomous vehicles
    // Pure Pursuit formula: curvature = 2 * sin(α) / L
    // where α is the angle to the lookahead point and L is the distance to it.

LineFollowerMode::DriveInput LineFollowerMode::update(const PhysicsWorld& world, float dt) {
    DriveInput out{};
    if (!enabled_) return out;

    // Get car's current position and orientation from physics
    btTransform tr;
    if (!world.getCarTransform(tr)) return out;

    btVector3 pos = tr.getOrigin();

    // Car's forward vector (column 2 of rotation matrix)
    btVector3 fwd = tr.getBasis().getColumn(2);
    fwd.setY(0);  // Project to ground plane
    fwd.normalize();

    // Build car's local coordinate frame for steering calculation
    btVector3 up(0, 1, 0);
    btVector3 right = up.cross(fwd);  // Right = Up × Forward
    right.normalize();

    // Adaptive lookahead: faster speeds need longer lookahead distance
    float speed = world.getCarLinearVelocity().length();
    float speedNorm = std::clamp(speed / SPEED_REF, 0.f, 1.f);
    float lookahead = LOOKAHEAD_MIN + (LOOKAHEAD_MAX - LOOKAHEAD_MIN) * speedNorm;

    // Target point is ahead along road (world +Z), not car's forward
    // This is critical: road is Z-aligned, so we look ahead in world space
    float targetZ = pos.z() + lookahead;
    float targetX = streamer_ ? streamer_->getCenterlineX(targetZ)
                              : cfg_.curveAmp * std::sin(cfg_.curveFreq * targetZ);
    btVector3 target(targetX, pos.y(), targetZ);

    // Express target point
    btVector3 to = target - pos;
    float xLocal = to.dot(right);  // ppositive = right of car)
    float zLocal = to.dot(fwd);    // Forward distance along car's heading

    // target behind car
    if (zLocal < 1.0f) {
        out.steer = 0.f;
        out.throttle = kMaxThrottle * 0.6f;
        out.valid = true;
        return out;
    }

    // Pure Pursuit curvature
    float L = std::max(1.f, std::sqrt(xLocal * xLocal + zLocal * zLocal));

    // Positive curvature = turn left, negative = turn right
    float curvature = 2.f * xLocal / (L * L);

    // Convert curvature to steering command (-1 = full left, +1 = full right)
    float steerCmd = std::clamp(-CURVATURE_GAIN * curvature, -1.f, 1.f);

    // smoothing
    previousSteer_ += (steerCmd - previousSteer_) * (1.f - STEER_SMOOTH);

    // Throttle control
    float absCurv = std::fabs(curvature);
    float throttle = std::lerp(kMaxThrottle, kMinThrottle, std::clamp(absCurv * 15.f, 0.f, 1.f));

    out.steer = previousSteer_;
    out.throttle = throttle;
    out.brake = 0.f;
    out.valid = true;

    return out;
}
