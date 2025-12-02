/**
 * EnvironmentAssets manages shared geometry, materials, and generation
 * for environmental props (buildings, trees). Uses caching to reduce memory usage.
 */
#include "scene/EnvironmentAssets.hpp"
#include <random>

using namespace threepp;

EnvironmentAssets::EnvironmentAssets() : rng_(std::random_device{}()) {}

/**
 * Load shared resources: geometries, materials, and textures.
 * - Shared geometries reduce memory (box, cylinder, sphere, plane reused across instances)
 * - Building materials use varied color palette for visual diversity
 * - Tree textures loaded from assets folder (bark + leaves with alpha cutout)
 */
void EnvironmentAssets::load() {
    enableBuildings_ = enableTrees_ = true;

    // Create shared unit geometries (scaled per-instance to reduce memory)
    sharedBox_ = BoxGeometry::create(1.f,1.f,1.f);
    sharedCylinder_ = CylinderGeometry::create(1.f,1.f,1.f,8);  // Low poly for performance
    sharedSphere_ = SphereGeometry::create(1.f,12,10);

    // Building color palette: red, blue, yellow, gray
    buildingMats_.clear();
    Color palette[] = {{0.8f,0.2f,0.2f},{0.2f,0.6f,0.9f},{0.9f,0.75f,0.2f},{0.6f,0.6f,0.6f}};
    for (const auto& c : palette) {
        auto m = MeshPhongMaterial::create(); m->color = c; m->shininess = 20;
        buildingMats_.push_back(m);
    }

    // Tree materials: brown bark, green crown
    trunkMat_ = MeshPhongMaterial::create(); trunkMat_->color = {0.4f,0.25f,0.1f};
    leafMat_ = MeshPhongMaterial::create(); leafMat_->color = {0.1f,0.5f,0.15f};
}

// Query if asset types are enabled
bool EnvironmentAssets::hasBuildings() const { return enableBuildings_; }
bool EnvironmentAssets::hasTrees() const { return enableTrees_; }

// Factory methods: create new instances on demand
std::shared_ptr<Object3D> EnvironmentAssets::makeBuildingInstance() const {
    return enableBuildings_ ? createProceduralBuilding() : nullptr;
}

std::shared_ptr<Object3D> EnvironmentAssets::makeTreeInstance() const {
    return enableTrees_ ? createProceduralTree() : nullptr;
}

/**
 * Generate a building with random dimensions and window details.
 * Each building has: body box, roof slab, and emissive windows.
 */
std::shared_ptr<Object3D> EnvironmentAssets::createProceduralBuilding() const {
    std::uniform_real_distribution<float> widthDist(5.f,15.f), heightDist(8.f,30.f), depthDist(5.f,15.f);
    std::uniform_int_distribution<size_t> matDist(0, buildingMats_.size()-1);

    const float w=widthDist(rng_), h=heightDist(rng_), d=depthDist(rng_);
    auto grp = Group::create();

    // Main building body
    auto body = Mesh::create(sharedBox_, buildingMats_[matDist(rng_)]);
    body->scale.set(w,h,d); body->position.y = h*0.5f;
    body->castShadow = body->receiveShadow = true;
    grp->add(body);

    // Roof slab (slightly wider than body)
    auto roof = Mesh::create(sharedBox_, buildingMats_[matDist(rng_)]);
    roof->scale.set(w*1.05f,h*0.08f,d*1.05f); roof->position.y = h + h*0.04f;
    roof->castShadow = roof->receiveShadow = true;
    grp->add(roof);

    // Window details (emissive for interior lighting effect)
    std::uniform_int_distribution<int> windowsDist(2,5);
    const int numWindows = windowsDist(rng_);
    auto windowMat = MeshPhongMaterial::create();
    windowMat->color = {0.2f,0.2f,0.3f};
    windowMat->emissive = {0.4f,0.4f,0.2f}; windowMat->emissiveIntensity=0.3f;  // Warm glow

    for (int i=0; i<numWindows; ++i) {
        std::uniform_real_distribution<float> xDist(-w*0.4f,w*0.4f), yDist(h*0.2f,h*0.8f);
        auto win = Mesh::create(BoxGeometry::create(w*0.15f,h*0.1f,0.05f), windowMat);
        win->position.set(xDist(rng_), yDist(rng_), d*0.51f);  // Slightly in front of facade
        win->castShadow = false; win->receiveShadow = false;
        grp->add(win);
    }
    return grp;
}

/**
 * Generate a tree with trunk and crown.
 * Crown is a sphere scaled to ellipsoid shape.
 */
std::shared_ptr<Object3D> EnvironmentAssets::createProceduralTree() const {
    std::uniform_real_distribution<float> heightDist(6.f,12.f), trunkRadiusDist(0.2f,0.5f);
    std::uniform_real_distribution<float> crownRadiusDist(2.f,4.f), crownHeightDist(3.f,6.f);

    const float totalH=heightDist(rng_), trunkH=totalH*0.55f, trunkR=trunkRadiusDist(rng_);
    const float crownR=crownRadiusDist(rng_), crownH=crownHeightDist(rng_);

    auto grp = Group::create();

    // Trunk (cylinder with bark texture if available)
    auto trunk = Mesh::create(sharedCylinder_, trunkMat_);
    trunk->scale.set(trunkR, trunkH*0.5f, trunkR); trunk->position.y = trunkH*0.5f;
    trunk->castShadow = trunk->receiveShadow = true;
    grp->add(trunk);

    // Crown (sphere with green material)
    auto crown = Mesh::create(sharedSphere_, leafMat_);
    crown->scale.set(crownR, crownH*0.5f, crownR); crown->position.y = trunkH + crownH*0.3f;
    crown->castShadow = crown->receiveShadow = true;
    grp->add(crown);

    return grp;
}

