#include "scene/TerrainStreamer.hpp"
#include <random>
#include <cmath>
#include <vector>
#include <algorithm>
#include <string>

using namespace threepp;

namespace {
    std::shared_ptr<Mesh> makeRoadRibbon(const std::vector<Vector3>& centers, float width, const Color& asphalt) {
        if (centers.size() < 2) return nullptr;
        const float half = width * 0.5f;
        std::vector<float> positions, normals, uvs;

        auto perp2D = [](const Vector3& t) {
            Vector3 p(-t.z, 0, t.x);
            p.normalize();
            return p;
        };

        // Compute tangents for each point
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

        float vCoord = 0.f;
        for (size_t i = 0; i + 1 < centers.size(); ++i) {
            const Vector3& c0 = centers[i];
            const Vector3& c1 = centers[i + 1];
            const Vector3 p0 = perp2D(tangents[i]) * half;
            const Vector3 p1 = perp2D(tangents[i + 1]) * half;

            const Vector3 L0 = c0 + p0;
            const Vector3 R0 = c0 - p0;
            const Vector3 L1 = c1 + p1;
            const Vector3 R1 = c1 - p1;

            const float segLen = (c1 - c0).length();
            const float v0 = vCoord;
            const float v1 = vCoord + segLen;

            auto pushTri = [&](const Vector3& a, const Vector3& b, const Vector3& c,
                               float ua, float va, float ub, float vb, float uc, float vc) {
                positions.insert(positions.end(), {a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z});
                normals.insert(normals.end(), {0, 1, 0, 0, 1, 0, 0, 1, 0});
                uvs.insert(uvs.end(), {ua, va, ub, vb, uc, vc});
            };

            pushTri(L0, L1, R1, 0.f, v0, 0.f, v1, 1.f, v1);
            pushTri(L0, R1, R0, 0.f, v0, 1.f, v1, 1.f, v0);
            vCoord = v1;
        }

        auto geom = std::make_shared<BufferGeometry>();
        geom->setAttribute("position", FloatBufferAttribute::create(positions, 3));
        geom->setAttribute("normal", FloatBufferAttribute::create(normals, 3));
        geom->setAttribute("uv", FloatBufferAttribute::create(uvs, 2));

        auto mat = MeshPhongMaterial::create();
        mat->color = Color(0.16f, 0.16f, 0.16f);
        mat->shininess = 10;

        auto mesh = Mesh::create(geom, mat);
        mesh->receiveShadow = true;
        return mesh;
    }
}

TerrainStreamer::TerrainStreamer(Scene& scene, EnvironmentConfig cfg)
    : cfg_(cfg), scene_(&scene), rng_(std::random_device{}()) {
    root_ = Group::create();
    root_->name = "WORLD_STREAM";
    scene_->add(root_);

    // Derive chunk length from desired road segment length for nice tessellation
    chunkLength_ = std::max(40.f, cfg_.roadSegment * 10.f);
}

void TerrainStreamer::disposeRecursive(Object3D& root) {
    root.traverseType<Mesh>([](Mesh& m) {
        if (auto g = m.geometry()) g->dispose();
        if (auto mat = m.material()) mat->dispose();
    });
}

void TerrainStreamer::ensureChunk(int idx) {
    if (chunks_.count(idx)) return;
    auto ch = buildChunk(idx);
    chunks_[idx] = ch;
    root_->add(ch);
}

void TerrainStreamer::gcAround(int centerIdx) {
    // Ensure required window
    for (int i = centerIdx - keepBack_; i <= centerIdx + keepAhead_; ++i) {
        ensureChunk(i);
    }
    // Remove anything outside the window
    std::vector<int> toRemove;
    for (auto& [idx, grp] : chunks_) {
        if (idx < centerIdx - keepBack_ || idx > centerIdx + keepAhead_) {
            toRemove.push_back(idx);
        }
    }
    for (int idx : toRemove) {
        auto it = chunks_.find(idx);
        if (it != chunks_.end()) {
            disposeRecursive(*it->second);
            it->second->removeFromParent();
            chunks_.erase(it);
        }
    }
}

void TerrainStreamer::update(const Vector3& playerPos) {
    int centerIdx = static_cast<int>(std::floor(playerPos.z / chunkLength_));
    if (centerIdx != lastCenterIdx_) {
        gcAround(centerIdx);
        lastCenterIdx_ = centerIdx;
    }
}

