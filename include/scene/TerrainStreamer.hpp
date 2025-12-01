#pragma once
#include <threepp/threepp.hpp>
#include <memory>
#include <unordered_map>
#include <limits>
#include <random>
#include <vector>
#include <unordered_set>
#include "scene/Environment.hpp"

class RoadGenerator;
class PropPlacer;

// Streams terrain chunks (ground, road, props) around player position
class TerrainStreamer {
public:
    TerrainStreamer(threepp::Scene& scene, EnvironmentConfig cfg);
    ~TerrainStreamer();

    void update(const threepp::Vector3& playerPos);
    void setPhysics(class PhysicsWorld* physics) { physics_ = physics; }
    float getCenterlineX(float z) const;

private:
    EnvironmentConfig cfg_{};
    threepp::Scene* scene_{};
    std::shared_ptr<threepp::Group> root_;
    float chunkLength_{80.f};
    int keepAhead_{4}, keepBack_{3}, buildBudgetPerUpdate_{1};
    std::vector<int> buildQueue_;
    std::unordered_set<int> queued_;
    std::unordered_map<int, std::shared_ptr<threepp::Group>> chunks_;
    int lastCenterIdx_{std::numeric_limits<int>::min()};
    std::mt19937 rng_;
    std::shared_ptr<threepp::BufferGeometry> boxGeom_, cylinderGeom_, sphereGeom_;
    std::shared_ptr<threepp::MeshPhongMaterial> groundMat_, roadMat_, trunkMat_, leafMat_, sidewalkMat_, curbSideMat_;
    std::vector<std::shared_ptr<threepp::MeshPhongMaterial>> buildingMats_;
    std::unique_ptr<RoadGenerator> roadGen_;
    std::unique_ptr<PropPlacer> propPlacer_;
    class PhysicsWorld* physics_{};
    mutable std::vector<threepp::Vector3> centerlineCache_;
    mutable float centerlineCacheZMin_{-1e9f}, centerlineCacheZMax_{1e9f};

    void initSharedResources();
    void ensureChunk(int idx);
    void enqueueChunk(int idx);
    void gcAround(int centerIdx);
    std::shared_ptr<threepp::Group> buildChunk(int idx);
    void disposeRecursive(threepp::Object3D& root);
    void rebuildCenterlineCache();
};
