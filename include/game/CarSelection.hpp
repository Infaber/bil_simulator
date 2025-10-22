#pragma once

#include <threepp/threepp.hpp>
#include <memory>
#include <vector>
#include <string>
#include "game/CarSpec.hpp"

// CarSelection (carousel)
// -----------------------
// Simple carousel that lays out all cars along X. Only the selected one is highlighted and spins.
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

    [[nodiscard]] const CarSpec& currentSpec() const;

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
