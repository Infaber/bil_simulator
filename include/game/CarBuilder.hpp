#pragma once
#include <memory>
#include <vector>
#include <tuple>
#include <threepp/threepp.hpp>
#include "game/CarSpec.hpp"

namespace game {

// BuiltCar
// --------
// Result of building a car from a CarSpec.
// Contains the visual mesh hierarchy and wheel animation data.
struct BuiltCar {
    std::shared_ptr<threepp::Group> root; ///< Car root group (add to scene)

    /// Wheel animation data for each wheel
    /// Tuple contains: (pivot object, rotation axis, visual radius)
    std::vector<std::tuple<threepp::Object3D*, threepp::Vector3, float>> wheels;
};

/// Build a complete car from specification
///
/// Process:
///   1. Load car body and wheel OBJ models
///   2. Create pivot hierarchy for wheel animation
///   3. Apply materials and compute normals
///   4. Auto-scale to target size
///   5. Setup shadow casting
///
/// @param spec Car specification (model paths, scale, color)
/// @return BuiltCar with root group and wheel data
/// @throws std::runtime_error if required models are missing
BuiltCar buildCar(const CarSpec& spec);

} // namespace game
