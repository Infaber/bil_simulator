#pragma once
#include <threepp/threepp.hpp>
#include <memory>
#include <random>
#include <vector>

class EnvironmentAssets {
public:
    EnvironmentAssets();
    void load();
    bool hasBuildings() const;
    bool hasTrees() const;
    std::shared_ptr<threepp::Object3D> makeBuildingInstance() const;
    std::shared_ptr<threepp::Object3D> makeTreeInstance() const;

private:
    bool enableBuildings_{true};
    bool enableTrees_{true};
    mutable std::mt19937 rng_;
    std::shared_ptr<threepp::BufferGeometry> sharedBox_, sharedCylinder_, sharedSphere_, sharedPlane_;
    std::shared_ptr<threepp::MeshPhongMaterial> trunkMat_, leafMat_;
    std::shared_ptr<threepp::MeshBasicMaterial> leafBillboardMat_;
    std::vector<std::shared_ptr<threepp::MeshPhongMaterial>> buildingMats_;
    std::shared_ptr<threepp::Texture> barkTex_, leafTex_;
    std::shared_ptr<threepp::Object3D> createProceduralBuilding() const;
    std::shared_ptr<threepp::Object3D> createProceduralTree() const;
};
