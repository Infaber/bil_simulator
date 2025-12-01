#pragma once
#include <memory>
#include <vector>
#include <tuple>
#include <threepp/threepp.hpp>
#include "game/CarSpec.hpp"

namespace game {

// Built car with visual mesh and wheel animation data
struct BuiltCar {
    std::shared_ptr<threepp::Group> root; // Add to scene
    std::vector<std::tuple<threepp::Object3D*, threepp::Vector3, float>> wheels; // pivot, axis, radius
};

// Build complete car: loads OBJs, creates pivot hierarchy, applies materials, auto-scales
BuiltCar buildCar(const CarSpec& spec);

}

