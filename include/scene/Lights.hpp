#pragma once
#include "threepp/threepp.hpp"

/// Create standard lighting setup for outdoor driving scene
///
/// Returns a group containing:
///   - Ambient light: Soft global illumination (intensity 0.5)
///   - Directional light: Sunlight with shadow casting (intensity 1.0)
///
/// The directional light is positioned at (5, 10, 5) for natural
/// outdoor lighting with realistic shadows.
///
/// @return Group containing all lights (add to scene)
std::shared_ptr<threepp::Group> createLights();
