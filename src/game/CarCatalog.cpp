#include "game/CarCatalog.hpp"
#include "game/CarSpec.hpp"
#include <filesystem>
#include <algorithm>
#include <string>
#include <cctype>
#include <fstream>
#include <sstream>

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
        const auto dirPath = entry.path();
        const auto dirName = dirPath.filename().string();

        // Find first .obj in this folder
        std::filesystem::path objPath;
        for (const auto& sub : std::filesystem::directory_iterator(dirPath)) {
            if (!sub.is_regular_file()) continue;
            const auto ext = sub.path().extension().string();
            if (ext == ".obj" || ext == ".OBJ") { objPath = sub.path(); break; }
        }
        if (objPath.empty()) continue; // skip folders without obj

        CarSpec s;
        s.name = prettifyName(dirName);
        s.color = colorFromName(s.name); // fallback color only
        s.scale = 1.0f; // default, can be tuned via optional file

        // Optional overrides
        const auto nameTxt = dirPath / "name.txt";
        if (std::filesystem::exists(nameTxt)) {
            std::ifstream in(nameTxt);
            std::string line; if (std::getline(in, line)) { if (!line.empty()) s.name = line; }
            // Re-tint fallback color if name changed
            s.color = colorFromName(s.name);
        }
        const auto scaleTxt = dirPath / "scale.txt";
        if (std::filesystem::exists(scaleTxt)) {
            std::ifstream in(scaleTxt); float val{}; if (in >> val && val > 0.f && val < 1000.f) { s.scale = val; }
        }
        // NOTE: No color/force overrides here anymore; MTL should define appearance.

        // store as project-relative forward-slashed path
        std::string rel = std::filesystem::relative(objPath, root).generic_string();
        s.modelPath = rel;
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
            s.scale = 1.225f; s.modelPath = "assets/lambo.obj";
            v.push_back(s);
        }
        {
            CarSpec s;
            s.name = "Aventador G";
            s.color = threepp::Color(0.15f, 0.8f, 0.2f);
            s.scale = 1.225f; s.modelPath = "assets/lambo.obj";
            v.push_back(s);
        }
        {
            CarSpec s;
            s.name = "Aventador B";
            s.color = threepp::Color(0.1f, 0.35f, 0.9f);
            s.scale = 1.225f; s.modelPath = "assets/lambo.obj";
            v.push_back(s);
        }

        // Auto-discover cars placed under assets/cars/<car-id>/*.obj
        discoverCars(v);

        return v;
    }();
    return specs;
}

} // namespace CarCatalog
