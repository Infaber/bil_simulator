#pragma once
#include <threepp/threepp.hpp>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "thirdparty/bvh/BVH.hpp"

// CollisionSystem
// ----------------
// Caches BVHs for obstacle meshes (buildings/trees) under the streaming root and
// provides simple sphere-vs-world collision queries for the car.
class CollisionSystem {
public:
    explicit CollisionSystem(std::shared_ptr<threepp::Scene> scene);

    // Refresh index: discover new obstacle meshes and prune destroyed ones.
    // Cheap incremental scan; safe to call every frame.
    void updateIndex();

    // Test a sphere at 'center' with 'radius' against all registered obstacles.
    // Returns true if any intersection occurs.
    bool testSphereCollision(const threepp::Vector3& center, float radius) const;

private:
    std::shared_ptr<threepp::Scene> scene_;

    struct Entry {
        const threepp::Mesh* mesh{}; // non-owning pointer
        std::unique_ptr<threepp::BVH> bvh; // built from mesh geometry in local space
    };

    // Cache by raw Mesh* address for quick lookup.
    std::unordered_map<const threepp::Mesh*, Entry> entries_;

    // Heuristic: Recognize obstacles by name prefix set by TerrainStreamer.
    static bool isObstacle(const threepp::Object3D& obj);

    // Try to ensure an entry exists for a Mesh obstacle.
    void ensureEntry(threepp::Mesh& mesh);

    // Remove entries not present in 'current' set detected this frame.
    void pruneMissing(const std::unordered_set<const threepp::Mesh*>& current);
};

