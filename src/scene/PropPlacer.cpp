#include "scene/PropPlacer.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <threepp/loaders/OBJLoader.hpp>

using namespace threepp;

/**
 * PropPlacer manages distribution of 3D props (trees, buildings) along roads.
 * Uses caching to avoid reloading the same model multiple times.
 */
PropPlacer::PropPlacer(SharedResources resources) : resources_(std::move(resources)) {}

/**
 * Load OBJ model, normalize its base to y=0, and scale to target height.
 * Caches result to avoid redundant file I/O. Returns cached version
 */
static std::shared_ptr<Group> tryLoadPrefab(const std::filesystem::path& path, std::shared_ptr<Group>& cache,
                                             float& baseScale, float targetH, float minH=2.f, float maxH=120.f) {
    if (cache) return cache;
    try {
        if (std::filesystem::exists(path)) {
            OBJLoader loader; cache = loader.load(path);
            if (cache) {
                Box3 bbox; bbox.setFromObject(*cache);
                const float baseY = bbox.min().y, height = std::max(0.0001f, bbox.max().y - bbox.min().y);
                cache->traverse([&](Object3D& o){ o.position.y -= baseY; });
                baseScale = std::clamp(targetH, minH, maxH) / height;
            }
        }
    } catch (...) { cache.reset(); baseScale = 1.f; }
    return cache;
}

/**
 * Place buildings on both sides of the road at random positions.
 * Buildings are rotated 180° to face the road, and use physics collider tags.
 */
void PropPlacer::placeBuildings(Group& parent, const EnvironmentConfig& cfg, std::mt19937& rng,
                                 float z0, float z1, float worldHalfWidth) {
    if (!cfg.addBuildings) return;

    // Random number generators for float and int ranges
    auto randf = [&](float a, float b){ return std::uniform_real_distribution<float>(a,b)(rng); };
    auto randi = [&](int a, int b){ return std::uniform_int_distribution<int>(a,b)(rng); };
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    const std::filesystem::path bpath = std::filesystem::path(std::string(PROJECT_SOURCE_DIR)) / "assets" / "building" / "building.obj";
    tryLoadPrefab(bpath, buildingPrefab_, buildingPrefabBaseScale_, cfg.buildingTargetHeight, 6.f, 200.f);

    const int total = randi(cfg.minBuildingsPerCell, cfg.maxBuildingsPerCell) * 4;
    for (int i = 0; i < total; ++i) {
        const float side = (i%2==0)?1.f:-1.f, zPos = randf(z0+4.f,z1-4.f);
        const float xRoadCenter = cfg.curveAmp * std::sin(cfg.curveFreq * zPos);
        const float xPos = std::clamp(xRoadCenter + side*(cfg.roadWidth*0.5f + randf(10.f,40.f)), -worldHalfWidth+2.f, worldHalfWidth-2.f);

        if (buildingPrefab_) {
            auto clone = std::dynamic_pointer_cast<Group>(buildingPrefab_->clone()); if(!clone) continue;
            const float hVar=randf(0.7f,1.5f), wVar=randf(0.9f,1.1f), s=buildingPrefabBaseScale_*hVar;
            clone->scale.set(s*wVar,s,s*wVar);
            clone->position.set(xPos,0.f,zPos);
            clone->rotation.y = 3.14159265f; // Rotate 180° to face the road
            clone->traverseType<Mesh>([](Mesh& m){ m.name="OBST_BUILDING"; m.castShadow=m.receiveShadow=false; m.frustumCulled=true; });
            parent.add(clone); continue;
        }
        // Fallback
        const float w=randf(8.f,16.f), d=randf(8.f,16.f), h=randf(10.f,30.f);
        auto b=Mesh::create(resources_.boxGeom, resources_.buildingMats[i%resources_.buildingMats.size()]);
        b->name="OBST_BUILDING"; b->scale.set(w,h,d); b->position.set(xPos,h*0.5f,zPos);
        b->rotation.y = 3.14159265f; // Rotate 180° to face the road
        b->castShadow=b->receiveShadow=false; b->frustumCulled=true; parent.add(b);
    }
}

/**
 * Place trees randomly across the terrain, avoiding road area.
 * Falls back to simple cylinder+sphere if OBJ model fails to load.
 */
