// Lights.cpp
#include "scene/Lights.hpp"
using namespace threepp;

// createLights
// Builds a simple lighting rig suitable for an outdoor scene:
// - Ambient light provides soft fill so shaded sides are visible
// - Directional light acts as the "sun" casting shadows and highlights
std::shared_ptr<Group> createLights() {
    auto group = Group::create();

    // Base fill to avoid harsh black shadows
    auto ambient = AmbientLight::create(Color::white, 0.5f);

    // Sun/Key light: enable shadows at a slight angle
    auto sun = DirectionalLight::create(Color::white, 1.0f);
    sun->position.set(5, 10, 5);

    group->add(ambient);
    group->add(sun);

    return group;
}
