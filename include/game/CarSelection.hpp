#pragma once

#include <threepp/threepp.hpp>
#include <memory>
#include <vector>
#include <string>
#include "game/CarSpec.hpp"

// CarSelection
// -------------
// Small, self-contained selection carousel for choosing a CarSpec.
// - Builds preview objects (model or fallback box) with color and scale from spec
// - Arranges them along X with the selected one highlighted
// - Exposes prev/next/confirm via App wiring
class CarSelection {
public:
    explicit CarSelection(std::shared_ptr<threepp::Scene> scene);
    ~CarSelection();

    void show();
    void hide();
    bool visible() const;

    void next();
    void prev();

    void update(float dt);

    // Access the currently selected spec
    const CarSpec& currentSpec() const;

private:
    std::shared_ptr<threepp::Scene> scene_;
    std::shared_ptr<threepp::Group> root_;

    std::vector<CarSpec> specs_;
    std::vector<std::shared_ptr<threepp::Object3D>> items_;
    std::vector<float> baseScales_;
    int index_{0};

    void rebuild();
    void updateHighlight();
    std::shared_ptr<threepp::Object3D> buildPreview(const CarSpec& spec);
};
