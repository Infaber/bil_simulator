#pragma once

#include <string>
#include <threepp/threepp.hpp>

struct CarSpec {
    std::string name{"Lamborghini Aventador"};
    threepp::Color color{threepp::Color::red}; // fallback color
    float scale{1.0f};
    std::string modelPath{"assets/cars/aventador/LamboBody.obj"};
    std::string wheelsModelPath{}; // unified wheels optional
    std::string frontWheelsModelPath{"assets/cars/aventador/LamboFrontWh.obj"};
    std::string rearWheelsModelPath{"assets/cars/aventador/LamboRearWh.obj"};
};
