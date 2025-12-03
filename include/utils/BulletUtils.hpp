#pragma once

#include <btBulletDynamicsCommon.h>
#include <threepp/math/Vector3.hpp>
#include <cmath>

// Conversion functions between Bullet Physics and threepp vector types.
// All functions are inline for zero-cost abstraction.

namespace utils {

// Vector Conversions

inline btVector3 toBullet(const threepp::Vector3& v) {
    return btVector3(v.x, v.y, v.z);
}

/// Convert Bullet btVector3 to threepp Vector3
inline threepp::Vector3 fromBullet(const btVector3& v) {
    return threepp::Vector3(static_cast<float>(v.x()),
                           static_cast<float>(v.y()),
                           static_cast<float>(v.z()));
}


// Rotation Conversions
inline float yawFromBasis(const btMatrix3x3& basis) {
    const btVector3 forward = basis.getColumn(2); // Z column represents forward direction
    return std::atan2(static_cast<float>(forward.x()),
                     static_cast<float>(forward.z()));
}

} // namespace utils

