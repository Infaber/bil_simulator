#include "scene/PropPlacer.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <threepp/loaders/OBJLoader.hpp>

using namespace threepp;

PropPlacer::PropPlacer(SharedResources resources)
    : resources_(std::move(resources)) {}

// Helper to load and normalize a prefab (base to y=0) and compute a base scale to match target height
static std::shared_ptr<Group> tryLoadPrefab(const std::filesystem::path& path, std::shared_ptr<Group>& cache, float& baseScale, float targetHeight, float minH = 2.f, float maxH = 120.f) {
    if (cache) return cache;
    try {
        if (std::filesystem::exists(path)) {
            OBJLoader loader;
            cache = loader.load(path);
            if (cache) {
                Box3 bbox; bbox.setFromObject(*cache);
                const float baseY = bbox.min().y;
                const float height = std::max(0.0001f, bbox.max().y - bbox.min().y);
                cache->traverse([&](Object3D& o){ o.position.y -= baseY; });
                // clamp and compute scale
                targetHeight = std::clamp(targetHeight, minH, maxH);
                baseScale = targetHeight / height;
            }
        }
    } catch (...) {
        cache.reset();
        baseScale = 1.f;
    }
    return cache;
}

void PropPlacer::placeBuildings(
    Group& parent,
    const EnvironmentConfig& cfg,
    std::mt19937& rng,
    const float z0, const float z1,
    const float worldHalfWidth) {

    if (!cfg.addBuildings) return;

    auto randomFloat = [&](float min, float max) {
        return std::uniform_real_distribution<float>(min, max)(rng);
    };
    auto randomInt = [&](int min, int max) {
        return std::uniform_int_distribution<int>(min, max)(rng);
    };

#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    // Load building prefab once (assets/building/building.obj)
    const std::filesystem::path bpath = std::filesystem::path(std::string(PROJECT_SOURCE_DIR)) / "assets" / "building" / "building.obj";
    // Use config-driven average height for buildings
    tryLoadPrefab(bpath, buildingPrefab_, buildingPrefabBaseScale_, cfg.buildingTargetHeight, /*minH*/ 6.f, /*maxH*/ 200.f);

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

        if (buildingPrefab_) {
            auto clone = std::dynamic_pointer_cast<Group>(buildingPrefab_->clone());
            if (!clone) continue;
            // Per-instance variation: height and slight width randomization
            const float heightVar = randomFloat(0.7f, 1.5f);
            const float widthVar = randomFloat(0.9f, 1.1f);
            const float s = buildingPrefabBaseScale_ * heightVar;
            clone->scale.set(s * widthVar, s, s * widthVar);
            clone->position.set(xPos, 0.f, zPos);
            clone->traverseType<Mesh>([](Mesh& m){
                m.name = "OBST_BUILDING"; // Mark for physics collision
                m.castShadow = false; // disabled for perf
                m.receiveShadow = false; // disabled for perf
                m.frustumCulled = true;
            });
            parent.add(clone);
            continue;
        }

        // Procedural fallback
        const float width = randomFloat(8.f, 16.f);
        const float depth = randomFloat(8.f, 16.f);
        const float height = randomFloat(10.f, 30.f);
        const auto& material = resources_.buildingMats[i % resources_.buildingMats.size()];
        auto building = Mesh::create(resources_.boxGeom, material);
        building->name = "OBST_BUILDING";
        building->scale.set(width, height, depth);
        building->position.set(xPos, height * 0.5f, zPos);
        building->castShadow = false; // disabled for perf
        building->receiveShadow = false;
        building->frustumCulled = true;
        parent.add(building);
    }
}

