#include "game/sensors/Sensors.hpp"
#include "physics/PhysicsWorld.hpp"
#include "scene/TerrainStreamer.hpp"
#include "scene/Environment.hpp"
#include <cmath>
#include <numbers>

namespace sensors {

Sample DistanceSensor::raycast(const btVector3& origin, const btVector3& dir, float maxDist) const {
    Sample s{}; if (!world_) return s;
    btVector3 hit; float frac = 0.f;
    if (world_->raycast(origin, origin + dir.normalized() * maxDist, hit, frac)) {
        s.hit = true; s.point = hit; s.distance = (hit - origin).length();
    } else {
        s.hit = false; s.distance = maxDist;
    }
    return s;
}

std::vector<float> LidarSensor::sweep(const btTransform& carTr, float arcDeg, int samples, float maxDist) const {
    std::vector<float> result(samples, maxDist);
    if (!world_ || samples <= 0) return result;

    const btVector3 origin = carTr.getOrigin() + btVector3(0, 0.3f, 0);
    const btVector3 forward = carTr.getBasis().getColumn(2), right = carTr.getBasis().getColumn(0);
    const float degToRad = static_cast<float>(std::numbers::pi) / 180.0f, halfRad = arcDeg * 0.5f * degToRad;

    for (int i = 0; i < samples; ++i) {
        float t = samples == 1 ? 0.f : (static_cast<float>(i) / (samples - 1)) * 2.f - 1.f;
        float ang = t * halfRad;
        btVector3 dir = (forward * std::cos(ang) + right * std::sin(ang)).normalized();
        btVector3 hit; float frac = 0.f;
        result[i] = world_->raycast(origin, origin + dir * maxDist, hit, frac) ? (hit - origin).length() : maxDist;
    }
    return result;
}

float ColorSensor::sampleCenterLine(float x, float z) const {
    const float centerX = streamer_ ? streamer_->getCenterlineX(z) : (cfg_ ? cfg_->curveAmp * std::sin(cfg_->curveFreq * z) : 0.f);
    constexpr float laneHalfWidth = 0.15f;
    const float dist = std::fabs(x - centerX);
    return dist < laneHalfWidth ? (1.0f - (dist / laneHalfWidth)) : 0.0f;
}

threepp::Vector3 CameraSensor::forward() const {
    if (!cam_) return {0, 0, -1};
    threepp::Vector3 dir(0, 0, -1);
    dir.applyQuaternion(cam_->quaternion);
    dir.normalize();
    return dir;
}

}
