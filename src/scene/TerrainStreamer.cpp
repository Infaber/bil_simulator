/**
 * Infinite Terrain Streaming System:
 * Manages procedural generation and lifetime of terrain chunks to create
 * an endless driving experience without loading the entire world into memory.
 *
 * Architecture:
 * World divided into fixed-length chunks along Z-axis
 * Chunks load/unload based on player distance (keep ±2-3 chunks around player)
 * Each chunk contains: road mesh, sidewalks, curbs, trees, buildings
 * Physics colliders generated for obstacles (trees, buildings)
 *
 * Performance optimizations:
 * Shared geometry/materials across all chunks
 * Aggressive cleanup of distant chunks to limit memory usage and avoid memory leak
 *
 * The road follows a sinusoidal curve: x = amplitude * sin(frequency * z)
 */

#include "scene/TerrainStreamer.hpp"
#include "scene/RoadGenerator.hpp"
#include "scene/PropPlacer.hpp"
#include "physics/PhysicsWorld.hpp"
#include <random>
#include <cmath>
#include <algorithm>
#include <btBulletDynamicsCommon.h>

using namespace threepp;

// Global registry of line collider physics bodies for line-following mode
static std::unordered_map<int, std::vector<btRigidBody*>> lineColliders_;

/**
 * Destructor - clean up all chunks and physics bodies.
 * Must properly dispose of GPU resources and Bullet rigid bodies to prevent leaks.
 */
TerrainStreamer::~TerrainStreamer() {
    // Remove all loaded chunks
    for (auto& [idx, grp] : chunks_) {
        if (grp) { disposeRecursive(*grp); grp->removeFromParent(); }

        // Clean up line-following sensor colliders for this chunk
        auto it = lineColliders_.find(idx);
        if (it != lineColliders_.end()) {
            if (physics_) { for (auto* body : it->second) physics_->removeSensorBody(body); }
            else { for (auto* body : it->second) { delete body->getMotionState(); delete body->getCollisionShape(); delete body; } }
            lineColliders_.erase(it);
        }
    }
    chunks_.clear(); queued_.clear(); buildQueue_.clear();

    // Safety: clean up any remaining line colliders
    if (!lineColliders_.empty()) {
        if (physics_) { for (auto& kv : lineColliders_) for (auto* body : kv.second) physics_->removeSensorBody(body); }
        else { for (auto& kv : lineColliders_) for (auto* body : kv.second) { delete body->getMotionState(); delete body->getCollisionShape(); delete body; } }
        lineColliders_.clear();
    }

    if (root_) { root_->removeFromParent(); root_.reset(); }
}


 // Pre-creates shared geometry and materials for efficient instancing across chunks.

TerrainStreamer::TerrainStreamer(Scene& scene, EnvironmentConfig cfg)
    : cfg_(cfg), scene_(&scene), rng_(std::random_device{}()) {
    root_ = Group::create(); root_->name = "WORLD_STREAM"; scene_->add(root_);
    chunkLength_ = std::max(40.f, cfg_.roadSegment * 10.f);  // Each chunk covers 10 road segments
    initSharedResources();

    RoadGenerator::RoadMaterials roadMats{roadMat_, sidewalkMat_, curbSideMat_};
    roadGen_ = std::make_unique<RoadGenerator>(roadMats);

    PropPlacer::SharedResources propRes{boxGeom_, cylinderGeom_, sphereGeom_, trunkMat_, leafMat_, buildingMats_};
    propPlacer_ = std::make_unique<PropPlacer>(propRes);
}

 //Create shared geometry and material instances.
void TerrainStreamer::initSharedResources() {
    boxGeom_ = BoxGeometry::create(1.f,1.f,1.f);
    cylinderGeom_ = CylinderGeometry::create(0.7f,1.f,1.f,8);  // Tree trunks
    sphereGeom_ = SphereGeometry::create(1.f,12,10);            // Tree foliage

    // Material textures
    groundMat_ = MeshPhongMaterial::create(); groundMat_->color = {0.15f,0.5f,0.15f}; groundMat_->shininess = 5;   // Grass
    roadMat_ = MeshPhongMaterial::create(); roadMat_->color = {0.16f,0.16f,0.16f}; roadMat_->shininess = 10;      // Road
    sidewalkMat_ = MeshPhongMaterial::create(); sidewalkMat_->color = {0.55f,0.55f,0.55f}; sidewalkMat_->shininess = 8;  // Concrete
    curbSideMat_ = MeshPhongMaterial::create(); curbSideMat_->color = {0.45f,0.45f,0.45f}; curbSideMat_->shininess = 6;
    trunkMat_ = MeshPhongMaterial::create(); trunkMat_->color = {0.4f,0.25f,0.1f}; trunkMat_->shininess = 5;      // Brown bark
    leafMat_ = MeshPhongMaterial::create(); leafMat_->color = {0.1f,0.5f,0.15f}; leafMat_->shininess = 10;        // Green leaves
}


