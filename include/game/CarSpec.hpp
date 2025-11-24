#pragma once

#include <string>
#include <threepp/threepp.hpp>

// CarSpec
// -------
// Specification for a car's visual appearance and assets.
// Contains paths to 3D models and visual properties.
//
// Usage:
//   - Create with default (Aventador) or customize
//   - Pass to buildCar() to load and construct the car
struct CarSpec {
    // Display name
    std::string name{"Lamborghini Aventador"};

    // Visual properties
    threepp::Color color{threepp::Color::red}; ///< Fallback color when materials missing
    float scale{1.0f};                          ///< Uniform scale multiplier

    // Car body model (required)
    std::string modelPath{"assets/cars/aventador/LamboBody.obj"};

    // Wheel models (optional - supports split or unified wheels)
    std::string wheelsModelPath{};              ///< Legacy: all wheels in one file
    std::string frontWheelsModelPath{"assets/cars/aventador/LamboFrontWh.obj"};
    std::string rearWheelsModelPath{"assets/cars/aventador/LamboRearWh.obj"};
};
