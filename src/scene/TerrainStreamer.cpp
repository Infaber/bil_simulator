#include "scene/TerrainStreamer.hpp"
#include <random>
#include <cmath>
#include <vector>
#include <algorithm>
#include <string>

using namespace threepp;

// Implementation overview
// -----------------------
// This file implements a simple chunk-based streaming system:
// - Chunks are axis-aligned bands along Z with fixed length (chunkLength_)
// - Each chunk contains: a ground tile, one curved road ribbon, some buildings, and some trees
// - update() keeps a small window of chunks alive around the player's Z position
// - Content is rebuilt per chunk index when needed and disposed when out of range

namespace {
    // Helper: Build a road mesh ribbon from a list of centerline points.
    // We compute a 2D left/right offset using the local tangent per point,
    // then tessellate the strip as a series of quads (two triangles).
    std::shared_ptr<Mesh> makeRoadRibbon(const std::vector<Vector3>& centers, float width, const std::shared_ptr<MeshPhongMaterial>& matShared) {
        if (centers.size() < 2) return nullptr;
        const float half = width * 0.5f;
        std::vector<float> positions, normals, uvs;

        // 2D perpendicular to a unit tangent (x,z plane)
        auto perp2D = [](const Vector3& t) {
            Vector3 p(-t.z, 0, t.x);
            p.normalize();
            return p;
        };

        // Compute smoothed tangents using neighbors to stabilize normals
        std::vector<Vector3> tangents(centers.size());
        for (size_t i = 0; i < centers.size(); ++i) {
            Vector3 t;
            if (i == 0)
                t = centers[1] - centers[0];
            else if (i == centers.size() - 1)
                t = centers[i] - centers[i - 1];
            else
                t = centers[i + 1] - centers[i - 1];
            t.y = 0;
            if (t.length() < 1e-5f) t.set(1, 0, 0);
            t.normalize();
            tangents[i] = t;
        }

        // Tessellate strip as triangles; advance v texture coordinate by segment length
        float vCoord = 0.f;
        for (size_t i = 0; i + 1 < centers.size(); ++i) {
            const Vector3& c0 = centers[i];
            const Vector3& c1 = centers[i + 1];
            const Vector3 p0 = perp2D(tangents[i]) * half;
            const Vector3 p1 = perp2D(tangents[i + 1]) * half;

            const Vector3 L0 = c0 + p0; // left edge at segment start
            const Vector3 R0 = c0 - p0; // right edge at segment start
            const Vector3 L1 = c1 + p1; // left edge at segment end
            const Vector3 R1 = c1 - p1; // right edge at segment end

            const float segLen = (c1 - c0).length();
            const float v0 = vCoord;
            const float v1 = vCoord + segLen;

            auto pushTri = [&](const Vector3& a, const Vector3& b, const Vector3& c,
                               float ua, float va, float ub, float vb, float uc, float vc) {
                positions.insert(positions.end(), {a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z});
                normals.insert(normals.end(), {0, 1, 0, 0, 1, 0, 0, 1, 0});
                uvs.insert(uvs.end(), {ua, va, ub, vb, uc, vc});
            };

            // Two triangles per quad
            pushTri(L0, L1, R1, 0.f, v0, 0.f, v1, 1.f, v1);
            pushTri(L0, R1, R0, 0.f, v0, 1.f, v1, 1.f, v0);
            vCoord = v1;
        }

        auto geom = std::make_shared<BufferGeometry>();
        geom->setAttribute("position", FloatBufferAttribute::create(positions, 3));
        geom->setAttribute("normal", FloatBufferAttribute::create(normals, 3));
        geom->setAttribute("uv", FloatBufferAttribute::create(uvs, 2));

        std::shared_ptr<MeshPhongMaterial> mat = matShared ? matShared : MeshPhongMaterial::create();
        if (!matShared) {
            mat->color = Color(0.16f, 0.16f, 0.16f);
            mat->shininess = 10;
        }

        auto mesh = Mesh::create(geom, mat);
        mesh->receiveShadow = true;
        return mesh;
    }
}

// Constructor: create a root node and compute a chunk size from config
TerrainStreamer::TerrainStreamer(Scene& scene, EnvironmentConfig cfg)
    : cfg_(cfg), scene_(&scene), rng_(std::random_device{}()) {
    root_ = Group::create();
    root_->name = "WORLD_STREAM"; // all streamed content lives under this group
    scene_->add(root_);

    // Derive chunk length from desired road segment length for nice tessellation
    chunkLength_ = std::max(40.f, cfg_.roadSegment * 10.f);

    initSharedResources();
}