void TerrainStreamer::disposeRecursive(Object3D& root) {
    root.removeFromParent();
    root.traverseType<Mesh>([&](Mesh& mesh){ if (auto geom=mesh.geometry()) geom->dispose(); if (auto mat=mesh.material()) mat->dispose(); });
}

 // Load a chunk immediately if not already loaded.
void TerrainStreamer::ensureChunk(int idx) {
    if (chunks_.count(idx)) return;
    auto ch = buildChunk(idx); chunks_[idx] = ch; root_->add(ch);
}

//Queue a chunk
void TerrainStreamer::enqueueChunk(int idx) {
    if (chunks_.count(idx) || queued_.count(idx)) return;
    buildQueue_.push_back(idx); queued_.insert(idx);
}

 //Garbage collection: load nearby chunks, unload distant ones.
void TerrainStreamer::gcAround(int centerChunkIndex) {
    const int minIdx=centerChunkIndex-keepBack_, maxIdx=centerChunkIndex+keepAhead_;

    // Queue missing chunks in the keep range for loading
    for (int i=minIdx; i<=maxIdx; ++i) if (!chunks_.count(i)) enqueueChunk(i);

    // Find chunks outside the keep range for unloading
    std::vector<int> toRemove;
    for (const auto& [k,v] : chunks_) if (k<minIdx || k>maxIdx) toRemove.push_back(k);

    // Unload distant chunks to free memory
    for (int k : toRemove) {
        auto it = chunks_.find(k);
        if (it != chunks_.end()) { disposeRecursive(*it->second); it->second->removeFromParent(); chunks_.erase(it); }

        // Also remove physics sensor bodies for this chunk
        if (physics_) {
            auto lcIt = lineColliders_.find(k);
            if (lcIt != lineColliders_.end()) { for (auto* body : lcIt->second) physics_->removeSensorBody(body); lineColliders_.erase(lcIt); }
        }

        // Cancel pending build if chunk was queued
        if (queued_.erase(k)) buildQueue_.erase(std::remove(buildQueue_.begin(), buildQueue_.end(), k), buildQueue_.end());
    }
}

 //Rebuild the centerline lookup cache from currently loaded chunks.
void TerrainStreamer::rebuildCenterlineCache() {
    centerlineCache_.clear();
    if (chunks_.empty()) return;

    // Find Z-range of loaded chunks
    int minIdx=std::numeric_limits<int>::max(), maxIdx=std::numeric_limits<int>::min();
    for (const auto& [k,v] : chunks_) { minIdx=std::min(minIdx,k); maxIdx=std::max(maxIdx,k); }

    const float zStart=static_cast<float>(minIdx)*chunkLength_, zEnd=static_cast<float>(maxIdx+1)*chunkLength_;
    const int numSegments=static_cast<int>(std::ceil((zEnd-zStart)/cfg_.roadSegment));
    centerlineCache_.reserve(numSegments+1);

    // Sample centerline
    for (int i=0; i<=numSegments; ++i) {
        float z = std::min(zStart + static_cast<float>(i)*cfg_.roadSegment, zEnd);
        const float x = cfg_.curveAmp * std::sin(cfg_.curveFreq * z);
        centerlineCache_.emplace_back(x, 0.f, z);
    }

    // Store Z-bounds
    centerlineCacheZMin_ = centerlineCache_.empty() ? -1e9f : centerlineCache_.front().z;
    centerlineCacheZMax_ = centerlineCache_.empty() ? 1e9f : centerlineCache_.back().z;
}

// Update visible terrain based on player position.
void TerrainStreamer::update(const Vector3& playerPos) {
    const int currentChunkIndex = static_cast<int>(std::floor(playerPos.z / chunkLength_));

    // Player moved to a new chunk, update visible set
    if (currentChunkIndex != lastCenterIdx_) {
        gcAround(currentChunkIndex); lastCenterIdx_ = currentChunkIndex;
        rebuildCenterlineCache();
    }

    // Process build queue with frame budget (to avoid frame drops)
    int remaining = buildBudgetPerUpdate_;
    while (remaining>0 && !buildQueue_.empty()) {
        const int idx = buildQueue_.front(); buildQueue_.erase(buildQueue_.begin()); queued_.erase(idx);
        if (!chunks_.count(idx)) { auto ch = buildChunk(idx); chunks_[idx] = ch; root_->add(ch); }
        --remaining;
    }
}

// Get the X position of the road centerline at a given Z using cached samples.
float TerrainStreamer::getCenterlineX(float z) const {
    // Out of range or no cache, fall back to direct calculation
    if (centerlineCache_.empty() || z<centerlineCacheZMin_ || z>centerlineCacheZMax_) {
        return cfg_.curveAmp * std::sin(cfg_.curveFreq * z);
    }

    // Linear search through cached points
    for (size_t i=0; i+1<centerlineCache_.size(); ++i) {
        const auto& p0=centerlineCache_[i], &p1=centerlineCache_[i+1];
        if (z>=p0.z && z<=p1.z) {
            const float len=p1.z-p0.z;
            // Guard against division by zero with stronger threshold
            float t = (len > 1e-4f) ? (z-p0.z)/len : 0.f;
            return p0.x*(1.f-t) + p1.x*t;
        }
    }
    return centerlineCache_.back().x;
}

