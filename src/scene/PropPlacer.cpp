#include "scene/PropPlacer.hpp"
#include <algorithm>
#include <cmath>

using namespace threepp;

PropPlacer::PropPlacer(SharedResources resources)
    : resources_(std::move(resources)) {}

void PropPlacer::placeBuildings(
    Group& parent,
    const EnvironmentConfig& cfg,
    std::mt19937& rng,
    const float z0, const float z1,
    const float worldHalfWidth) {

    if (!cfg.addBuildings) return;

    // Random number generators
    auto randomFloat = [&](float min, float max) {
        return std::uniform_real_distribution<float>(min, max)(rng);
    };
    auto randomInt = [&](int min, int max) {
        return std::uniform_int_distribution<int>(min, max)(rng);
    };

    // Distribute buildings on both sides of the road
    const int buildingsPerSide = randomInt(cfg.minBuildingsPerCell, cfg.maxBuildingsPerCell) * 2;
    const int totalBuildings = buildingsPerSide * 2;
    constexpr float edgeMargin = 2.f;
    constexpr float chunkMargin = 4.f;

    for (int i = 0; i < totalBuildings; ++i) {
        // Alternate between left (1) and right (-1) side
        const float side = (i % 2 == 0) ? 1.f : -1.f;
        const float lateralOffset = side * (cfg.roadWidth * 0.5f + randomFloat(10.f, 40.f));
        const float zPos = randomFloat(z0 + chunkMargin, z1 - chunkMargin);
        const float xRoadCenter = cfg.curveAmp * std::sin(cfg.curveFreq * zPos);
        const float xPos = std::clamp(xRoadCenter + lateralOffset,
                                      -worldHalfWidth + edgeMargin,
                                       worldHalfWidth - edgeMargin);

        // Random building dimensions
        const float width = randomFloat(8.f, 16.f);
        const float depth = randomFloat(8.f, 16.f);
        const float height = randomFloat(10.f, 30.f);

        // Create and position building
        const auto& material = resources_.buildingMats[i % resources_.buildingMats.size()];
        auto building = Mesh::create(resources_.boxGeom, material);
        building->name = "OBST_BUILDING";
        building->scale.set(width, height, depth);
        building->position.set(xPos, height * 0.5f, zPos);
        building->castShadow = true;
        building->receiveShadow = true;
        parent.add(building);
    }
}

void PropPlacer::placeTrees(
    Group& parent,
    const EnvironmentConfig& cfg,
    std::mt19937& rng,
    const float z0, const float z1,
    const float worldHalfWidth) {

    if (!cfg.addTrees || cfg.groundSize <= 1.f) return;

    auto randomFloat = [&](float min, float max) {
        return std::uniform_real_distribution<float>(min, max)(rng);
    };

    // Calculate tree density for this chunk
    const float worldArea = cfg.groundSize * cfg.groundSize;
    const float density = static_cast<float>(cfg.treeCount) / worldArea;
    const float chunkLength = z1 - z0;
    const float chunkArea = cfg.groundSize * chunkLength;

    // Determine target tree count with performance cap
    int targetTreeCount = std::max(4, static_cast<int>(std::round(density * chunkArea)));
    targetTreeCount = std::min(targetTreeCount, 12);

    // Road clearance zone
    constexpr float roadClearance = 8.f;
    const float minDistanceFromRoad = cfg.roadWidth * 0.5f + roadClearance;

    // Place trees with collision avoidance
    int placedTrees = 0;
    int attempts = 0;
    const int maxAttempts = targetTreeCount * 8;

    while (placedTrees < targetTreeCount && attempts < maxAttempts) {
        ++attempts;

        // Random position
        const float x = randomFloat(-worldHalfWidth, worldHalfWidth);
        const float z = randomFloat(z0, z1);
        const float xRoadCenter = cfg.curveAmp * std::sin(cfg.curveFreq * z);

        // Skip if too close to road
        if (std::abs(x - xRoadCenter) < minDistanceFromRoad) continue;

        // Random tree dimensions
        const float totalHeight = randomFloat(4.f, 8.f);
        const float trunkHeight = totalHeight * 0.6f;
        const float trunkRadius = totalHeight * 0.06f;
        const float crownRadius = randomFloat(2.f, 4.f);

        // Create trunk
        auto trunk = Mesh::create(resources_.cylinderGeom, resources_.trunkMat);
        trunk->name = "OBST_TREE";
        trunk->scale.set(trunkRadius, trunkHeight, trunkRadius);
        trunk->position.set(x, trunkHeight * 0.5f, z);
        trunk->receiveShadow = true;
        parent.add(trunk);

        // Create crown
        auto crown = Mesh::create(resources_.sphereGeom, resources_.leafMat);
        crown->name = "OBST_TREE";
        crown->scale.set(crownRadius, crownRadius, crownRadius);
        crown->position.set(x, trunkHeight + crownRadius * 0.9f, z);
        crown->castShadow = false; // Avoid expensive shadow for foliage
        crown->receiveShadow = false;
        parent.add(crown);

        ++placedTrees;
    }
}

