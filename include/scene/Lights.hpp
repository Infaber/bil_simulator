// Lights.hpp
#pragma once
#include "threepp/threepp.hpp"

// createLights
// -------------
// Returns a small lighting rig as a Group containing:
// - AmbientLight for base illumination
// - DirectionalLight ("sun") as the main key light
// Caller owns the returned Group and can add it to the scene.
std::shared_ptr<threepp::Group> createLights();
