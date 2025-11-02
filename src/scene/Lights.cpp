#include "scene/Lights.hpp"

using namespace threepp;

std::shared_ptr<Group> createLights() {
    auto lightGroup = Group::create();

    // Ambient light for soft global illumination
    // Prevents completely black shadows and provides base visibility
    constexpr float ambientIntensity = 0.5f;
    auto ambientLight = AmbientLight::create(Color::white, ambientIntensity);

    // Directional light simulating sunlight
    // Positioned at an angle for natural outdoor lighting
    constexpr float sunIntensity = 1.0f;
    auto sunLight = DirectionalLight::create(Color::white, sunIntensity);
    sunLight->position.set(5.f, 10.f, 5.f); // Above and to the side
    sunLight->castShadow = true; // Enable shadow casting

    // Add lights to group
    lightGroup->add(ambientLight);
    lightGroup->add(sunLight);

    return lightGroup;
}
