#pragma once
#include <threepp/threepp.hpp>
#include <memory>
#include <unordered_map>
#include <limits>
#include <random>
#include "scene/Environment.hpp" // for EnvironmentConfig

class TerrainStreamer {
public:
    TerrainStreamer(threepp::Scene& scene, EnvironmentConfig cfg);
    void update(const threepp::Vector3& playerPos);

private:
    EnvironmentConfig cfg_;
    threepp::Scene* scene_{};
    std::shared_ptr<threepp::Group> root_;

    float chunkLength_ = 80.f;     // world length per chunk along Z
    int keepAhead_ = 4;            // number of chunks to keep ahead of player
    int keepBack_ = 3;             // number of chunks to keep behind player

    std::unordered_map<int, std::shared_ptr<threepp::Group>> chunks_;
    int lastCenterIdx_ = std::numeric_limits<int>::min();

    std::mt19937 rng_;

    void ensureChunk(int idx);
    void gcAround(int centerIdx);
    std::shared_ptr<threepp::Group> buildChunk(int idx);
    static void disposeRecursive(threepp::Object3D& root);
};
