#include "game/CarCatalog.hpp"
#include "game/CarSpec.hpp"

namespace CarCatalog {

const std::vector<CarSpec>& all() {
    static const std::vector<CarSpec> specs = [] {
        std::vector<CarSpec> v;
        // Prebuilt, fixed catalog. Keep a few variants to pick from without scanning the filesystem.
        {
            CarSpec s;
            s.name = "Aventador R";
            s.color = threepp::Color(0.85f, 0.1f, 0.1f);
            s.scale = 1.225f;
            s.modelPath = "assets/cars/aventador/lambobody.obj";
            s.frontWheelsModelPath = "assets/cars/aventador/lambofrontwh.obj";
            s.rearWheelsModelPath = "assets/cars/aventador/lamborearwh.obj";
            s.wheelsModelPath.clear();
            v.push_back(s);
        }
        {
            CarSpec s;
            s.name = "Aventador G";
            s.color = threepp::Color(0.15f, 0.8f, 0.2f);
            s.scale = 1.225f;
            s.modelPath = "assets/cars/aventador/lambobody.obj";
            s.frontWheelsModelPath = "assets/cars/aventador/lambofrontwh.obj";
            s.rearWheelsModelPath = "assets/cars/aventador/lamborearwh.obj";
            s.wheelsModelPath.clear();
            v.push_back(s);
        }
        {
            CarSpec s;
            s.name = "Aventador B";
            s.color = threepp::Color(0.1f, 0.35f, 0.9f);
            s.scale = 1.225f;
            s.modelPath = "assets/cars/aventador/lambobody.obj";
            s.frontWheelsModelPath = "assets/cars/aventador/lambofrontwh.obj";
            s.rearWheelsModelPath = "assets/cars/aventador/lamborearwh.obj";
            s.wheelsModelPath.clear();
            v.push_back(s);
        }
        return v;
    }();
    return specs;
}

}
