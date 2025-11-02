#pragma once

#include <string>
#include <threepp/threepp.hpp>

struct CarSpec {
    std::string name{"Lamborghini Aventador"};

    // Visuals and asset
    threepp::Color color{threepp::Color::red}; // used only for fallback primitives or when MTL is missing
    float scale{1.0f};
    std::string modelPath{"assets/cars/aventador/lambobody.obj"}; // body OBJ

    // Legacy: single wheels file (if provided)
    std::string wheelsModelPath{};

    // New: split wheels
    std::string frontWheelsModelPath{"assets/cars/aventador/lambofrontwh.obj"};
    std::string rearWheelsModelPath{"assets/cars/aventador/lamborearwh.obj"};
};