std::shared_ptr<Group> TerrainStreamer::buildChunk(int idx) {
    auto grp = Group::create();
    grp->name = "CHUNK_" + std::to_string(idx);

    const float S = cfg_.groundSize; // total width of world in X
    const float halfS = S * 0.5f;

    const float z0 = static_cast<float>(idx) * chunkLength_;
    const float z1 = z0 + chunkLength_;

    // Ground tile for this chunk
    {
        auto gmat = MeshPhongMaterial::create();
        gmat->color = Color(0.15f, 0.5f, 0.15f);
        auto ground = Mesh::create(PlaneGeometry::create(S, chunkLength_), gmat);
        ground->rotation.x = -math::PI / 2;
        ground->position.z = z0 + chunkLength_ * 0.5f;
        ground->receiveShadow = true;
        grp->add(ground);
    }

    // Road centers across this chunk
    std::vector<Vector3> centers;
    int numSeg = static_cast<int>(std::ceil((z1 - z0) / cfg_.roadSegment));
    for (int i = 0; i <= numSeg; ++i) {
        float z = z0 + static_cast<float>(i) * cfg_.roadSegment;
        if (z > z1) z = z1;
        float x = cfg_.curveAmp * std::sin(cfg_.curveFreq * z);
        centers.emplace_back(x, 0.01f, z);
    }

    auto road = makeRoadRibbon(centers, cfg_.roadWidth, Color(0.16f, 0.16f, 0.16f));
    if (road) grp->add(road);

    // Random helpers
    auto frand = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng_); };
    auto irand = [&](int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng_); };

    // Buildings per chunk
    if (cfg_.addBuildings) {
        std::vector<Color> colors = {
            Color(0.8f, 0.2f, 0.2f),
            Color(0.2f, 0.6f, 0.9f),
            Color(0.9f, 0.75f, 0.2f),
            Color(0.6f, 0.6f, 0.6f)
        };
        int count = irand(cfg_.minBuildingsPerCell, cfg_.maxBuildingsPerCell) * 4; // small multiplier for density
        for (int i = 0; i < count; ++i) {
            float w = frand(8.f, 16.f);
            float d = frand(8.f, 16.f);
            float h = frand(10.f, 30.f);
            float side = (i % 2 == 0) ? 1.f : -1.f;
            float xOffset = side * (cfg_.roadWidth * 0.5f + frand(10.f, 40.f));
            float zPos = frand(z0 + 4.f, z1 - 4.f);
            float xRoad = cfg_.curveAmp * std::sin(cfg_.curveFreq * zPos);

            auto mat = MeshPhongMaterial::create();
            mat->color = colors[i % colors.size()];
            mat->shininess = 20;

            auto mesh = Mesh::create(BoxGeometry::create(w, h, d), mat);
            mesh->position.set(std::clamp(xRoad + xOffset, -halfS + w * 0.5f, halfS - w * 0.5f), h * 0.5f, zPos);
            mesh->castShadow = true;
            mesh->receiveShadow = true;
            grp->add(mesh);
        }
    }

    // Trees per chunk using density derived from cfg_.treeCount per SxS area
    if (cfg_.addTrees && cfg_.groundSize > 1.f) {
        float density = static_cast<float>(cfg_.treeCount) / (cfg_.groundSize * cfg_.groundSize); // trees per unit^2
        int treesPerChunk = std::max(4, static_cast<int>(std::round(density * (S * chunkLength_))));
        float clearance = cfg_.roadWidth * 0.5f + 8.f;
        int tries = 0;
        int placed = 0;
        while (placed < treesPerChunk && tries < treesPerChunk * 10) {
            ++tries;
            float x = frand(-halfS, halfS);
            float z = frand(z0, z1);
            float xRoad = cfg_.curveAmp * std::sin(cfg_.curveFreq * z);
            if (std::abs(x - xRoad) < clearance) continue;

            float totalH = frand(4.f, 8.f);
            float trunkH = totalH * 0.6f;
            float trunkR = totalH * 0.06f;
            float crownR = frand(2.f, 4.f);

            auto trunkMat = MeshPhongMaterial::create();
            trunkMat->color = Color(0.4f, 0.25f, 0.1f);
            auto trunk = Mesh::create(CylinderGeometry::create(trunkR * 0.7f, trunkR, trunkH, 8), trunkMat);
            trunk->position.set(x, trunkH * 0.5f, z);
            trunk->receiveShadow = true;
            grp->add(trunk);

            auto leafMat = MeshPhongMaterial::create();
            leafMat->color = Color(0.1f, 0.5f, 0.15f);
            auto crown = Mesh::create(SphereGeometry::create(crownR, 12, 10), leafMat);
            crown->position.set(x, trunkH + crownR * 0.9f, z);
            crown->castShadow = true;
            grp->add(crown);

            ++placed;
        }
    }

    return grp;
}
