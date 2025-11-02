#pragma once

#include <threepp/threepp.hpp>
#include <memory>
#include <unordered_map>
#include <limits>
#include <random>
#include <vector>
#include <unordered_set>
#include "scene/Environment.hpp" // for EnvironmentConfig

// Forward declarations
class RoadGenerator;
class PropPlacer;

// TerrainStreamer
// ----------------
// Streams world content (ground tiles, a curved road, buildings, and trees)
// in and out around the player's position. The world is split into fixed-size
// chunks along the Z axis. As the player moves forward/backward, chunks ahead
// are generated and chunks far behind are disposed to keep the scene light.
// - Construct with a reference to a Scene and an EnvironmentConfig
// - Call update(playerPos) every frame with the player's world position
// - The streamer manages its own root Group (WORLD_STREAM) inside the scene
// - Generation is deterministic per chunk index during a run (rand-based)
class TerrainStreamer {
public:
    // Create a streamer bound to the provided scene and using the given config.
    // Nothing is generated until update() is called.
    TerrainStreamer(threepp::Scene& scene, EnvironmentConfig cfg);

    // Destructor must be declared here and defined in .cpp to work with forward-declared unique_ptr members
    ~TerrainStreamer();

    // Update streaming window based on player position (world coordinates).
    // This will ensure a small window of chunks exists around the player
    // and will garbage-collect any chunks that fall outside the window.
    void update(const threepp::Vector3& playerPos);

private:
    // Copy of environment configuration parameters used for generation.
    EnvironmentConfig cfg_;

    // Scene we attach our generated content to.
    threepp::Scene* scene_{};

    // Parent node that holds all live chunks (named WORLD_STREAM).
    std::shared_ptr<threepp::Group> root_;

    // World length per chunk (in Z). Larger chunk = fewer updates, more content per chunk.
    float chunkLength_ = 80.f;

    // How many chunks to keep ahead (positive Z) and behind (negative Z) relative to player.
    int keepAhead_ = 4;
    int keepBack_ = 3;

    // Limit how many brand new chunks we build per update to reduce stutter.
    int buildBudgetPerUpdate_ = 1;

    // Queue of chunk indices to build when budget allows, and a set to avoid duplicates.
    std::vector<int> buildQueue_;
    std::unordered_set<int> queued_;

    // Active chunks keyed by chunk index (floor(z / chunkLength_)).
    std::unordered_map<int, std::shared_ptr<threepp::Group>> chunks_;

    // Last center chunk index used to avoid redundant updates.
    int lastCenterIdx_ = std::numeric_limits<int>::min();

    // Random generator for chunk loading
    std::mt19937 rng_;

    // Shared resources to reduce per-chunk allocations and GPU uploads.
    std::shared_ptr<threepp::BufferGeometry> boxGeom_;      // unit box (1x1x1)
    std::shared_ptr<threepp::BufferGeometry> cylinderGeom_; // unit cylinder (rTop/rBottom ratio), height 1
    std::shared_ptr<threepp::BufferGeometry> sphereGeom_;   // unit sphere (r=1)

    std::shared_ptr<threepp::MeshPhongMaterial> groundMat_;
    std::shared_ptr<threepp::MeshPhongMaterial> roadMat_;
    std::shared_ptr<threepp::MeshPhongMaterial> trunkMat_;
    std::shared_ptr<threepp::MeshPhongMaterial> leafMat_;
    std::vector<std::shared_ptr<threepp::MeshPhongMaterial>> buildingMats_;
    std::shared_ptr<threepp::MeshPhongMaterial> sidewalkMat_; // used as curb top
    std::shared_ptr<threepp::MeshPhongMaterial> curbSideMat_; // vertical curb face

    // Generators for specialized content
    std::unique_ptr<RoadGenerator> roadGen_;
    std::unique_ptr<PropPlacer> propPlacer_;

    // Ensure shared resources are created.
    void initSharedResources();

    // Ensure a given chunk exists; if not, build and attach it.
    void ensureChunk(int idx);

    // Enqueue chunk for building if missing; creation will occur respecting budget.
    void enqueueChunk(int idx);

    // Ensure window of chunks around centerIdx exists and remove others.
    void gcAround(int centerIdx);

    // Build and return a chunk group for a given chunk index.
    std::shared_ptr<threepp::Group> buildChunk(int idx);

    // Helper: dispose geometry/materials for all meshes below a node, skipping shared ones.
    void disposeRecursive(threepp::Object3D& root);
};
