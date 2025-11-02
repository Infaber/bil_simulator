#include "scene/TerrainStreamer.hpp"
#include "scene/RoadGenerator.hpp"
#include "scene/PropPlacer.hpp"
#include <random>
#include <cmath>
#include <vector>
#include <algorithm>
#include <string>

using namespace threepp;

// Destructor defined here where PropPlacer and RoadGenerator are complete types
TerrainStreamer::~TerrainStreamer() = default;


TerrainStreamer::TerrainStreamer(Scene& scene, EnvironmentConfig cfg)
    : cfg_(cfg), scene_(&scene), rng_(std::random_device{}()) {

    // Create root group for all streamed content
    root_ = Group::create();
    root_->name = "WORLD_STREAM";
    scene_->add(root_);

    // Calculate chunk size based on road segment length for smooth tessellation
    chunkLength_ = std::max(40.f, cfg_.roadSegment * 10.f);

    // Initialize shared geometries and materials
    initSharedResources();

    // Setup road generator with materials
    RoadGenerator::RoadMaterials roadMats{
        roadMat_,
        sidewalkMat_,
        curbSideMat_
    };
    roadGen_ = std::make_unique<RoadGenerator>(roadMats);

    // Setup prop placer with geometries and materials
    PropPlacer::SharedResources propRes{
        boxGeom_,
        cylinderGeom_,
        sphereGeom_,
        trunkMat_,
        leafMat_,
        buildingMats_
    };
    propPlacer_ = std::make_unique<PropPlacer>(propRes);
}

void TerrainStreamer::initSharedResources() {
    // Create shared geometries (reused across all chunks)
    boxGeom_ = BoxGeometry::create(1.f, 1.f, 1.f);
    cylinderGeom_ = CylinderGeometry::create(0.7f, 1.f, 1.f, 8);
    sphereGeom_ = SphereGeometry::create(1.f, 12, 10);

    // Terrain materials
    groundMat_ = MeshPhongMaterial::create();
    groundMat_->color = Color(0.15f, 0.5f, 0.15f); // Grass green
    groundMat_->shininess = 5;

    roadMat_ = MeshPhongMaterial::create();
    roadMat_->color = Color(0.16f, 0.16f, 0.16f); // Dark gray asphalt
    roadMat_->shininess = 10;

    sidewalkMat_ = MeshPhongMaterial::create();
    sidewalkMat_->color = Color(0.55f, 0.55f, 0.55f); // Light gray concrete
    sidewalkMat_->shininess = 8;

    curbSideMat_ = MeshPhongMaterial::create();
    curbSideMat_->color = Color(0.45f, 0.45f, 0.45f); // Medium gray
    curbSideMat_->shininess = 6;

    // Vegetation materials
    trunkMat_ = MeshPhongMaterial::create();
    trunkMat_->color = Color(0.4f, 0.25f, 0.1f); // Brown bark
    trunkMat_->shininess = 5;

    leafMat_ = MeshPhongMaterial::create();
    leafMat_->color = Color(0.1f, 0.5f, 0.15f); // Leafy green
    leafMat_->shininess = 10;

    // Building material palette (varied colors for visual interest)
    const std::array<Color, 4> buildingColors = {
        Color(0.8f, 0.2f, 0.2f),  // Red
        Color(0.2f, 0.6f, 0.9f),  // Blue
        Color(0.9f, 0.75f, 0.2f), // Yellow
        Color(0.6f, 0.6f, 0.6f)   // Gray
    };

    buildingMats_.clear();
    buildingMats_.reserve(buildingColors.size());
    for (const auto& color : buildingColors) {
        auto mat = MeshPhongMaterial::create();
        mat->color = color;
        mat->shininess = 20;
        buildingMats_.push_back(mat);
    }
}

void TerrainStreamer::disposeRecursive(Object3D& root) {
    // Helper to check if geometry is shared (don't dispose these)
    auto isSharedGeometry = [&](const std::shared_ptr<BufferGeometry>& geom) {
        return geom && (geom.get() == boxGeom_.get() ||
                       geom.get() == cylinderGeom_.get() ||
                       geom.get() == sphereGeom_.get());
    };

    // Helper to check if material is shared (don't dispose these)
    auto isSharedMaterial = [&](const std::shared_ptr<Material>& mat) {
        if (!mat) return false;

        // Check terrain materials
        if (mat.get() == groundMat_.get() ||
            mat.get() == roadMat_.get() ||
            mat.get() == sidewalkMat_.get() ||
            mat.get() == curbSideMat_.get() ||
            mat.get() == trunkMat_.get() ||
            mat.get() == leafMat_.get()) {
            return true;
        }

        // Check building materials
        for (const auto& buildingMat : buildingMats_) {
            if (mat.get() == buildingMat.get()) return true;
        }

        return false;
    };

    // Traverse all meshes and dispose non-shared resources
    root.traverseType<Mesh>([&](Mesh& mesh) {
        if (auto geom = mesh.geometry()) {
            if (!isSharedGeometry(geom)) {
                geom->dispose();
            }
        }
        if (auto mat = mesh.material()) {
            if (!isSharedMaterial(mat)) {
                mat->dispose();
            }
        }
    });
}