void PropPlacer::placeTrees(Group& parent, const EnvironmentConfig& cfg, std::mt19937& rng,
                            float z0, float z1, float worldHalfWidth) {
    if (!cfg.addTrees || cfg.groundSize<=1.f) return;
    auto randf = [&](float a, float b){ return std::uniform_real_distribution<float>(a,b)(rng); };

    // Scale tree density to this terrain chunk's area
    const float worldArea=cfg.groundSize*cfg.groundSize, chunkArea=cfg.groundSize*(z1-z0);
    int target = std::min(12, std::max(4, static_cast<int>(std::round((float)cfg.treeCount/worldArea*chunkArea))));
    const float minDistFromRoad = cfg.roadWidth*0.5f + 8.f;  // Keep trees away from drivable area

#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    const std::filesystem::path tpath = std::filesystem::path(std::string(PROJECT_SOURCE_DIR)) / "assets" / "tree" / "tree.obj";
    auto prefab = tryLoadPrefab(tpath, treePrefab_, treePrefabBaseScale_, cfg.treeTargetHeight, 2.f, 40.f);

    int placed=0, attempts=0;
    while (placed<target && attempts<target*8) {
        ++attempts;
        const float x=randf(-worldHalfWidth,worldHalfWidth), z=randf(z0,z1);
        const float xRoadCenter = cfg.curveAmp * std::sin(cfg.curveFreq * z);
        if (std::abs(x-xRoadCenter) < minDistFromRoad) continue;

        if (prefab) {
            auto clone=std::dynamic_pointer_cast<Group>(prefab->clone()); if(!clone) continue;
            const float s=treePrefabBaseScale_*randf(0.7f,1.3f); clone->scale.set(s,s,s); clone->position.set(x,0.f,z);
            clone->traverseType<Mesh>([](Mesh& m){ m.name="OBST_TREE"; m.castShadow=m.receiveShadow=false; m.frustumCulled=true; });
            parent.add(clone);
        } else {
            const float h=randf(4.f,8.f), trunkH=h*0.6f, trunkR=h*0.06f, crownR=randf(2.f,4.f);
            auto trunk=Mesh::create(resources_.cylinderGeom, resources_.trunkMat);
            trunk->name="OBST_TREE"; trunk->scale.set(trunkR,trunkH,trunkR); trunk->position.set(x,trunkH*0.5f,z);
            trunk->castShadow=trunk->receiveShadow=false; trunk->frustumCulled=true; parent.add(trunk);
            auto crown=Mesh::create(resources_.sphereGeom, resources_.leafMat);
            crown->name="OBST_TREE"; crown->scale.set(crownR,crownR,crownR); crown->position.set(x,trunkH+crownR*0.9f,z);
            crown->castShadow=crown->receiveShadow=false; crown->frustumCulled=true; parent.add(crown);
        }
        ++placed;
    }
}

/**
 * Scatter grass strands across the terrain, avoiding road/sidewalk areas.
 * Each strand is randomly scaled and rotated for visual variety.
 */
void PropPlacer::placeGrassStrands(Group& parent, const EnvironmentConfig& cfg, std::mt19937& rng,
                                   float z0, float z1, float worldHalfWidth) {
    if (!cfg.addGrass) return;
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    const std::filesystem::path gpath = std::filesystem::path(std::string(PROJECT_SOURCE_DIR)) / "assets" / "grass" / "grass.obj";
    auto prefab = tryLoadPrefab(gpath, grassPrefab_, grassPrefabBaseScale_, 1.f);
    if (!prefab) return;

    auto randf = [&](float a, float b){ return std::uniform_real_distribution<float>(a,b)(rng); };
    const int target = std::max(0, cfg.grassStrandsPerChunk);
    // Wider clear band: road + sidewalks + curbs + safety margin to keep drivable area empty
    const float keepClear = cfg.roadWidth*0.5f + cfg.sidewalkWidth + cfg.curbWidth + 3.0f; // meters

    for (int i = 0; i < target; ++i) {
        const float z=randf(z0,z1);
        const float xRoadCenter = cfg.curveAmp * std::sin(cfg.curveFreq * z);

        // Compute left/right allowed ranges outside the exclusion band
        const float leftMax = xRoadCenter - keepClear;
        const float rightMin = xRoadCenter + keepClear;
        // If the world is too narrow for one side, fall back to the other
        const bool leftPossible = (-worldHalfWidth+1.f) < leftMax;
        const bool rightPossible = (worldHalfWidth-1.f) > rightMin;
        if (!leftPossible && !rightPossible) continue; // nothing to place safely here

        // Choose a side and sample directly from allowed range to avoid post-fixups
        const bool chooseLeft = leftPossible && rightPossible ? (std::uniform_int_distribution<int>(0,1)(rng)==0) : leftPossible;
        float x;
        if (chooseLeft) {
            const float xmin = -worldHalfWidth+1.f;
            const float xmax = std::min(leftMax, worldHalfWidth-1.f);
            if (xmin >= xmax) continue;
            x = randf(xmin, xmax);
        } else {
            const float xmin = std::max(rightMin, -worldHalfWidth+1.f);
            const float xmax = worldHalfWidth-1.f;
            if (xmin >= xmax) continue;
            x = randf(xmin, xmax);
        }

        auto strand=std::dynamic_pointer_cast<Group>(prefab->clone()); if(!strand) continue;
        const float h=std::max(0.1f, cfg.grassTargetHeight*randf(0.75f,1.35f)), s=grassPrefabBaseScale_*h, sw=s*randf(0.65f,1.4f);
        strand->scale.set(sw,s,sw); strand->position.set(x,0.f,z); strand->rotation.y=randf(0.f,math::PI*2.f);
        strand->traverseType<Mesh>([](Mesh& m){ m.castShadow=m.receiveShadow=false; m.frustumCulled=true; });
        parent.add(strand);
    }
}
