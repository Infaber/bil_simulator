#pragma once
#include <memory>
#include <vector>
#include <tuple>
#include <threepp/threepp.hpp>
#include "game/CarSpec.hpp"

namespace game {

struct BuiltCar {
    std::shared_ptr<threepp::Group> root; // car root group to add to scene
    // For each wheel: pivot object to rotate, local axis vector (normalized), and visual radius
    std::vector<std::tuple<threepp::Object3D*, threepp::Vector3, float>> wheels;
};

// Build the visual car from spec: loads body/wheels, scales, applies materials,
// splits dual-wheel meshes, recenters each wheel, and returns the root plus wheel data.
BuiltCar buildCar(const CarSpec& spec);

} // namespace game

