#pragma once
#include <threepp/threepp.hpp>
#include <memory>
#include <random>
#include <vector>

// EnvironmentAssets
// ------------------
// Procedural environment asset generator that returns lightweight
// building and tree instances without loading external files at runtime per instance.
// Reuses shared geometries/materials and optionally loads bark/leaf textures.
class EnvironmentAssets {
public:
    EnvironmentAssets();

    // Initializes shared resources and attempts to load textures.
    void load();

    bool hasBuildings() const;
    bool hasTrees() const;

    // Create a new instance group procedurally using shared resources.
    std::shared_ptr<threepp::Object3D> makeBuildingInstance() const;
    std::shared_ptr<threepp::Object3D> makeTreeInstance() const;

private:
    // Enable flags (true by default after load)
    bool enableBuildings_{true};
    bool enableTrees_{true};

    // RNG for variation
    mutable std::mt19937 rng_;

    // Shared resources
    std::shared_ptr<threepp::BufferGeometry> sharedBox_;
    std::shared_ptr<threepp::BufferGeometry> sharedCylinder_;
    std::shared_ptr<threepp::BufferGeometry> sharedSphere_;
    std::shared_ptr<threepp::BufferGeometry> sharedPlane_;

    std::shared_ptr<threepp::MeshPhongMaterial> trunkMat_;
    std::shared_ptr<threepp::MeshPhongMaterial> leafMat_;
    std::shared_ptr<threepp::MeshBasicMaterial> leafBillboardMat_;
    std::vector<std::shared_ptr<threepp::MeshPhongMaterial>> buildingMats_;

    std::shared_ptr<threepp::Texture> barkTex_;
    std::shared_ptr<threepp::Texture> leafTex_;

    // Helpers
    std::shared_ptr<threepp::Object3D> createProceduralBuilding() const;
    std::shared_ptr<threepp::Object3D> createProceduralTree() const;
};
