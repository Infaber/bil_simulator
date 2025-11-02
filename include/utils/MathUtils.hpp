#pragma once

#include <string>
#include <threepp/math/Vector3.hpp>

// Math Utilities
// --------------
// Common mathematical helper functions used across the codebase.
// All functions are inline for zero-cost abstraction.

namespace utils {

// String Utilities
// ----------------

/// Check if a string starts with a given prefix
/// @param s The string to check
/// @param prefix The prefix to look for
/// @return true if s starts with prefix
inline bool startsWith(const std::string& s, const char* prefix) {
    return s.rfind(prefix, 0) == 0;
}

// 2D Geometry Utilities
// ----------------------

/// Compute a perpendicular vector in the XZ plane (Y=0)
/// Rotates the input tangent 90 degrees counterclockwise in 2D
/// @param tangent Input direction vector (should be normalized)
/// @return Normalized perpendicular vector
inline threepp::Vector3 perpendicular2D(const threepp::Vector3& tangent) {
    threepp::Vector3 perpendicular(-tangent.z, 0, tangent.x);
    perpendicular.normalize();
    return perpendicular;
}

/// Compute a smoothed tangent at a point along a polyline
/// Uses neighboring points for smooth results at path vertices
/// @param points Array of path points
/// @param count Total number of points in the array
/// @param index Index of the point to compute tangent for
/// @return Normalized tangent vector (Y component zeroed)
inline threepp::Vector3 computeTangent(const threepp::Vector3* points, size_t count, size_t index) {
    threepp::Vector3 tangent;

    if (index == 0) {
        // First point: use forward difference
        tangent = points[1] - points[0];
    } else if (index == count - 1) {
        // Last point: use backward difference
        tangent = points[index] - points[index - 1];
    } else {
        // Middle points: use central difference for smoothness
        tangent = points[index + 1] - points[index - 1];
    }

    // Project to XZ plane and normalize
    tangent.y = 0.f;
    if (tangent.length() < 1e-5f) {
        tangent.set(1.f, 0.f, 0.f); // Fallback to X-axis
    }
    tangent.normalize();

    return tangent;
}

} // namespace utils

