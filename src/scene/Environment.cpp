#include "scene/Environment.hpp"
#include <random>
#include <vector>
#include <cmath>

using namespace threepp;

// Static environment generator
// ----------------------------
// Builds a simple, self-contained scene graph with:
// - A flat ground plane
// - A single curved road ribbon (sine-displaced centerline)
// - A few buildings placed along the road
// - Scattered trees avoiding the road with a small clearance
// This is mostly kept for legacy or quick demos. For runtime/streaming,
// see scene/TerrainStreamer.{hpp,cpp} which generates chunks on-the-fly.

namespace {
    // Build a curved road mesh from center points by offsetting to left/right
    // using a 2D perpendicular of the smoothed local tangent and tessellating
    // as a triangle strip (two triangles per segment).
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

            // Two triangles per quad
            pushTri(L0, L1, R1, 0.f, v0, 0.f, v1, 1.f, v1);
            pushTri(L0, R1, R0, 0.f, v0, 1.f, v1, 1.f, v0);
            vCoord = v1;
        }

        auto geom = std::make_shared<BufferGeometry>();
        geom->setAttribute("position", FloatBufferAttribute::create(positions, 3));
        geom->setAttribute("normal", FloatBufferAttribute::create(normals, 3));
        geom->setAttribute("uv", FloatBufferAttribute::create(uvs, 2));

        auto mat = MeshPhongMaterial::create();
        mat->color = asphalt;
        mat->shininess = 10;

        auto mesh = Mesh::create(geom, mat);
        mesh->receiveShadow = true;
        return mesh;
    }

    // Dispose mesh resources to avoid GPU memory leaks when replacing the env
    void disposeMeshesRecursive(Object3D& root) {
        root.traverseType<Mesh>([](Mesh& m) {
            if (auto g = m.geometry()) g->dispose();
            if (auto mat = m.material()) mat->dispose();
        });
    }

    // Remove any previously attached environment under a known name
    void removeExistingEnvironment(Scene& scene) {
        if (auto obj = scene.getObjectByName("ENVIRONMENT_ROOT")) {
            disposeMeshesRecursive(*obj);
            obj->removeFromParent();
        }
    }
}

// Default overload: create with default config and attach
void applyEnvironment(Scene& scene) {
    EnvironmentConfig cfg{};
    applyEnvironment(scene, cfg);
}

// Attach a freshly created environment Group to the scene
void applyEnvironment(Scene& scene, const EnvironmentConfig& cfg) {
    removeExistingEnvironment(scene);
    scene.background = Color::skyblue;
    auto env = createEnvironment(cfg);
    scene.add(env);
}

// Build a standalone environment Group using the provided config
std::shared_ptr<Group> createEnvironment(const EnvironmentConfig& cfg) {
    auto root = Group::create();
    root->name = "ENVIRONMENT_ROOT";

    std::mt19937 rng(std::random_device{}());
    auto frand = [&](float a, float b) {
        return std::uniform_real_distribution<float>(a, b)(rng);
    };

    const float S = cfg.groundSize;

    // Ground plane
    auto groundMat = MeshPhongMaterial::create();
    groundMat->color = Color(0.15f, 0.5f, 0.15f);
    auto ground = Mesh::create(PlaneGeometry::create(S, S), groundMat);
    ground->rotation.x = -math::PI / 2; // lay flat
    ground->receiveShadow = true;
    root->add(ground);

    // Single curved road down the center
    const float roadW = cfg.roadWidth;
    const float y = 0.01f; // small lift to avoid z-fighting
    const Color asphalt(0.16f, 0.16f, 0.16f);

    std::vector<Vector3> roadCenters;
    const float roadLength = S * 0.8f;
    const float startZ = -roadLength * 0.5f;
    const float endZ = roadLength * 0.5f;

    // Sample centerline at regular steps and build the ribbon
    int numSegments = static_cast<int>((endZ - startZ) / cfg.roadSegment) + 1;
    for (int i = 0; i < numSegments; ++i) {
        float z = startZ + static_cast<float>(i) * cfg.roadSegment;
        if (z > endZ) z = endZ;
        float x = cfg.curveAmp * std::sin(cfg.curveFreq * z);
        roadCenters.emplace_back(x, y, z);
    }

    auto road = makeRoadRibbon(roadCenters, roadW, asphalt);
    if (road) root->add(road);

    // Buildings along the sides
    if (cfg.addBuildings) {
        std::vector<Color> colors = {
            Color(0.8f, 0.2f, 0.2f),
            Color(0.2f, 0.6f, 0.9f),
            Color(0.9f, 0.75f, 0.2f),
            Color(0.6f, 0.6f, 0.6f)
        };

        int buildingCount = static_cast<int>(frand(static_cast<float>(cfg.minBuildingsPerCell),
                                                    static_cast<float>(cfg.maxBuildingsPerCell + 1)));
        for (int i = 0; i < buildingCount; ++i) {
            float w = frand(8.f, 16.f);
            float d = frand(8.f, 16.f);
            float h = frand(10.f, 30.f);

            // Place on left or right side of road
            float side = (i % 2 == 0) ? 1.f : -1.f;
            float xOffset = side * (roadW * 0.5f + frand(10.f, 40.f));
            float zPos = frand(-roadLength * 0.4f, roadLength * 0.4f);
            float xRoad = cfg.curveAmp * std::sin(cfg.curveFreq * zPos);

            auto mat = MeshPhongMaterial::create();
            mat->color = colors[i % colors.size()];
            mat->shininess = 20;

            auto mesh = Mesh::create(BoxGeometry::create(w, h, d), mat);
            mesh->position.set(xRoad + xOffset, h * 0.5f, zPos);
            mesh->castShadow = true;
            mesh->receiveShadow = true;
            root->add(mesh);
        }
    }

    // Trees scattered around but kept away from road by a small clearance
    if (cfg.addTrees) {
        const float half = S * 0.5f;
        const float clearance = roadW * 0.5f + 8.f;

        for (int t = 0; t < cfg.treeCount; ++t) {
            float x = frand(-half, half);
            float z = frand(-half, half);

            // Skip if too close to road centerline
            float xRoad = cfg.curveAmp * std::sin(cfg.curveFreq * z);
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
            root->add(trunk);

            auto leafMat = MeshPhongMaterial::create();
            leafMat->color = Color(0.1f, 0.5f, 0.15f);
            auto crown = Mesh::create(SphereGeometry::create(crownR, 12, 10), leafMat);
            crown->position.set(x, trunkH + crownR * 0.9f, z);
            crown->castShadow = true;
            root->add(crown);
        }
    }

    return root;
}