// Create chunk if missing and attach to root (immediate build)
void TerrainStreamer::ensureChunk(int idx) {
    if (chunks_.count(idx)) return;
    auto ch = buildChunk(idx);
    chunks_[idx] = ch;
    root_->add(ch);
}

// Enqueue chunk for deferred building respecting budget
void TerrainStreamer::enqueueChunk(int idx) {
    if (chunks_.count(idx)) return; // already built
    if (queued_.count(idx)) return; // already queued
    buildQueue_.push_back(idx);
    queued_.insert(idx);
}

void TerrainStreamer::gcAround(int centerChunkIndex) {
    // Enqueue missing chunks within the streaming window
    const int minChunkIndex = centerChunkIndex - keepBack_;
    const int maxChunkIndex = centerChunkIndex + keepAhead_;

    for (int i = minChunkIndex; i <= maxChunkIndex; ++i) {
        if (!chunks_.count(i)) {
            enqueueChunk(i);
        }
    }

    // Identify chunks outside the streaming window for removal
    std::vector<int> chunksToRemove;
    for (const auto& [chunkIndex, chunkGroup] : chunks_) {
        if (chunkIndex < minChunkIndex || chunkIndex > maxChunkIndex) {
            chunksToRemove.push_back(chunkIndex);
        }
    }

    // Dispose and remove out-of-range chunks
    for (const int chunkIndex : chunksToRemove) {
        auto it = chunks_.find(chunkIndex);
        if (it != chunks_.end()) {
            disposeRecursive(*it->second);
            it->second->removeFromParent();
            chunks_.erase(it);
        }

        // Remove from build queue if still pending
        if (queued_.erase(chunkIndex)) {
            buildQueue_.erase(
                std::remove(buildQueue_.begin(), buildQueue_.end(), chunkIndex),
                buildQueue_.end()
            );
        }
    }
}

void TerrainStreamer::update(const Vector3& playerPos) {
    // Determine which chunk the player is currently in
    const int currentChunkIndex = static_cast<int>(std::floor(playerPos.z / chunkLength_));

    // Update streaming window when player moves to a new chunk
    if (currentChunkIndex != lastCenterIdx_) {
        gcAround(currentChunkIndex);
        lastCenterIdx_ = currentChunkIndex;
    }

    // Build queued chunks within budget to avoid frame spikes
    int remainingBudget = buildBudgetPerUpdate_;
    while (remainingBudget > 0 && !buildQueue_.empty()) {
        const int chunkIndex = buildQueue_.front();
        buildQueue_.erase(buildQueue_.begin());
        queued_.erase(chunkIndex);

        // Skip if already built
        if (chunks_.count(chunkIndex)) {
            --remainingBudget;
            continue;
        }

        // Build and add to scene
        auto chunk = buildChunk(chunkIndex);
        chunks_[chunkIndex] = chunk;
        root_->add(chunk);
        --remainingBudget;
    }
}

std::shared_ptr<Group> TerrainStreamer::buildChunk(int idx) {
    auto chunk = Group::create();
    chunk->name = "CHUNK_" + std::to_string(idx);

    // Chunk bounds
    const float worldWidth = cfg_.groundSize;
    const float worldHalfWidth = worldWidth * 0.5f;
    const float zStart = static_cast<float>(idx) * chunkLength_;
    const float zEnd = zStart + chunkLength_;

    // Deterministic RNG per chunk (ensures consistent generation across runs)
    std::mt19937 chunkRng(static_cast<uint32_t>(idx) ^ 0x9E3779B9u);

    // Create ground plane
    auto ground = Mesh::create(PlaneGeometry::create(worldWidth, chunkLength_), groundMat_);
    ground->rotation.x = -math::PI / 2.f; // Rotate to horizontal
    ground->position.z = zStart + chunkLength_ * 0.5f; // Center in chunk
    ground->receiveShadow = true;
    chunk->add(ground);

    // Generate curved road centerline
    std::vector<Vector3> roadCenterline;
    const int numSegments = static_cast<int>(std::ceil(chunkLength_ / cfg_.roadSegment));
    roadCenterline.reserve(numSegments + 1);

    for (int i = 0; i <= numSegments; ++i) {
        float z = zStart + static_cast<float>(i) * cfg_.roadSegment;
        z = std::min(z, zEnd); // Clamp to chunk end

        const float x = cfg_.curveAmp * std::sin(cfg_.curveFreq * z);
        constexpr float roadHeightOffset = 0.011f; // Slight elevation to prevent z-fighting
        roadCenterline.emplace_back(x, roadHeightOffset, z);
    }

    // Generate road geometry with curbs and sidewalks
    if (roadGen_) {
        roadGen_->generateRoad(*chunk, roadCenterline, cfg_.roadWidth,
                              cfg_.curbWidth, cfg_.curbHeight, cfg_.sidewalkWidth);
    }

    // Place props (buildings and trees)
    if (propPlacer_) {
        propPlacer_->placeBuildings(*chunk, cfg_, chunkRng, zStart, zEnd, worldHalfWidth);
        propPlacer_->placeTrees(*chunk, cfg_, chunkRng, zStart, zEnd, worldHalfWidth);
    }

    return chunk;
}
