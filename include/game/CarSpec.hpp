#pragma once

#include <string>
#include <threepp/threepp.hpp>

struct CarSpec {
    std::string name;

    // Visuals and asset
    threepp::Color color{threepp::Color::red}; // used only for fallback primitives or when MTL is missing
    float scale{1.0f};
    std::string modelPath{"assets/lambo.obj"}; // default asset
};
