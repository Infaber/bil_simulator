#pragma once

#include <string>
#include <threepp/threepp.hpp>

struct CarSpec {
    std::string name;

    // Tuning parameters
    float maxSpeed{100.f};
    float accel{140.f};
    float brake{150.f};
    float friction{4.f};
    float turnRate{2.f};

    // Visuals
    threepp::Color color{threepp::Color::red};
    float scale{1.0f};
    std::string modelPath{"assets/lambo.obj"}; // default asset
};

