#include "game/CarSelection.hpp"
#include "game/CarCatalog.hpp"
#include "threepp/loaders/OBJLoader.hpp"
#include <filesystem>

using namespace threepp;

namespace {
    constexpr float kSpacing = 4.0f;
    constexpr float kPreviewScale = 0.6f; // shrink previews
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

void CarSelection::update(float /*dt*/) {
    // No-op for now: simple immediate positioning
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
        const float s = (static_cast<int>(i) == index_) ? base * 1.2f : base;
        items_[i]->scale.set(s, s, s);
        // Slight vertical offset for selected
        items_[i]->position.y = (static_cast<int>(i) == index_) ? 0.5f : 0.3f;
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
        group->scale.set(0.01f, 0.01f, 0.01f);
        group->scale.multiplyScalar(spec.scale * kPreviewScale);
        group->traverse([&](threepp::Object3D& obj) {
            if (auto mesh = dynamic_cast<threepp::Mesh*>(&obj)) {
                if (mesh->geometry()->getAttribute("normal") == nullptr) {
                    mesh->geometry()->computeVertexNormals();
                }
                auto mat = threepp::MeshPhongMaterial::create();
                mat->color = spec.color;
                mat->shininess = 80;
                mesh->material() = mat;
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