/**
 * Build a single terrain chunk with all its contents.
 *
 * Contents:
 * 1. Ground plane (grass)
 * 2. Road mesh with sidewalks and curbs
 * 3. Line-following sensor points (invisible physics boxes on centerline)
 * 4. Props (trees, buildings)
 */
std::shared_ptr<Group> TerrainStreamer::buildChunk(int idx) {
    auto chunk = Group::create(); chunk->name = "CHUNK_" + std::to_string(idx);
    const float z0 = idx*chunkLength_, z1 = z0 + chunkLength_;
    const float halfWidth = cfg_.groundSize*0.5f;

    // Ground plane (grass base layer)
    auto ground = Mesh::create(PlaneGeometry::create(cfg_.groundSize, chunkLength_), groundMat_);
    ground->rotation.x = -math::PI/2.f;  // Rotate to horizontal
    ground->position.z = z0+chunkLength_*0.5f;  // Center in chunk
    ground->receiveShadow = true;
    chunk->add(ground);

    // Generate centerline points following sinus curve
    std::vector<Vector3> roadCenterline;
    const int numSegments = static_cast<int>(std::ceil(chunkLength_/cfg_.roadSegment));
    roadCenterline.reserve(numSegments+1);
    for (int i=0; i<=numSegments; ++i) {
        float z = std::min(z0 + static_cast<float>(i)*cfg_.roadSegment, z1);
        const float x = cfg_.curveAmp * std::sin(cfg_.curveFreq * z);
        constexpr float roadHeightOffset = 0.011f;  // Slightly above ground to prevent Z-fighting
        roadCenterline.emplace_back(x, roadHeightOffset, z);
    }

    // Build road mesh (road, curbs, sidewalks)
    if (roadGen_) roadGen_->generateRoad(*chunk, roadCenterline, cfg_.roadWidth, cfg_.curbWidth, cfg_.curbHeight, cfg_.sidewalkWidth);

    // Create invisible point for line follower mode along centerline
    if (physics_ && !roadCenterline.empty()) {
        std::vector<btRigidBody*> bodies;
        for (size_t i=0; i+1<roadCenterline.size(); ++i) {
            const Vector3& p0=roadCenterline[i], &p1=roadCenterline[i+1];
            const float len=(p1-p0).length();
            if (len<0.01f) continue;  // Skip degenerate segments
            const Vector3 mid = (p0+p1)*0.5f;

            const float halfWidth=0.15f, halfHeight=0.05f, halfLen=len*0.5f;
            auto* shape = new btBoxShape(btVector3(halfWidth, halfHeight, halfLen));

            // Position at segment midpoint
            btTransform tr; tr.setIdentity(); tr.setOrigin(btVector3(mid.x, mid.y, mid.z));

            // Orient box to align with road direction (guard against zero-length vector)
            Vector3 dir = (p1-p0);
            if (dir.length() > 1e-6f) {
                dir.normalize();
            } else {
                dir.set(0, 0, 1);  // Default to forward direction if points are identical
            }
            const btVector3 zAxis(dir.x,dir.y,dir.z), up(0,1,0);
            btVector3 xAxis=up.cross(zAxis); if(xAxis.length2()<1e-6) xAxis=btVector3(1,0,0);
            btVector3 yAxis=zAxis.cross(xAxis);
            btMatrix3x3 basis(xAxis.x(),yAxis.x(),zAxis.x(), xAxis.y(),yAxis.y(),zAxis.y(), xAxis.z(),yAxis.z(),zAxis.z());
            tr.setBasis(basis);

            // Create sensor rigid
            auto* motion = new btDefaultMotionState(tr);
            btRigidBody::btRigidBodyConstructionInfo info(0.0f, motion, shape);
            auto* body = new btRigidBody(info);
            body->setCollisionFlags(body->getCollisionFlags() | btCollisionObject::CF_NO_CONTACT_RESPONSE);  // Ghost object
            body->setUserIndex(42);  // Tag for line-follower recognition
            if (physics_) physics_->addSensorBody(body);
            bodies.push_back(body);
        }
        lineColliders_[idx] = std::move(bodies);
    }

    // Place procedural props (trees, buildings, grass)
    if (propPlacer_) {
        propPlacer_->placeBuildings(*chunk, cfg_, rng_, z0, z1, halfWidth);
        propPlacer_->placeTrees(*chunk, cfg_, rng_, z0, z1, halfWidth);
        propPlacer_->placeGrassStrands(*chunk, cfg_, rng_, z0, z1, halfWidth);
    }

    return chunk;
}
