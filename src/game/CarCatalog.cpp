#include "game/CarCatalog.hpp"
#include "game/CarSpec.hpp"

namespace CarCatalog {

const std::vector<CarSpec>& all() {
    static const std::vector<CarSpec> specs = [] {
        std::vector<CarSpec> v;
        {
            CarSpec s;
            s.name = "Aventador R";
            s.maxSpeed = 120.f; s.accel = 160.f; s.brake = 150.f; s.friction = 4.0f; s.turnRate = 2.0f;
            s.color = threepp::Color(0.85f, 0.1f, 0.1f);
            s.scale = 1.225f; s.modelPath = "assets/lambo.obj";
            v.push_back(s);
        }
        {
            CarSpec s;
            s.name = "Aventador G";
            s.maxSpeed = 110.f; s.accel = 150.f; s.brake = 160.f; s.friction = 4.5f; s.turnRate = 2.2f;
            s.color = threepp::Color(0.15f, 0.8f, 0.2f);
            s.scale = 1.225f; s.modelPath = "assets/lambo.obj";
            v.push_back(s);
        }
        {
            CarSpec s;
            s.name = "Aventador B";
            s.maxSpeed = 130.f; s.accel = 140.f; s.brake = 145.f; s.friction = 3.8f; s.turnRate = 1.9f;
            s.color = threepp::Color(0.1f, 0.35f, 0.9f);
            s.scale = 1.225f; s.modelPath = "assets/lambo.obj";
            v.push_back(s);
        }
        return v;
    }();
    return specs;
}

} // namespace CarCatalog
