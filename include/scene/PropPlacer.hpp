#pragma once

#include "scene/Environment.hpp"
#include <threepp/threepp.hpp>
#include <random>
#include <memory>
#include <vector>

// PropPlacer
// ----------
// Handles placement of environmental props (buildings and trees) within terrain chunks.
// Uses shared geometries and materials for efficiency, and implements collision
// avoidance to prevent props from spawning on roads or overlapping.
//
// Usage:
//   1. Create with SharedResources containing geometries and materials
//   2. Call placeBuildings() and placeTrees() for each chunk
//   3. Each placement uses a deterministic RNG for consistent results
class PropPlacer {
public:
    struct SharedResources {
        std::shared_ptr<threepp::BufferGeometry> boxGeom;
        std::shared_ptr<threepp::BufferGeometry> cylinderGeom;
        std::shared_ptr<threepp::BufferGeometry> sphereGeom;
        std::shared_ptr<threepp::MeshPhongMaterial> trunkMat;
        std::shared_ptr<threepp::MeshPhongMaterial> leafMat;
        std::vector<std::shared_ptr<threepp::MeshPhongMaterial>> buildingMats;
    };

    explicit PropPlacer(SharedResources resources);

    // Place buildings in a chunk
    void placeBuildings(
        threepp::Group& parent,
        const EnvironmentConfig& cfg,
        std::mt19937& rng,
        float z0, float z1,
        float worldHalfWidth
    );

    // Place trees in a chunk
    void placeTrees(
        threepp::Group& parent,
        const EnvironmentConfig& cfg,
        std::mt19937& rng,
        float z0, float z1,
        float worldHalfWidth
    );

    // New: place small grass strands across the ground (avoiding road)
    void placeGrassStrands(
        threepp::Group& parent,
        const EnvironmentConfig& cfg,
        std::mt19937& rng,
        float z0, float z1,
        float worldHalfWidth
    );

private:
    SharedResources resources_;

    // Cached external tree model (loaded lazily). If null, we fall back to procedural trees.
    std::shared_ptr<threepp::Group> treePrefab_;
    // Normalization scale so the prefab ends up at a small target height in world units
    float treePrefabBaseScale_{1.f};

    // Cached external building model (loaded lazily). If null, we fall back to procedural boxes.
    std::shared_ptr<threepp::Group> buildingPrefab_;
    float buildingPrefabBaseScale_{1.f};

    // Grass prefab cache
    std::shared_ptr<threepp::Group> grassPrefab_;
    float grassPrefabBaseScale_{1.f};
};