void TerrainStreamer::initSharedResources() {
    // Shared geometries
    boxGeom_ = BoxGeometry::create(1.f, 1.f, 1.f);
    cylinderGeom_ = CylinderGeometry::create(0.7f, 1.f, 1.f, 8); // slight taper, unit height
    sphereGeom_ = SphereGeometry::create(1.f, 12, 10);

    // Shared materials
    groundMat_ = MeshPhongMaterial::create();
    groundMat_->color = Color(0.15f, 0.5f, 0.15f);

    roadMat_ = MeshPhongMaterial::create();
    roadMat_->color = Color(0.16f, 0.16f, 0.16f);
    roadMat_->shininess = 10;

    trunkMat_ = MeshPhongMaterial::create();
    trunkMat_->color = Color(0.4f, 0.25f, 0.1f);

    leafMat_ = MeshPhongMaterial::create();
    leafMat_->color = Color(0.1f, 0.5f, 0.15f);

    // Building materials palette
    std::vector<Color> colors = {
        Color(0.8f, 0.2f, 0.2f),
        Color(0.2f, 0.6f, 0.9f),
        Color(0.9f, 0.75f, 0.2f),
        Color(0.6f, 0.6f, 0.6f)
    };
    buildingMats_.clear();
    for (const auto& c : colors) {
        auto m = MeshPhongMaterial::create();
        m->color = c;
        m->shininess = 20;
        buildingMats_.push_back(m);
    }
}

