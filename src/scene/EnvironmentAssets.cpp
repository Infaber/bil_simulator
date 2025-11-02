#include "scene/EnvironmentAssets.hpp"
#include <threepp/threepp.hpp>
#include <random>
#include <vector>
#include <string>
#include <filesystem>
#include "threepp/loaders/TextureLoader.hpp"
#include <iostream>

using namespace threepp;
namespace fs = std::filesystem;

EnvironmentAssets::EnvironmentAssets()
    : rng_(std::random_device{}()) {}

void EnvironmentAssets::load() {
    // Enable categories
    enableBuildings_ = true;
    enableTrees_ = true;

    // Shared geometries
    sharedBox_ = BoxGeometry::create(1.f, 1.f, 1.f);
    sharedCylinder_ = CylinderGeometry::create(1.f, 1.f, 1.f, 8);
    sharedSphere_ = SphereGeometry::create(1.f, 12, 10);
    sharedPlane_ = PlaneGeometry::create(1.f, 1.f);

    // Building palette materials (reused across instances)
    buildingMats_.clear();
    {
        Color palette[4] = {
            Color(0.8f, 0.2f, 0.2f),
            Color(0.2f, 0.6f, 0.9f),
            Color(0.9f, 0.75f, 0.2f),
            Color(0.6f, 0.6f, 0.6f)
        };
        for (const auto& c : palette) {
            auto m = MeshPhongMaterial::create();
            m->color = c;
            m->shininess = 20;
            buildingMats_.push_back(m);
        }
    }

    // Tree materials; try load optional textures
    trunkMat_ = MeshPhongMaterial::create();
    trunkMat_->color = Color(0.4f, 0.25f, 0.1f);

    leafMat_ = MeshPhongMaterial::create();
    leafMat_->color = Color(0.1f, 0.5f, 0.15f);
    leafBillboardMat_ = MeshBasicMaterial::create();
    leafBillboardMat_->color = Color(0.1f, 0.5f, 0.15f);

#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    const fs::path root{std::string(PROJECT_SOURCE_DIR)};
    const fs::path treeDir = root / "assets" / "environment" / "trees" / "Tree1";

    try {
        TextureLoader tl;
        // Try known leaf textures
        const char* leafCandidates[] = {
            "Leaves0120_35_S.png",
            "Leaves0142_4_S.png",
            "Leaves0156_1_S.png"
        };
        for (const char* name : leafCandidates) {
            const auto p = treeDir / name;
            if (fs::exists(p)) {
                leafTex_ = tl.load(p.generic_string(), /*flipY*/ false);
                // Note: wrapping/repeat/anisotropy settings omitted for API compatibility
                break;
            }
        }
        // Try known bark textures
        const char* barkCandidates[] = {
            "BarkDecidious0143_5_S.jpg",
            "BarkDecidious0194_7_S.jpg"
        };
        for (const char* name : barkCandidates) {
            const auto p = treeDir / name;
            if (fs::exists(p)) {
                barkTex_ = tl.load(p.generic_string(), /*flipY*/ false);
                // Note: wrapping/repeat/anisotropy settings omitted for API compatibility
                break;
            }
        }
        if (leafTex_) {
            leafMat_->map = leafTex_;
            leafMat_->color = Color::white; // let texture drive color
            leafMat_->alphaTest = 0.5f;     // cutout for foliage
            leafMat_->transparent = false;  // prefer alphaTest-only for better performance
            leafMat_->side = Side::Double;

            leafBillboardMat_->map = leafTex_;
            leafBillboardMat_->color = Color::white;
            leafBillboardMat_->alphaTest = 0.5f;
            leafBillboardMat_->transparent = false;
            leafBillboardMat_->side = Side::Double;
            std::cout << "[EnvAssets] Leaf texture loaded." << std::endl;
        } else {
            std::cout << "[EnvAssets] Leaf texture not found, using solid color." << std::endl;
        }
        if (barkTex_) {
            trunkMat_->map = barkTex_;
            trunkMat_->color = Color::white;
            std::cout << "[EnvAssets] Bark texture loaded." << std::endl;
        } else {
            std::cout << "[EnvAssets] Bark texture not found, using solid color." << std::endl;
        }
    } catch (...) {
        // Textures optional; keep solid-color materials
    }
}

bool EnvironmentAssets::hasBuildings() const { return enableBuildings_; }
bool EnvironmentAssets::hasTrees() const { return enableTrees_; }

std::shared_ptr<threepp::Object3D> EnvironmentAssets::makeBuildingInstance() const {
    if (!hasBuildings()) return nullptr;
    return createProceduralBuilding();
}

std::shared_ptr<threepp::Object3D> EnvironmentAssets::makeTreeInstance() const {
    if (!hasTrees()) return nullptr;
    return createProceduralTree();
}

