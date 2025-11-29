#include "scene/TerrainStreamer.hpp"
#include "scene/RoadGenerator.hpp"
#include "scene/PropPlacer.hpp"
#include "physics/PhysicsWorld.hpp"
#include <random>
#include <cmath>
#include <vector>
#include <algorithm>
#include <string>
#include <btBulletDynamicsCommon.h>

using namespace threepp;

static std::unordered_map<int, std::vector<btRigidBody*>> lineColliders_;

TerrainStreamer::~TerrainStreamer() = default;

TerrainStreamer::TerrainStreamer(Scene& scene, EnvironmentConfig cfg)
    : cfg_(cfg), scene_(&scene), rng_(std::random_device{}()) {
    root_ = Group::create();
    root_->name = "WORLD_STREAM";
    scene_->add(root_);

    chunkLength_ = std::max(40.f, cfg_.roadSegment * 10.f);

    initSharedResources();

    RoadGenerator::RoadMaterials roadMats{ roadMat_, sidewalkMat_, curbSideMat_ };
    roadGen_ = std::make_unique<RoadGenerator>(roadMats);

    PropPlacer::SharedResources propRes{ boxGeom_, cylinderGeom_, sphereGeom_, trunkMat_, leafMat_, buildingMats_ };
    propPlacer_ = std::make_unique<PropPlacer>(propRes);
}

