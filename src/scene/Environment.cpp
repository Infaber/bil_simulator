#include "scene/Environment.hpp"
#include <random>
#include <vector>
#include <algorithm>
#include <cmath>

using namespace threepp;

namespace {
    // Helper to make a plane mesh with a given color
    inline std::shared_ptr<Mesh> makePlane(float w, float h, const Color& color) {
        auto mat = MeshPhongMaterial::create();
        mat->color = color;
        mat->shininess = 10;
        auto mesh = Mesh::create(PlaneGeometry::create(w, h), mat);
        mesh->rotation.x = -math::PI / 2; // lay flat
        return mesh;
    }

    // Build a single ribbon mesh (road strip) from a center polyline
    inline std::shared_ptr<Mesh> makeRoadRibbon(const std::vector<Vector3>& centers, float width, const Color& asphalt) {
        if (centers.size() < 2) return nullptr;
        const float half = width * 0.5f;
        std::vector<float> positions;
        std::vector<float> normals;
        std::vector<float> uvs;
        positions.reserve((centers.size() - 1) * 6 * 3);
        normals.reserve((centers.size() - 1) * 6 * 3);
        uvs.reserve((centers.size() - 1) * 6 * 2);

        auto perp2D = [](const Vector3& t) {
            // tangent t in XZ -> perpendicular in XZ
            Vector3 p(-t.z, 0, t.x);
            p.normalize();
            return p;
        };

        // Precompute unit tangents per point
        std::vector<Vector3> tangents(centers.size());
        for (size_t i = 0; i < centers.size(); ++i) {
            Vector3 t;
            if (i == 0) t = centers[1] - centers[0];
            else if (i == centers.size() - 1) t = centers[i] - centers[i - 1];
            else t = centers[i + 1] - centers[i - 1];
            t.y = 0; // constrain to XZ plane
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

            // left/right at segment ends
            const Vector3 L0 = c0 + p0;
            const Vector3 R0 = c0 - p0;
            const Vector3 L1 = c1 + p1;
            const Vector3 R1 = c1 - p1;

            const float segLen = (c1 - c0).length();
            const float v0 = vCoord;
            const float v1 = vCoord + segLen;

            auto pushTriUV = [&](const Vector3& a, const Vector3& b, const Vector3& c,
                                  float ua, float va, float ub, float vb, float uc, float vc) {
                positions.insert(positions.end(), {a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z});
                normals.insert(normals.end(), {0, 1, 0, 0, 1, 0, 0, 1, 0});
                uvs.insert(uvs.end(), {ua, va, ub, vb, uc, vc});
            };

            // CCW as seen from +Y: (L0,L1,R1) and (L0,R1,R0)
            pushTriUV(L0, L1, R1, 0.f, v0, 0.f, v1, 1.f, v1);
            pushTriUV(L0, R1, R0, 0.f, v0, 1.f, v1, 1.f, v0);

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

    // Random helpers
    struct RNG {
        std::mt19937 gen;
        explicit RNG(unsigned int seed) {
            if (seed == 0u) {
                std::random_device rd;
                gen.seed(rd());
            } else {
                gen.seed(seed);
            }
        }
        float frand(float a, float b) {
            std::uniform_real_distribution<float> dist(a, b);
            return dist(gen);
        }
        int irand(int a, int b) {
            std::uniform_int_distribution<int> dist(a, b);
            return dist(gen);
        }
    };

    // Dispose all mesh GPU resources under given object
    inline void disposeMeshesRecursive(Object3D& root) {
        root.traverseType<Mesh>([](Mesh& m) {
            if (auto g = m.geometry()) { g->dispose(); }
            if (auto mat = m.material()) { mat->dispose(); }
        });
    }

    // Remove previously generated environment group from scene
    inline void removeExistingEnvironment(Scene& scene) {
        if (auto obj = scene.getObjectByName("ENVIRONMENT_ROOT")) {
            disposeMeshesRecursive(*obj);
            obj->removeFromParent();
        }
    }
}

void applyEnvironment(Scene& scene) {
    applyEnvironment(scene, EnvironmentConfig{});
}

void applyEnvironment(Scene& scene, const EnvironmentConfig& cfg) {
    // Remove old generated environment (and free GPU resources), then set background and add new one
    removeExistingEnvironment(scene);
    scene.background = Color::skyblue;
    auto env = createEnvironment(cfg);
    scene.add(env);
}

std::shared_ptr<Group> createEnvironment(const EnvironmentConfig& cfg) {
    auto root = Group::create();
    root->name = "ENVIRONMENT_ROOT";

    const float S = std::max(50.f, cfg.groundSize);

    // Ground plane
    auto groundMat = MeshPhongMaterial::create();
    groundMat->color = Color(0.15f, 0.5f, 0.15f); // grass-like
    auto ground = Mesh::create(PlaneGeometry::create(S, S), groundMat);
    ground->rotation.x = -math::PI / 2;
    ground->receiveShadow = true;
    root->add(ground);

    // Prepare grid positions for roads
    const int N = std::max(1, cfg.gridCount);
    const float margin = std::clamp(cfg.margin, 0.f, S * 0.45f);
    const float inner = S - 2 * margin; // usable span for roads
    const float step = (N <= 1) ? 0.f : inner / float(N - 1);

    std::vector<float> xs, zs;
    xs.reserve(N); zs.reserve(N);
    for (int i = 0; i < N; ++i) {
        const float offset = (N <= 1) ? 0.f : (-inner * 0.5f + step * static_cast<float>(i));
        xs.push_back(offset);
        zs.push_back(offset);
    }

    const float roadW = std::clamp(cfg.roadWidth, 4.f, 40.f);
    const float y = 0.01f; // lift roads slightly to avoid z-fighting
    const Color asphalt(0.16f, 0.16f, 0.16f);

    // --- Roads ---
    if (cfg.curved) {
        RNG rng(cfg.seed);
        // Random per-road parameters for natural variation
        std::vector<float> ampH(N), freqH(N), phaseH(N);
        std::vector<float> ampV(N), freqV(N), phaseV(N);
        for (int i = 0; i < N; ++i) {
            ampH[i]   = cfg.curveAmp  * rng.frand(0.6f, 1.2f);
            freqH[i]  = cfg.curveFreq * rng.frand(0.7f, 1.4f);
            phaseH[i] = rng.frand(0.f, 6.28318f);
            ampV[i]   = cfg.curveAmp  * rng.frand(0.6f, 1.2f);
            freqV[i]  = cfg.curveFreq * rng.frand(0.7f, 1.4f);
            phaseV[i] = rng.frand(0.f, 6.28318f);
        }

        const float len = inner;
        const float xStart = -len * 0.5f;
        const float xEnd   =  len * 0.5f;
        const float seg    = std::clamp(cfg.roadSegment, 2.f, 16.f);

        // Horizontal meandering roads: z = z0 + A*sin(f*x + p)
        for (int i = 0; i < N; ++i) {
            std::vector<Vector3> centers;
            centers.reserve(static_cast<size_t>(std::ceil((xEnd - xStart) / seg)) + 1);
            for (float x = xStart; x <= xEnd; x += seg) {
                float z = zs[i] + ampH[i] * std::sin(freqH[i] * x + phaseH[i]);
                centers.emplace_back(x, y, z);
            }
            centers.back().x = xEnd; // ensure exact end
            auto road = makeRoadRibbon(centers, roadW, asphalt);
            if (road) root->add(road);
        }

        // Vertical meandering roads: x = x0 + A*sin(f*z + p)
        for (int j = 0; j < N; ++j) {
            std::vector<Vector3> centers;
            centers.reserve(static_cast<size_t>(std::ceil((xEnd - xStart) / seg)) + 1);
            for (float z = xStart; z <= xEnd; z += seg) {
                float x = xs[j] + ampV[j] * std::sin(freqV[j] * z + phaseV[j]);
                centers.emplace_back(x, y, z);
            }
            centers.back().z = xEnd; // ensure exact end
            auto road = makeRoadRibbon(centers, roadW, asphalt);
            if (road) root->add(road);
        }

        // Round intersection patches to blend crossings
        const float radius = roadW * 0.75f;
        for (int i = 0; i < N; ++i) {
            for (int j = 0; j < N; ++j) {
                float xBase = xs[j];
                float zBase = zs[i];
                float zH = zBase + ampH[i] * std::sin(freqH[i] * xBase + phaseH[i]);
                float xV = xBase + ampV[j] * std::sin(freqV[j] * zBase + phaseV[j]);
                auto circle = Mesh::create(CircleGeometry::create(radius, 20), MeshPhongMaterial::create({{"color", asphalt}}));
                circle->rotation.x = -math::PI / 2;
                circle->position.set(xV, y + 0.0006f, zH);
                circle->receiveShadow = true;
                root->add(circle);
            }
        }

    } else {
        // Straight roads fallback
        for (float z : zs) {
            auto road = makePlane(inner, roadW, asphalt);
            road->position.set(0, y, z);
            road->receiveShadow = true;
            root->add(road);
        }
        for (float x : xs) {
            auto road = makePlane(roadW, inner, asphalt);
            road->position.set(x, y, 0);
            road->receiveShadow = true;
            root->add(road);
        }
        if (cfg.addMarkings) {
            const float dash = std::max(0.5f, cfg.stripeLength);
            const float gap  = std::max(0.5f, cfg.stripeGap);
            const float sw   = std::clamp(cfg.stripeWidth, 0.1f, 2.0f);
            const float halfW = roadW * 0.5f;
            const float start = -inner * 0.5f;
            const float span  = inner - dash; // last dash center must fit
            const int count   = std::max(0, static_cast<int>(std::floor(span / (dash + gap))) + 1);
            auto addStripe = [&](float x, float z, float w, float h, const Color& color) {
                auto stripe = makePlane(w, h, color);
                stripe->position.set(x, y + 0.001f, z);
                root->add(stripe);
            };
            for (float z : zs) {
                for (int n = 0; n < count; ++n) {
                    const float x = start + static_cast<float>(n) * (dash + gap) + 0.5f * dash;
                    addStripe(x, z, dash, sw, Color(1.0f, 0.9f, 0.25f));
                }
                addStripe(0, z + halfW - sw * 0.5f, inner, sw, Color::white);
                addStripe(0, z - halfW + sw * 0.5f, inner, sw, Color::white);
            }
            for (float x : xs) {
                for (int n = 0; n < count; ++n) {
                    const float z = start + static_cast<float>(n) * (dash + gap) + 0.5f * dash;
                    addStripe(x, z, sw, dash, Color(1.0f, 0.9f, 0.25f));
                }
                addStripe(x + halfW - sw * 0.5f, 0, sw, inner, Color::white);
                addStripe(x - halfW + sw * 0.5f, 0, sw, inner, Color::white);
            }
        }
    }

    // Buildings
    if (cfg.addBuildings && N >= 2) {
        RNG rng(cfg.seed);
        std::vector<Color> palette = {
            Color(0.8f, 0.2f, 0.2f),
            Color(0.2f, 0.6f, 0.9f),
            Color(0.9f, 0.75f, 0.2f),
            Color(0.6f, 0.6f, 0.6f),
            Color(0.5f, 0.8f, 0.5f),
            Color(0.85f, 0.5f, 0.3f)
        };
        std::vector<float> xCenters, zCenters;
        for (int i = 0; i < N - 1; ++i) {
            xCenters.push_back((xs[i] + xs[i + 1]) * 0.5f);
            zCenters.push_back((zs[i] + zs[i + 1]) * 0.5f);
        }
        float cellSpanX;
        if (N <= 1) cellSpanX = inner; else cellSpanX = step;
        const float cellSpanZ = cellSpanX;
        const float safety = std::max(roadW, 6.f);
        const int minB = std::max(0, cfg.minBuildingsPerCell);
        const int maxB = std::max(minB, cfg.maxBuildingsPerCell);
        for (float cz : zCenters) {
            for (float cx : xCenters) {
                const int countB = (maxB == minB) ? minB : rng.irand(minB, maxB);
                for (int k = 0; k < countB; ++k) {
                    const float w = rng.frand(cfg.minW, cfg.maxW);
                    const float d = rng.frand(cfg.minD, cfg.maxD);
                    const float h = rng.frand(cfg.minH, cfg.maxH);
                    const float ox = rng.frand(-cellSpanX * 0.5f + safety, cellSpanX * 0.5f - safety);
                    const float oz = rng.frand(-cellSpanZ * 0.5f + safety, cellSpanZ * 0.5f - safety);
                    auto mat = MeshPhongMaterial::create();
                    mat->color = palette[static_cast<size_t>(rng.irand(0, static_cast<int>(palette.size()) - 1))];
                    mat->shininess = 20;
                    auto geo = BoxGeometry::create(w, h, d);
                    auto mesh = Mesh::create(geo, mat);
                    mesh->position.set(cx + ox, h * 0.5f, cz + oz);
                    mesh->castShadow = true;
                    mesh->receiveShadow = true;
                    root->add(mesh);
                }
            }
        }
    }

    // Trees
    if (cfg.addTrees) {
        RNG rng(cfg.seed == 0u ? 1234567u : cfg.seed + 1337u);
        const float half = S * 0.5f;
        const float halfRoad = roadW * 0.5f;
        const float clearance = std::max(0.f, cfg.treeClearance);
        auto tooCloseToRoad = [&](float x, float z) {
            for (float xi : xs) if (std::abs(x - xi) < (halfRoad + clearance)) return true;
            for (float zi : zs) if (std::abs(z - zi) < (halfRoad + clearance)) return true;
            return false;
        };
        const int tries = std::max(cfg.treeCount * 4, cfg.treeCount);
        int placed = 0;
        for (int t = 0; t < tries && placed < cfg.treeCount; ++t) {
            const float x = rng.frand(-half, half);
            const float z = rng.frand(-half, half);
            if (std::abs(x) > inner * 0.5f + margin || std::abs(z) > inner * 0.5f + margin) continue;
            if (tooCloseToRoad(x, z)) continue;
            const float totalH = rng.frand(cfg.treeMinH, cfg.treeMaxH);
            const float trunkH = totalH * rng.frand(0.5f, 0.65f);
            const float trunkR = std::max(0.1f, totalH * 0.06f);
            const float crownR = rng.frand(cfg.crownMin, cfg.crownMax);
            auto trunkMat = MeshPhongMaterial::create(); trunkMat->color = Color(0.4f, 0.25f, 0.1f);
            auto leafMat  = MeshPhongMaterial::create(); leafMat->color  = Color(0.1f, 0.5f, 0.15f);
            auto trunkGeo = CylinderGeometry::create(trunkR * 0.7f, trunkR, trunkH, 8);
            auto crownGeo = SphereGeometry::create(crownR, 12, 10);
            auto trunk = Mesh::create(trunkGeo, trunkMat);
            trunk->position.set(x, trunkH * 0.5f, z);
            trunk->receiveShadow = true;
            auto crown = Mesh::create(crownGeo, leafMat);
            crown->position.set(x, trunkH + crownR * 0.9f, z);
            crown->castShadow = true;
            root->add(trunk);
            root->add(crown);
            ++placed;
        }
    }

    return root;
}
