#include "game/CarSelection.hpp"
#include "game/CarCatalog.hpp"
#include "threepp/loaders/OBJLoader.hpp"
#include <filesystem>
#include <algorithm>
#include <threepp/math/Box3.hpp>
#include <cmath>

using namespace threepp;

namespace {
    constexpr float kSpacing = 4.0f;
    constexpr float kPreviewScale = 0.7f; // zoom previews a bit more
    constexpr float kSpinSelected = 0.7f;  // rad/s for selected item
}

CarSelection::CarSelection(std::shared_ptr<threepp::Scene> scene)
    : scene_(std::move(scene)), root_(Group::create()) {
    root_->name = "CarSelectionRoot";

    // Copy catalog so we can own a stable vector
    for (const auto& s : CarCatalog::all()) specs_.push_back(s);

    rebuild();
    root_->visible = false;
    // Do not add to scene until show() is called
}

CarSelection::~CarSelection() = default;

void CarSelection::show() {
    if (!root_->parent) {
        scene_->add(root_);
    }
    root_->visible = true;
    updateHighlight();
}

void CarSelection::hide() {
    if (root_) root_->visible = false;
}

bool CarSelection::visible() const {
    return root_ && root_->visible;
}

void CarSelection::next() {
    if (specs_.empty()) return;
    index_ = (index_ + 1) % static_cast<int>(specs_.size());
    // Center the selected item by offsetting root
    root_->position.x = -static_cast<float>(index_) * kSpacing;
    updateHighlight();
}

void CarSelection::prev() {
    if (specs_.empty()) return;
    index_ = (index_ - 1 + static_cast<int>(specs_.size())) % static_cast<int>(specs_.size());
    root_->position.x = -static_cast<float>(index_) * kSpacing;
    updateHighlight();
}

void CarSelection::update(float dt) {
    // Only spin the currently selected item
    if (index_ >= 0 && index_ < static_cast<int>(items_.size())) {
        items_[index_]->rotation.y += kSpinSelected * dt;
    }
}

const CarSpec& CarSelection::currentSpec() const {
    return specs_.at(index_);
}

void CarSelection::rebuild() {
    items_.clear();
    baseScales_.clear();
    root_->children.clear();

    for (size_t i = 0; i < specs_.size(); ++i) {
        const auto& spec = specs_[i];
        auto item = buildPreview(spec);
        item->position.set(static_cast<float>(i) * kSpacing, 0.3f, 0.0f);
        root_->add(item);
        items_.push_back(item);
        // Capture the actual initial uniform scale of the item as the base
        baseScales_.push_back(item->scale.x);
    }
    index_ = 0;
    root_->position.x = 0;
    updateHighlight();
}

void CarSelection::updateHighlight() {
    for (size_t i = 0; i < items_.size(); ++i) {
        const float base = baseScales_.at(i);
        const bool isSel = (static_cast<int>(i) == index_);
        const float s = isSel ? base * 1.2f : base;
        items_[i]->scale.set(s, s, s);
        // Slight vertical offset for selected
        items_[i]->position.y = isSel ? 0.5f : 0.3f;
        // Reset rotation for all non-selected (and also selected so it starts from "forward")
        items_[i]->rotation.y = 0.0f;
    }
}

std::shared_ptr<threepp::Object3D> CarSelection::buildPreview(const CarSpec& spec) {
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    const std::string objPath = std::string(PROJECT_SOURCE_DIR) + "/" + spec.modelPath;

    // Try to load the real model for preview; if missing, use a box
    try {
        if (!std::filesystem::exists(objPath)) throw std::runtime_error("obj not found");

        threepp::OBJLoader loader;
        auto group = loader.load(objPath);

        // Determine scale: for discovered cars under assets/cars/*, auto-scale; otherwise legacy 0.01
        const bool isDiscovered = (spec.modelPath.find("assets/cars/") != std::string::npos);
        float uniformScale = 0.01f;
        if (isDiscovered) {
            auto prevScale = group->scale;
            group->scale.set(1, 1, 1);
            threepp::Box3 box; box.setFromObject(*group);
            threepp::Vector3 size; box.getSize(size);
            float maxDim = std::max({size.x, size.y, size.z});
            if (maxDim > 0.00001f && std::isfinite(maxDim)) {
                const float target = 4.5f; // ~car length
                uniformScale = target / maxDim;
            }
            group->scale.copy(prevScale);
        }

        group->scale.set(uniformScale, uniformScale, uniformScale);
        group->scale.multiplyScalar(spec.scale * kPreviewScale);
        group->traverse([&](threepp::Object3D& obj) {
            if (auto mesh = dynamic_cast<threepp::Mesh*>(&obj)) {
                if (mesh->geometry()->getAttribute("normal") == nullptr) {
                    mesh->geometry()->computeVertexNormals();
                }
                // Preserve OBJ/MTL materials; only assign a basic one if missing
                if (!mesh->material()) {
                    auto mat = threepp::MeshPhongMaterial::create();
                    mat->color = spec.color;
                    mat->shininess = 80;
                    mesh->material() = mat;
                }
                mesh->castShadow = true; mesh->receiveShadow = true;
            }
        });
        return group;
    } catch (...) {
        auto mat = MeshPhongMaterial::create();
        mat->color = spec.color;
        mat->shininess = 80;
        auto geo = BoxGeometry::create(1.5, 0.6, 2.8);
        auto mesh = Mesh::create(geo, mat);
        mesh->castShadow = true;
        mesh->receiveShadow = true;
        auto g = Group::create();
        g->add(mesh);
        g->scale.multiplyScalar(spec.scale * kPreviewScale);
        return g;
    }
}