// Dispose helper: release GPU buffers and materials for meshes in a subtree (skip shared)
void TerrainStreamer::disposeRecursive(Object3D& root) {
    auto isSharedGeom = [&](const std::shared_ptr<BufferGeometry>& g) {
        return g && (g.get() == boxGeom_.get() || g.get() == cylinderGeom_.get() || g.get() == sphereGeom_.get());
    };
    auto isSharedMat = [&](const std::shared_ptr<Material>& m) {
        if (!m) return false;
        if (m.get() == groundMat_.get() || m.get() == roadMat_.get() || m.get() == trunkMat_.get() || m.get() == leafMat_.get()) return true;
        for (auto& bm : buildingMats_) if (m.get() == bm.get()) return true;
        return false;
    };

    root.traverseType<Mesh>([&](Mesh& m) {
        if (auto g = m.geometry()) {
            if (!isSharedGeom(g)) g->dispose();
        }
        if (auto mat = m.material()) {
            if (!isSharedMat(mat)) mat->dispose();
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

// Maintain a sliding window of chunks around centerIdx and remove others
void TerrainStreamer::gcAround(int centerIdx) {
    // Ensure required window exists (enqueue close-first)
    for (int i = centerIdx - keepBack_; i <= centerIdx + keepAhead_; ++i) {
        if (!chunks_.count(i)) enqueueChunk(i);
    }
    // Collect chunks outside the window
    std::vector<int> toRemove;
    for (auto& [idx, grp] : chunks_) {
        if (idx < centerIdx - keepBack_ || idx > centerIdx + keepAhead_) {
            toRemove.push_back(idx);
        }
    }
    // Dispose and detach out-of-range chunks
    for (int idx : toRemove) {
        auto it = chunks_.find(idx);
        if (it != chunks_.end()) {
            disposeRecursive(*it->second);
            it->second->removeFromParent();
            chunks_.erase(it);
        }
        // Also remove from queue if present
        if (queued_.erase(idx)) {
            buildQueue_.erase(std::remove(buildQueue_.begin(), buildQueue_.end(), idx), buildQueue_.end());
        }
    }
}

// Public entry point: call once per frame with the player's position
void TerrainStreamer::update(const Vector3& playerPos) {
    // Map player Z to a center chunk index
    int centerIdx = static_cast<int>(std::floor(playerPos.z / chunkLength_));
    if (centerIdx != lastCenterIdx_) {
        gcAround(centerIdx);
        lastCenterIdx_ = centerIdx;
    }

    // Spend build budget constructing queued chunks
    int budget = buildBudgetPerUpdate_;
    while (budget-- > 0 && !buildQueue_.empty()) {
        int idx = buildQueue_.front();
        buildQueue_.erase(buildQueue_.begin());
        queued_.erase(idx);
        if (chunks_.count(idx)) continue;
        auto ch = buildChunk(idx);
        chunks_[idx] = ch;
        root_->add(ch);
    }
}

// Build a single chunk: ground tile, road ribbon, buildings, and trees
std::shared_ptr<Group> TerrainStreamer::buildChunk(int idx) {
    auto grp = Group::create();
    grp->name = "CHUNK_" + std::to_string(idx);

    const float S = cfg_.groundSize; // total width of world in X
    const float halfS = S * 0.5f;

    // Chunk Z range [z0, z1]
    const float z0 = static_cast<float>(idx) * chunkLength_;
    const float z1 = z0 + chunkLength_;

    // Use a deterministic RNG per chunk to keep results stable across runs and build order
    std::mt19937 rng(static_cast<uint32_t>(idx) ^ 0x9E3779B9u);
    auto frand = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    auto irand = [&](int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); };

    // Ground tile: one plane per chunk so they can be culled/removed independently
    {
        auto ground = Mesh::create(PlaneGeometry::create(S, chunkLength_), groundMat_);
        ground->rotation.x = -math::PI / 2;            // lay flat
        ground->position.z = z0 + chunkLength_ * 0.5f; // center tile in the chunk
        ground->receiveShadow = true;
        grp->add(ground);
    }

    // Road: sample centerline with sine-based x offset to create a smooth curve,
    // then build a ribbon mesh using the helper above.
    std::vector<Vector3> centers;
    int numSeg = static_cast<int>(std::ceil((z1 - z0) / cfg_.roadSegment));
    for (int i = 0; i <= numSeg; ++i) {
        float z = z0 + static_cast<float>(i) * cfg_.roadSegment;
        if (z > z1) z = z1;
        float x = cfg_.curveAmp * std::sin(cfg_.curveFreq * z);
        centers.emplace_back(x, 0.01f, z);
    }

    auto road = makeRoadRibbon(centers, cfg_.roadWidth, roadMat_);
    if (road) grp->add(road);

    // Buildings: simple colored boxes placed on either side of the road.
    if (cfg_.addBuildings) {
        int count = irand(cfg_.minBuildingsPerCell, cfg_.maxBuildingsPerCell) * 4; // small multiplier for density
        for (int i = 0; i < count; ++i) {
            float w = frand(8.f, 16.f);
            float d = frand(8.f, 16.f);
            float h = frand(10.f, 30.f);
            float side = (i % 2 == 0) ? 1.f : -1.f; // alternate sides of the road
            float xOffset = side * (cfg_.roadWidth * 0.5f + frand(10.f, 40.f));
            float zPos = frand(z0 + 4.f, z1 - 4.f);
            float xRoad = cfg_.curveAmp * std::sin(cfg_.curveFreq * zPos);

            auto& mat = buildingMats_[static_cast<size_t>(i) % buildingMats_.size()];
            auto mesh = Mesh::create(boxGeom_, mat);
            mesh->name = "OBST_BUILDING";
            mesh->scale.set(w, h, d);
            // Clamp to stay within ground width
            float xPos = std::clamp(xRoad + xOffset, -halfS + w * 0.5f, halfS - w * 0.5f);
            mesh->position.set(xPos, h * 0.5f, zPos);
            mesh->castShadow = true;
            mesh->receiveShadow = true;
            grp->add(mesh);
        }
    }

    // Trees: simple trunk + crown primitives placed with a small road clearance.
    if (cfg_.addTrees && cfg_.groundSize > 1.f) {
        // Derive trees-per-chunk from desired overall density (treeCount over SxS area)
        float density = static_cast<float>(cfg_.treeCount) / (cfg_.groundSize * cfg_.groundSize); // trees per unit^2
        int treesPerChunk = std::max(4, static_cast<int>(std::round(density * (S * chunkLength_))));
        float clearance = cfg_.roadWidth * 0.5f + 8.f; // keep some distance from road
        int tries = 0;
        int placed = 0;
        const int maxTries = treesPerChunk * 8; // limit sampling work a bit
        while (placed < treesPerChunk && tries < maxTries) {
            ++tries;
            float x = frand(-halfS, halfS);
            float z = frand(z0, z1);
            float xRoad = cfg_.curveAmp * std::sin(cfg_.curveFreq * z);
            if (std::abs(x - xRoad) < clearance) continue; // too close to road

            float totalH = frand(4.f, 8.f);
            float trunkH = totalH * 0.6f;
            float trunkR = totalH * 0.06f;
            float crownR = frand(2.f, 4.f);

            auto trunk = Mesh::create(cylinderGeom_, trunkMat_);
            trunk->name = "OBST_TREE_TRUNK";
            trunk->scale.set(trunkR, trunkH, trunkR);
            trunk->position.set(x, trunkH * 0.5f, z);
            trunk->receiveShadow = true;
            grp->add(trunk);

            auto crown = Mesh::create(sphereGeom_, leafMat_);
            crown->name = "OBST_TREE_CROWN";
            crown->scale.set(crownR, crownR, crownR);
            crown->position.set(x, trunkH + crownR * 0.9f, z);
            crown->castShadow = true;
            grp->add(crown);

            ++placed;
        }
    }

    return grp;
}
