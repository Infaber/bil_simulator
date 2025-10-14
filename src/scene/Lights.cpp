// Lights.cpp
#include "scene/Lights.hpp"
using namespace threepp;

std::shared_ptr<Group> createLights() {
    auto group = Group::create();

    auto ambient = AmbientLight::create(Color::white, 0.5f);
    auto sun = DirectionalLight::create(Color::white, 1.0f);
    sun->position.set(5, 10, 5);

    group->add(ambient);
    group->add(sun);

    return group;
}
