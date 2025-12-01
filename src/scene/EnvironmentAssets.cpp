#include "scene/EnvironmentAssets.hpp"
#include <threepp/threepp.hpp>
#include <threepp/loaders/TextureLoader.hpp>
#include <random>
#include <filesystem>

using namespace threepp;
namespace fs = std::filesystem;

EnvironmentAssets::EnvironmentAssets() : rng_(std::random_device{}()) {}

void EnvironmentAssets::load() {
    enableBuildings_ = enableTrees_ = true;

    sharedBox_ = BoxGeometry::create(1.f,1.f,1.f);
    sharedCylinder_ = CylinderGeometry::create(1.f,1.f,1.f,8);
    sharedSphere_ = SphereGeometry::create(1.f,12,10);
    sharedPlane_ = PlaneGeometry::create(1.f,1.f);

    buildingMats_.clear();
    Color palette[] = {{0.8f,0.2f,0.2f},{0.2f,0.6f,0.9f},{0.9f,0.75f,0.2f},{0.6f,0.6f,0.6f}};
    for (const auto& c : palette) {
        auto m = MeshPhongMaterial::create(); m->color = c; m->shininess = 20;
        buildingMats_.push_back(m);
    }

    trunkMat_ = MeshPhongMaterial::create(); trunkMat_->color = {0.4f,0.25f,0.1f};
    leafMat_ = MeshPhongMaterial::create(); leafMat_->color = {0.1f,0.5f,0.15f};
    leafBillboardMat_ = MeshBasicMaterial::create(); leafBillboardMat_->color = {0.1f,0.5f,0.15f};

#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    const fs::path root{std::string(PROJECT_SOURCE_DIR)}, treeDir = root/"assets"/"environment"/"trees"/"Tree1";
    try {
        TextureLoader tl;
        const char* leafCandidates[] = {"Leaves0120_35_S.png","Leaves0142_4_S.png","Leaves0156_1_S.png"};
        for (const char* name : leafCandidates) {
            const auto p = treeDir/name;
            if (fs::exists(p)) { leafTex_ = tl.load(p.generic_string(), false); break; }
        }
        const char* barkCandidates[] = {"BarkDecidious0143_5_S.jpg","BarkDecidious0194_7_S.jpg"};
        for (const char* name : barkCandidates) {
            const auto p = treeDir/name;
            if (fs::exists(p)) { barkTex_ = tl.load(p.generic_string(), false); break; }
        }
        if (leafTex_) {
            leafMat_->map = leafTex_; leafMat_->color = Color::white; leafMat_->alphaTest=0.5f;
            leafMat_->transparent=false; leafMat_->side=Side::Double;
            leafBillboardMat_->map = leafTex_; leafBillboardMat_->color = Color::white;
            leafBillboardMat_->alphaTest=0.5f; leafBillboardMat_->transparent=false; leafBillboardMat_->side=Side::Double;
        }
        if (barkTex_) { trunkMat_->map = barkTex_; trunkMat_->color = Color::white; }
    } catch(...) {}
}

bool EnvironmentAssets::hasBuildings() const { return enableBuildings_; }
bool EnvironmentAssets::hasTrees() const { return enableTrees_; }

std::shared_ptr<Object3D> EnvironmentAssets::makeBuildingInstance() const {
    return enableBuildings_ ? createProceduralBuilding() : nullptr;
}

std::shared_ptr<Object3D> EnvironmentAssets::makeTreeInstance() const {
    return enableTrees_ ? createProceduralTree() : nullptr;
}

std::shared_ptr<Object3D> EnvironmentAssets::createProceduralBuilding() const {
    std::uniform_real_distribution<float> widthDist(5.f,15.f), heightDist(8.f,30.f), depthDist(5.f,15.f);
    std::uniform_int_distribution<size_t> matDist(0, buildingMats_.size()-1);

    const float w=widthDist(rng_), h=heightDist(rng_), d=depthDist(rng_);
    auto grp = Group::create();
    auto body = Mesh::create(sharedBox_, buildingMats_[matDist(rng_)]);
    body->scale.set(w,h,d); body->position.y = h*0.5f;
    body->castShadow = body->receiveShadow = true;
    grp->add(body);

    // Roof
    auto roof = Mesh::create(sharedBox_, buildingMats_[matDist(rng_)]);
    roof->scale.set(w*1.05f,h*0.08f,d*1.05f); roof->position.y = h + h*0.04f;
    roof->castShadow = roof->receiveShadow = true;
    grp->add(roof);

    // Window details
    std::uniform_int_distribution<int> windowsDist(2,5);
    const int numWindows = windowsDist(rng_);
    auto windowMat = MeshPhongMaterial::create();
    windowMat->color = {0.2f,0.2f,0.3f}; windowMat->emissive = {0.4f,0.4f,0.2f}; windowMat->emissiveIntensity=0.3f;

    for (int i=0; i<numWindows; ++i) {
        std::uniform_real_distribution<float> xDist(-w*0.4f,w*0.4f), yDist(h*0.2f,h*0.8f);
        auto win = Mesh::create(BoxGeometry::create(w*0.15f,h*0.1f,0.05f), windowMat);
        win->position.set(xDist(rng_), yDist(rng_), d*0.51f);
        win->castShadow = false; win->receiveShadow = false;
        grp->add(win);
    }
    return grp;
}

std::shared_ptr<Object3D> EnvironmentAssets::createProceduralTree() const {
    std::uniform_real_distribution<float> heightDist(6.f,12.f), trunkRadiusDist(0.2f,0.5f);
    std::uniform_real_distribution<float> crownRadiusDist(2.f,4.f), crownHeightDist(3.f,6.f);

    const float totalH=heightDist(rng_), trunkH=totalH*0.55f, trunkR=trunkRadiusDist(rng_);
    const float crownR=crownRadiusDist(rng_), crownH=crownHeightDist(rng_);

    auto grp = Group::create();

    // Trunk
    auto trunk = Mesh::create(sharedCylinder_, trunkMat_);
    trunk->scale.set(trunkR, trunkH*0.5f, trunkR); trunk->position.y = trunkH*0.5f;
    trunk->castShadow = trunk->receiveShadow = true;
    grp->add(trunk);

    // Crown (ellipsoid)
    auto crown = Mesh::create(sharedSphere_, leafMat_);
    crown->scale.set(crownR, crownH*0.5f, crownR); crown->position.y = trunkH + crownH*0.3f;
    crown->castShadow = crown->receiveShadow = true;
    grp->add(crown);

    // Optionally add billboard leaves for texture variety
    if (leafBillboardMat_ && leafTex_) {
        std::uniform_int_distribution<int> billboardDist(2,4);
        const int numBillboards = billboardDist(rng_);
        for (int i=0; i<numBillboards; ++i) {
            auto billboard = Mesh::create(sharedPlane_, leafBillboardMat_);
            std::uniform_real_distribution<float> angleDist(0.f, math::PI*2.f), offsetDist(-crownR*0.5f, crownR*0.5f);
            billboard->scale.set(crownR*1.2f, crownH*0.8f, 1.f);
            billboard->position.set(offsetDist(rng_), trunkH+crownH*0.3f+offsetDist(rng_)*0.3f, offsetDist(rng_));
            billboard->rotation.y = angleDist(rng_);
            billboard->castShadow = false; billboard->receiveShadow = false;
            grp->add(billboard);
        }
    }
    return grp;
}