void TerrainStreamer::initSharedResources() {
    boxGeom_ = BoxGeometry::create(1.f, 1.f, 1.f);
    cylinderGeom_ = CylinderGeometry::create(0.7f, 1.f, 1.f, 8);
    sphereGeom_ = SphereGeometry::create(1.f, 12, 10);

    groundMat_ = MeshPhongMaterial::create();
    groundMat_->color = Color(0.15f, 0.5f, 0.15f);
    groundMat_->shininess = 5;

    roadMat_ = MeshPhongMaterial::create();
    roadMat_->color = Color(0.16f, 0.16f, 0.16f);
    roadMat_->shininess = 10;

    sidewalkMat_ = MeshPhongMaterial::create();
    sidewalkMat_->color = Color(0.55f, 0.55f, 0.55f);
    sidewalkMat_->shininess = 8;

    curbSideMat_ = MeshPhongMaterial::create();
    curbSideMat_->color = Color(0.45f, 0.45f, 0.45f);
    curbSideMat_->shininess = 6;

    trunkMat_ = MeshPhongMaterial::create();
    trunkMat_->color = Color(0.4f, 0.25f, 0.1f);
    trunkMat_->shininess = 5;

    leafMat_ = MeshPhongMaterial::create();
    leafMat_->color = Color(0.1f, 0.5f, 0.15f);
    leafMat_->shininess = 10;

    const std::array<Color, 4> buildingColors = {
        Color(0.8f, 0.2f, 0.2f),
        Color(0.2f, 0.6f, 0.9f),
        Color(0.9f, 0.75f, 0.2f),
        Color(0.6f, 0.6f, 0.6f)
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
    auto isSharedGeometry = [&](const std::shared_ptr<BufferGeometry>& geom) {
        return geom && (geom.get() == boxGeom_.get() || geom.get() == cylinderGeom_.get() || geom.get() == sphereGeom_.get());
    };
    auto isSharedMaterial = [&](const std::shared_ptr<Material>& mat) {
        if (!mat) return false;
        if (mat.get() == groundMat_.get() || mat.get() == roadMat_.get() || mat.get() == sidewalkMat_.get() || mat.get() == curbSideMat_.get() || mat.get() == trunkMat_.get() || mat.get() == leafMat_.get()) return true;
        for (const auto& m : buildingMats_) if (mat.get() == m.get()) return true;
        return false;
    };
    root.traverseType<Mesh>([&](Mesh& mesh) {
        if (auto geom = mesh.geometry()) { if (!isSharedGeometry(geom)) geom->dispose(); }
        if (auto mat = mesh.material()) { if (!isSharedMaterial(mat)) mat->dispose(); }
    });
}

void TerrainStreamer::ensureChunk(int idx) {
    if (chunks_.count(idx)) return;
    auto ch = buildChunk(idx);
    chunks_[idx] = ch;
    root_->add(ch);
}

void TerrainStreamer::enqueueChunk(int idx) {
    if (chunks_.count(idx) || queued_.count(idx)) return;
    buildQueue_.push_back(idx);
    queued_.insert(idx);
}

void TerrainStreamer::gcAround(int centerChunkIndex) {
    const int minIdx = centerChunkIndex - keepBack_;
    const int maxIdx = centerChunkIndex + keepAhead_;
    for (int i = minIdx; i <= maxIdx; ++i) if (!chunks_.count(i)) enqueueChunk(i);

    std::vector<int> toRemove;
    for (const auto& [k, v] : chunks_) if (k < minIdx || k > maxIdx) toRemove.push_back(k);
    for (int k : toRemove) {
        auto it = chunks_.find(k);
        if (it != chunks_.end()) {
            disposeRecursive(*it->second);
            it->second->removeFromParent();
            chunks_.erase(it);
        }
        // remove physics colliders for this chunk
        if (physics_) {
            auto lcIt = lineColliders_.find(k);
            if (lcIt != lineColliders_.end()) {
                for (auto* body : lcIt->second) physics_->removeSensorBody(body);
                lineColliders_.erase(lcIt);
            }
        }
        if (queued_.erase(k)) {
            buildQueue_.erase(std::remove(buildQueue_.begin(), buildQueue_.end(), k), buildQueue_.end());
        }
    }
}

void TerrainStreamer::rebuildCenterlineCache() {
    centerlineCache_.clear();
    if (chunks_.empty()) return;

    // Find min/max chunk indices
    int minIdx = std::numeric_limits<int>::max();
    int maxIdx = std::numeric_limits<int>::min();
    for (const auto& [k, v] : chunks_) {
        minIdx = std::min(minIdx, k);
        maxIdx = std::max(maxIdx, k);
    }

    // Generate centerline for the entire active window
    const float zStart = static_cast<float>(minIdx) * chunkLength_;
    const float zEnd = static_cast<float>(maxIdx + 1) * chunkLength_;
    const int numSegments = static_cast<int>(std::ceil((zEnd - zStart) / cfg_.roadSegment));
    centerlineCache_.reserve(numSegments + 1);

    for (int i = 0; i <= numSegments; ++i) {
        float z = std::min(zStart + static_cast<float>(i) * cfg_.roadSegment, zEnd);
        const float x = cfg_.curveAmp * std::sin(cfg_.curveFreq * z);
        centerlineCache_.emplace_back(x, 0.f, z);
    }

    centerlineCacheZMin_ = centerlineCache_.empty() ? -1e9f : centerlineCache_.front().z;
    centerlineCacheZMax_ = centerlineCache_.empty() ? 1e9f : centerlineCache_.back().z;
}

void TerrainStreamer::update(const Vector3& playerPos) {
    const int currentChunkIndex = static_cast<int>(std::floor(playerPos.z / chunkLength_));
    if (currentChunkIndex != lastCenterIdx_) {
        gcAround(currentChunkIndex);
        lastCenterIdx_ = currentChunkIndex;

        // Rebuild centerline cache for active window
        rebuildCenterlineCache();
    }

    int remaining = buildBudgetPerUpdate_;
    while (remaining > 0 && !buildQueue_.empty()) {
        const int idx = buildQueue_.front();
        buildQueue_.erase(buildQueue_.begin());
        queued_.erase(idx);
        if (!chunks_.count(idx)) {
            auto ch = buildChunk(idx);
            chunks_[idx] = ch;
            root_->add(ch);
        }
        --remaining;
    }
}

float TerrainStreamer::getCenterlineX(float z) const {
    if (centerlineCache_.empty() || z < centerlineCacheZMin_ || z > centerlineCacheZMax_) {
        return cfg_.curveAmp * std::sin(cfg_.curveFreq * z);
    }
    for (size_t i = 0; i + 1 < centerlineCache_.size(); ++i) {
        const auto& p0 = centerlineCache_[i];
        const auto& p1 = centerlineCache_[i + 1];
        if (z >= p0.z && z <= p1.z) {
            const float len = p1.z - p0.z;
            float t = len > 1e-5f ? (z - p0.z) / len : 0.f;
            return p0.x * (1.f - t) + p1.x * t;
        }
    }
    return centerlineCache_.back().x;
}


std::shared_ptr<Group> TerrainStreamer::buildChunk(int idx) {
    auto chunk = Group::create();
    chunk->name = "CHUNK_" + std::to_string(idx);

    const float worldWidth = cfg_.groundSize;
    const float worldHalfWidth = worldWidth * 0.5f;
    const float zStart = static_cast<float>(idx) * chunkLength_;
    const float zEnd = zStart + chunkLength_;

    // Ground: simple green plane
    auto ground = Mesh::create(PlaneGeometry::create(worldWidth, chunkLength_), groundMat_);
    ground->rotation.x = -math::PI / 2.f;
    ground->position.z = zStart + chunkLength_ * 0.5f;
    ground->receiveShadow = true;
    chunk->add(ground);

    // Road centerline
    std::vector<Vector3> roadCenterline;
    const int numSegments = static_cast<int>(std::ceil(chunkLength_ / cfg_.roadSegment));
    roadCenterline.reserve(numSegments + 1);
    for (int i = 0; i <= numSegments; ++i) {
        float z = std::min(zStart + static_cast<float>(i) * cfg_.roadSegment, zEnd);
        const float x = cfg_.curveAmp * std::sin(cfg_.curveFreq * z);
        constexpr float roadHeightOffset = 0.011f; // restored safe offset
        roadCenterline.emplace_back(x, roadHeightOffset, z);
    }

    if (roadGen_) {
        roadGen_->generateRoad(*chunk, roadCenterline, cfg_.roadWidth, cfg_.curbWidth, cfg_.curbHeight, cfg_.sidewalkWidth);
    }

    // Build invisible centerline colliders (thin boxes) per segment
    if (physics_ && !roadCenterline.empty()) {
        std::vector<btRigidBody*> bodies;
        for (size_t i = 0; i + 1 < roadCenterline.size(); ++i) {
            const Vector3& p0 = roadCenterline[i];
            const Vector3& p1 = roadCenterline[i + 1];
            const float len = (p1 - p0).length();
            if (len < 0.01f) continue;
            const Vector3 mid = (p0 + p1) * 0.5f;

            // Box half-extents: narrow in X (line width), thin in Y, long in Z along segment length
            const float halfWidth = 0.15f; // ~30 cm wide line
            const float halfHeight = 0.05f;
            const float halfLen = len * 0.5f;
            auto* shape = new btBoxShape(btVector3(halfWidth, halfHeight, halfLen));

            btTransform tr; tr.setIdentity();
            tr.setOrigin(btVector3(mid.x, mid.y, mid.z));

            // Align shape with segment direction by setting rotation so Z aligns segment
            Vector3 dir = (p1 - p0);
            dir.normalize();
            const btVector3 zAxis(dir.x, dir.y, dir.z);
            const btVector3 up(0,1,0);
            btVector3 xAxis = up.cross(zAxis); if (xAxis.length2() < 1e-6) xAxis = btVector3(1,0,0);
            btVector3 yAxis = zAxis.cross(xAxis);
            btMatrix3x3 basis(xAxis.x(), yAxis.x(), zAxis.x(),
                              xAxis.y(), yAxis.y(), zAxis.y(),
                              xAxis.z(), yAxis.z(), zAxis.z());
            tr.setBasis(basis);

            auto* motion = new btDefaultMotionState(tr);
            btRigidBody::btRigidBodyConstructionInfo info(0.0f, motion, shape);
            auto* body = new btRigidBody(info);
            body->setCollisionFlags(body->getCollisionFlags() | btCollisionObject::CF_NO_CONTACT_RESPONSE);
            body->setUserIndex(42);
            if (physics_) physics_->addSensorBody(body);
            bodies.push_back(body);
        }
        lineColliders_[idx] = std::move(bodies);
    }

    if (propPlacer_) {
        propPlacer_->placeBuildings(*chunk, cfg_, rng_, zStart, zEnd, worldHalfWidth);
        propPlacer_->placeTrees(*chunk, cfg_, rng_, zStart, zEnd, worldHalfWidth);
        propPlacer_->placeGrassStrands(*chunk, cfg_, rng_, zStart, zEnd, worldHalfWidth);
    }

    return chunk;
}