std::shared_ptr<threepp::Object3D> EnvironmentAssets::createProceduralBuilding() const {
    // Randomized simple building: base box + optional roof/cone
    std::uniform_real_distribution<float> wdist(8.f, 16.f);
    std::uniform_real_distribution<float> ddist(8.f, 16.f);
    std::uniform_real_distribution<float> hdist(10.f, 30.f);
    std::uniform_real_distribution<float> roofH(1.0f, 3.0f);
    std::uniform_int_distribution<int> roofType(0, 2); // 0=none,1=box,2=cone
    std::uniform_int_distribution<size_t> colorPick(0, buildingMats_.empty() ? 0 : static_cast<unsigned int>(buildingMats_.size() - 1));

    const float w = wdist(rng_);
    const float d = ddist(rng_);
    const float h = hdist(rng_);

    auto group = Group::create();

    // Base
    std::shared_ptr<MeshPhongMaterial> baseMat;
    if (!buildingMats_.empty()) baseMat = buildingMats_[colorPick(rng_)]; else baseMat = MeshPhongMaterial::create();
    auto base = Mesh::create(sharedBox_ ? sharedBox_ : BoxGeometry::create(1.f,1.f,1.f), baseMat);
    base->name = "ASSET_OBST_BUILDING";
    base->scale.set(w, h, d);
    base->position.set(0.f, h * 0.5f, 0.f);
    base->castShadow = true; base->receiveShadow = true;
    group->add(base);

    // Optional roof
    const int rt = roofType(rng_);
    if (rt == 1) {
        auto rMat = MeshPhongMaterial::create(); rMat->color = Color(0.5f, 0.5f, 0.55f); rMat->shininess = 25;
        auto roof = Mesh::create(sharedBox_ ? sharedBox_ : BoxGeometry::create(1.f,1.f,1.f), rMat);
        roof->name = "ASSET_OBST_BUILDING";
        const float rh = roofH(rng_);
        roof->scale.set(w * 0.9f, rh, d * 0.9f);
        roof->position.set(0.f, h + rh * 0.5f, 0.f);
        roof->castShadow = true; roof->receiveShadow = true;
        group->add(roof);
    } else if (rt == 2) {
        auto rMat = MeshPhongMaterial::create(); rMat->color = Color(0.4f, 0.4f, 0.45f); rMat->shininess = 25;
        const float rh = roofH(rng_);
        // Use a dedicated cone geometry (top radius 0) for correct shape; cost is occasional
        auto rGeo = CylinderGeometry::create(0.f, std::max(w, d) * 0.35f, rh, 8);
        auto roof = Mesh::create(rGeo, rMat);
        roof->name = "ASSET_OBST_BUILDING";
        roof->position.set(0.f, h + rh * 0.5f, 0.f);
        roof->castShadow = true; roof->receiveShadow = true;
        group->add(roof);
    }

    return group;
}

std::shared_ptr<threepp::Object3D> EnvironmentAssets::createProceduralTree() const {
    std::uniform_real_distribution<float> hdist(4.f, 8.f);
    std::uniform_real_distribution<float> crownR(2.f, 4.f);

    const float totalH = hdist(rng_);
    const float trunkH = totalH * 0.6f;
    const float trunkR = totalH * 0.06f;
    const float cR = crownR(rng_);

    auto group = Group::create();

    // Trunk (cheap cylinder scaled)
    auto trunk = Mesh::create(sharedCylinder_ ? sharedCylinder_ : CylinderGeometry::create(1.f,1.f,1.f,8), trunkMat_);
    trunk->name = "ASSET_OBST_TREE";
    trunk->scale.set(trunkR, trunkH, trunkR);
    trunk->position.set(0.f, trunkH * 0.5f, 0.f);
    trunk->receiveShadow = true;
    group->add(trunk);

    if (leafTex_ && sharedPlane_) {
        // Billboard foliage: two crossed quads for low-poly canopy
        const float w = cR * 2.2f; // a bit wider than radius
        const float h = cR * 2.0f;
        const float yCenter = trunkH + cR * 0.9f;

        auto quadA = Mesh::create(sharedPlane_, leafBillboardMat_ ? leafBillboardMat_ : MeshBasicMaterial::create());
        quadA->name = "ASSET_OBST_TREE";
        quadA->scale.set(w, h, 1.f);
        quadA->position.set(0.f, yCenter, 0.f);
        quadA->castShadow = false;
        quadA->receiveShadow = false;
        group->add(quadA);

        auto quadB = Mesh::create(sharedPlane_, leafBillboardMat_ ? leafBillboardMat_ : MeshBasicMaterial::create());
        quadB->name = "ASSET_OBST_TREE";
        quadB->scale.set(w, h, 1.f);
        quadB->position.set(0.f, yCenter, 0.f);
        quadB->rotation.y = math::PI * 0.5f; // 90 degrees
        quadB->castShadow = false;
        quadB->receiveShadow = false;
        group->add(quadB);
    } else {
        // Fallback spherical crown
        auto crown = Mesh::create(sharedSphere_ ? sharedSphere_ : SphereGeometry::create(1.f,12,10), leafMat_);
        crown->name = "ASSET_OBST_TREE";
        crown->scale.set(cR, cR, cR);
        crown->position.set(0.f, trunkH + cR * 0.9f, 0.f);
        crown->castShadow = true;
        group->add(crown);
    }

    return group;
}
