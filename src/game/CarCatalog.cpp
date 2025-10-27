#include "game/CarCatalog.hpp"
#include "game/CarSpec.hpp"
#include <filesystem>
#include <algorithm>
#include <string>
#include <cctype>
#include <fstream>

namespace CarCatalog {

namespace {

// Build a prettier display name from a directory name (replace '_'/'-' with space, capitalize words)
std::string prettifyName(const std::string& dirName) {
    std::string s = dirName;
    std::replace(s.begin(), s.end(), '_', ' ');
    std::replace(s.begin(), s.end(), '-', ' ');
    bool cap = true;
    for (char& c : s) {
        if (std::isspace(static_cast<unsigned char>(c))) { cap = true; continue; }
        if (cap && std::isalpha(static_cast<unsigned char>(c))) {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            cap = false;
        }
    }
    return s;
}

// Deterministic, pleasant color from name using HSL (used only for fallback primitives)
threepp::Color colorFromName(const std::string& name) {
    std::hash<std::string> hasher;
    const auto hval = hasher(name);
    const float h = static_cast<float>((hval % 360)) / 360.0f; // 0..1
    const float s = 0.6f;
    const float l = 0.5f;
    threepp::Color c;
    c.setHSL(h, s, l);
    return c;
}

void discoverCars(std::vector<CarSpec>& out) {
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    const std::filesystem::path root{std::string(PROJECT_SOURCE_DIR)};
    const std::filesystem::path carsDir = root / "assets" / "cars";

    if (!std::filesystem::exists(carsDir) || !std::filesystem::is_directory(carsDir)) return;

    for (const auto& entry : std::filesystem::directory_iterator(carsDir)) {
        if (!entry.is_directory()) continue;
        const auto& dirPath = entry.path();
        const auto dirName = dirPath.filename().string();

        // Find .obj files in this folder; try to distinguish body vs front/rear wheels
        std::filesystem::path bodyObj; std::filesystem::path frontObj; std::filesystem::path rearObj; std::filesystem::path legacyWheelsObj; std::filesystem::path firstObj;
        for (const auto& sub : std::filesystem::directory_iterator(dirPath)) {
            if (!sub.is_regular_file()) continue;
            const auto ext = sub.path().extension().string();
            if (ext == ".obj" || ext == ".OBJ") {
                if (firstObj.empty()) firstObj = sub.path();
                std::string fname = sub.path().filename().string();
                std::string lower = fname;
                std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c){ return static_cast<char>(std::tolower(c)); });
                if (lower.find("front") != std::string::npos && lower.find("wheel") != std::string::npos) {
                    if (frontObj.empty()) frontObj = sub.path();
                } else if (lower.find("rear") != std::string::npos && lower.find("wheel") != std::string::npos) {
                    if (rearObj.empty()) rearObj = sub.path();
                } else if (lower.find("wheel") != std::string::npos) {
                    if (legacyWheelsObj.empty()) legacyWheelsObj = sub.path();
                } else if (lower.find("body") != std::string::npos || lower.find("chassis") != std::string::npos) {
                    if (bodyObj.empty()) bodyObj = sub.path();
                }
            }
        }
        if (bodyObj.empty() && !firstObj.empty()) bodyObj = firstObj;
        if (bodyObj.empty()) continue; // skip folders without obj

        CarSpec s;
        s.name = prettifyName(dirName);
        s.color = colorFromName(s.name); // fallback color only
        s.scale = 1.0f; // default, can be tuned via optional file

        // Optional overrides
        const auto nameTxt = dirPath / "name.txt";
        if (std::filesystem::exists(nameTxt)) {
            std::ifstream in(nameTxt);
            std::string line; if (std::getline(in, line)) { if (!line.empty()) s.name = line; }
            s.color = colorFromName(s.name);
        }
        const auto scaleTxt = dirPath / "scale.txt";
        if (std::filesystem::exists(scaleTxt)) {
            std::ifstream in(scaleTxt); float val{}; if (in >> val && val > 0.f && val < 1000.f) { s.scale = val; }
        }

        // store as project-relative forward-slashed path(s)
        s.modelPath = std::filesystem::relative(bodyObj, root).generic_string();
        if (!frontObj.empty()) s.frontWheelsModelPath = std::filesystem::relative(frontObj, root).generic_string();
        if (!rearObj.empty()) s.rearWheelsModelPath = std::filesystem::relative(rearObj, root).generic_string();
        if (s.frontWheelsModelPath.empty() && s.rearWheelsModelPath.empty() && !legacyWheelsObj.empty()) {
            s.wheelsModelPath = std::filesystem::relative(legacyWheelsObj, root).generic_string();
        }
        out.push_back(std::move(s));
    }
}

} // namespace

const std::vector<CarSpec>& all() {
    static const std::vector<CarSpec> specs = [] {
        std::vector<CarSpec> v;
        // Keep existing defaults so the project works without any extra assets structure
        {
            CarSpec s;
            s.name = "Aventador R";
            s.color = threepp::Color(0.85f, 0.1f, 0.1f);
            s.scale = 1.225f; s.modelPath = "assets/cars/aventador/lambobody.obj"; s.frontWheelsModelPath = "assets/cars/aventador/lambofrontwh.obj"; s.rearWheelsModelPath = "assets/cars/aventador/lamborearwh.obj"; s.wheelsModelPath.clear();
            v.push_back(s);
        }
        {
            CarSpec s;
            s.name = "Aventador G";
            s.color = threepp::Color(0.15f, 0.8f, 0.2f);
            s.scale = 1.225f; s.modelPath = "assets/cars/aventador/lambobody.obj"; s.frontWheelsModelPath = "assets/cars/aventador/lambofrontwh.obj"; s.rearWheelsModelPath = "assets/cars/aventador/lamborearwh.obj"; s.wheelsModelPath.clear();
            v.push_back(s);
        }
        {
            CarSpec s;
            s.name = "Aventador B";
            s.color = threepp::Color(0.1f, 0.35f, 0.9f);
            s.scale = 1.225f; s.modelPath = "assets/cars/aventador/lambobody.obj"; s.frontWheelsModelPath = "assets/cars/aventador/lambofrontwh.obj"; s.rearWheelsModelPath = "assets/cars/aventador/lamborearwh.obj"; s.wheelsModelPath.clear();
            v.push_back(s);
        }

        // Auto-discover cars placed under assets/cars/<car-id>/*.obj
        discoverCars(v);

        return v;
    }();
    return specs;
}

} // namespace CarCatalog