// Existing tree code (using external prefab if available)
static std::shared_ptr<Group> tryLoadTreeOnce(std::shared_ptr<Group>& cache, float& baseScale, float targetHeight) {
    if (cache) return cache;
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    const std::filesystem::path treePath = std::filesystem::path(std::string(PROJECT_SOURCE_DIR)) / "assets" / "tree" / "tree.obj";
    try {
        if (std::filesystem::exists(treePath)) {
            OBJLoader loader;
            cache = loader.load(treePath);
            if (cache) {
                // Compute bounding box and normalize pivot to base so Y=0 sits on ground
                Box3 bbox; bbox.setFromObject(*cache);
                Vector3 size, center; bbox.getSize(size); bbox.getCenter(center);
                const float baseY = bbox.min().y;
                const float height = std::max(0.0001f, bbox.max().y - bbox.min().y);
                cache->traverse([&](Object3D& o){ o.position.y -= baseY; });

                // derive base scale from requested target height
                targetHeight = std::clamp(targetHeight, 2.0f, 40.0f);
                baseScale = targetHeight / height;
            }
        }
    } catch (...) {
        cache.reset();
        baseScale = 1.f;
    }
    return cache;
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

    // Try load external tree prefab once, compute normalization scale using config
    auto prefab = tryLoadTreeOnce(treePrefab_, treePrefabBaseScale_, cfg.treeTargetHeight);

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

        if (prefab) {
            // Clone the prefab tree
            auto clone = std::dynamic_pointer_cast<Group>(prefab->clone());
            if (!clone) continue;

            // Variation around normalized base scale
            const float v = std::uniform_real_distribution<float>(0.7f, 1.3f)(rng);
            const float s = treePrefabBaseScale_ * v;
            clone->scale.set(s, s, s);
            clone->position.set(x, 0.f, z); // base sits at y=0 after normalization

            // Mark tree for collision - physics system will create trunk-only cylinder
            clone->traverseType<Mesh>([](Mesh& m){
                m.name = "OBST_TREE";
                m.castShadow = false; // disabled for perf
                m.receiveShadow = false;
                m.frustumCulled = true;
            });
            parent.add(clone);
        } else {
            // Fallback: simple procedural trunk + crown
            const float totalHeight = std::uniform_real_distribution<float>(4.f, 8.f)(rng);
            const float trunkHeight = totalHeight * 0.6f;
            const float trunkRadius = totalHeight * 0.06f;
            const float crownRadius = std::uniform_real_distribution<float>(2.f, 4.f)(rng);

            auto trunk = Mesh::create(resources_.cylinderGeom, resources_.trunkMat);
            trunk->name = "OBST_TREE"; // Only trunk has collision
            trunk->scale.set(trunkRadius, trunkHeight, trunkRadius);
            trunk->position.set(x, trunkHeight * 0.5f, z);
            trunk->castShadow = false; // disabled for perf
            trunk->receiveShadow = false;
            trunk->frustumCulled = true;
            parent.add(trunk);

            auto crown = Mesh::create(resources_.sphereGeom, resources_.leafMat);
            crown->name = "OBST_TREE"; // Physics system creates trunk cylinder anyway
            crown->scale.set(crownRadius, crownRadius, crownRadius);
            crown->position.set(x, trunkHeight + crownRadius * 0.9f, z);
            crown->castShadow = false;
            crown->receiveShadow = false;
            crown->frustumCulled = true;
            parent.add(crown);
        }

        ++placedTrees;
    }
}

static std::shared_ptr<Group> tryLoadGrass(std::shared_ptr<Group>& cache, float& baseScale) {
    if (cache) return cache;
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    const std::filesystem::path path = std::filesystem::path(std::string(PROJECT_SOURCE_DIR)) / "assets" / "grass" / "grass.obj";
    try {
        if (std::filesystem::exists(path)) {
            OBJLoader loader;
            cache = loader.load(path);
            if (cache) {
                Box3 bbox; bbox.setFromObject(*cache);
                const float baseY = bbox.min().y;
                const float height = std::max(0.0001f, bbox.max().y - bbox.min().y);
                cache->traverse([&](Object3D& o){ o.position.y -= baseY; });
                baseScale = 1.0f / height; // unit-tall base
            }
        }
    } catch (...) {
        cache.reset();
        baseScale = 1.f;
    }
    return cache;
}

void PropPlacer::placeGrassStrands(Group& parent, const EnvironmentConfig& cfg, std::mt19937& rng,
                                   const float z0, const float z1, const float worldHalfWidth) {
    if (!cfg.addGrass) return;

    // Load grass model once
    auto prefab = tryLoadGrass(grassPrefab_, grassPrefabBaseScale_);
    if (!prefab) return;

    auto randf = [&](float a, float b){ return std::uniform_real_distribution<float>(a,b)(rng); };

    // Reduced density for better performance
    const int target = std::max(0, cfg.grassStrandsPerChunk);

    // Road clearance zone - keep grass well away from road, curbs, and sidewalks
    const float keepClear = (cfg.roadWidth * 0.5f) + cfg.sidewalkWidth + cfg.curbWidth + 2.0f;

    for (int i = 0; i < target; ++i) {
        const float z = randf(z0, z1);
        const float xRoadCenter = cfg.curveAmp * std::sin(cfg.curveFreq * z);

        // Generate position away from road and sidewalks
        float x = randf(-worldHalfWidth, worldHalfWidth);
        const float distFromRoad = std::abs(x - xRoadCenter);

        // Skip if too close to road/sidewalk - only place in grass areas
        if (distFromRoad < keepClear) {
            // Push it far outside the road area
            const float extraMargin = randf(0.5f, 2.f);
            x = (x < xRoadCenter ? xRoadCenter - keepClear - extraMargin : xRoadCenter + keepClear + extraMargin);
        }

        auto strand = std::dynamic_pointer_cast<Group>(prefab->clone());
        if (!strand) continue;

        // Larger scale with more variation (since we have fewer strands now)
        const float h = std::max(0.1f, cfg.grassTargetHeight * randf(0.75f, 1.35f));
        const float s = grassPrefabBaseScale_ * h;
        const float sw = s * randf(0.65f, 1.4f); // More width variance for visual variety
        strand->scale.set(sw, s, sw);

        strand->position.set(x, 0.0f, z);
        strand->rotation.y = randf(0.f, math::PI * 2.f);

        // Disable shadows completely for performance
        strand->traverseType<Mesh>([](Mesh& m){
            m.castShadow = false;
            m.receiveShadow = false;
            m.frustumCulled = true; // Enable frustum culling
        });

        parent.add(strand);
    }
}
