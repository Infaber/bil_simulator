#include "game/CarSelection.hpp"
#include "game/CarCatalog.hpp"
#include "threepp/loaders/OBJLoader.hpp"
#include <filesystem>
#include <algorithm>
#include <threepp/math/Box3.hpp>

using namespace threepp;

namespace {
    constexpr float kSpacing = 5.5f;       // distance between previews along X (slightly increased)
    constexpr float kPreviewScale = 1.0f;  // preview scale
    constexpr float kSpinSpeed = 0.7f;     // rad/s for selected item only
}

CarSelection::CarSelection(std::shared_ptr<threepp::Scene> scene)
    : scene_(std::move(scene)), root_(Group::create()) {
    root_->name = "CarSelectionRoot";

    // Copy catalog so we can own a stable vector
    for (const auto& s : CarCatalog::all()) specs_.push_back(s);

    rebuild();
    root_->visible = false; // add on show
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
    // Spin only the currently selected item
    if (index_ >= 0 && index_ < static_cast<int>(items_.size())) {
        items_[index_]->rotation.y += kSpinSpeed * dt;
    }
}

const CarSpec& CarSelection::currentSpec() const {
    // Provide a safe fallback if catalog is empty or index is invalid
    static const CarSpec kFallback{};
    if (specs_.empty()) return kFallback;
    int idx = index_;
    if (idx < 0 || idx >= static_cast<int>(specs_.size())) idx = 0;
    return specs_[static_cast<size_t>(idx)];
}

void CarSelection::rebuild() {
    items_.clear();
    baseScales_.clear();
    root_->clear();

    for (size_t i = 0; i < specs_.size(); ++i) {
        const auto& spec = specs_[i];
        auto item = buildPreview(spec);
        item->position.set(static_cast<float>(i) * kSpacing, 0.3f, 0.0f);
        root_->add(item);
        items_.push_back(item);
        baseScales_.push_back(item->scale.x);
    }
    index_ = 0;
    root_->position.x = 0;
    updateHighlight();
}

void CarSelection::updateHighlight() {
    // Reset rotation of all non-selected items and keep a consistent scale/height
    for (size_t i = 0; i < items_.size(); ++i) {
        const float base = baseScales_.at(i);
        items_[i]->scale.set(base, base, base);
        items_[i]->position.y = 0.3f;
        if (static_cast<int>(i) != index_) {
            items_[i]->rotation.y = 0.0f;
        }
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
        auto model = loader.load(objPath);

        // If the loaded group contains no meshes, fall back to a simple box
        int meshCount = 0;
        model->traverse([&](threepp::Object3D& obj) {
            if (dynamic_cast<threepp::Mesh*>(&obj)) meshCount++;
        });
        if (meshCount == 0) throw std::runtime_error("obj has no meshes");

        // Autoscale by planar (XZ) size to a consistent target length
        float uniformScale = 0.01f;
        {
            auto prevScale = model->scale;
            model->scale.set(1, 1, 1);
            threepp::Box3 box; box.setFromObject(*model);
            threepp::Vector3 size; box.getSize(size);
            const float planarMax = std::max(size.x, size.z);
            if (planarMax > 0.00001f && std::isfinite(planarMax)) {
                const float target = 4.5f; // ~car length across XZ
                uniformScale = target / planarMax;
            }
            model->scale.copy(prevScale);
        }

        model->scale.set(uniformScale, uniformScale, uniformScale);
        model->scale.multiplyScalar(spec.scale * kPreviewScale);

        // Build a pivot that centers the model in XZ and rests it on the ground (y=0)
        threepp::Box3 postBox; postBox.setFromObject(*model);
        threepp::Vector3 min, max, center; postBox.getCenter(center); min.copy(postBox.min()); max.copy(postBox.max());

        auto pivot = Group::create();
        pivot->add(model);
        // Offset child so bottom sits at y=0 and centered in XZ
        model->position.set(-center.x, -min.y, -center.z);

        // Ensure meshes have normals/materials
        model->traverse([&](threepp::Object3D& obj) {
            if (auto mesh = dynamic_cast<threepp::Mesh*>(&obj)) {
                if (mesh->geometry()->getAttribute("normal") == nullptr) {
                    mesh->geometry()->computeVertexNormals();
                }
                if (!mesh->material()) {
                    auto mat = threepp::MeshPhongMaterial::create();
                    mat->color = spec.color;
                    mat->shininess = 80;
                    mesh->material() = mat;
                }
                mesh->castShadow = true; mesh->receiveShadow = true;
            }
        });
        return pivot;
    } catch (...) {
        auto mat = MeshPhongMaterial::create();
        mat->color = spec.color;
        mat->shininess = 80;
        auto geo = BoxGeometry::create(1.5, 0.6, 2.8);
        auto mesh = Mesh::create(geo, mat);
        mesh->castShadow = true;
        mesh->receiveShadow = true;
        auto pivot = Group::create();
        pivot->add(mesh);
        // Center and ground the primitive
        threepp::Box3 box; box.setFromObject(*pivot);
        threepp::Vector3 min, center; box.getCenter(center); min.copy(box.min());
        mesh->position.set(-center.x, -min.y, -center.z);
        pivot->scale.multiplyScalar(spec.scale * kPreviewScale);
        return pivot;
    }
}
