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
}

void applyEnvironment(Scene& scene) {
    applyEnvironment(scene, EnvironmentConfig{});
}

void applyEnvironment(Scene& scene, const EnvironmentConfig& cfg) {
    // Background color
    scene.background = Color::skyblue;

    const float S = std::max(50.f, cfg.groundSize);

    // Ground plane
    auto groundMat = MeshPhongMaterial::create();
    groundMat->color = Color(0.15f, 0.5f, 0.15f); // grass-like
    auto ground = Mesh::create(PlaneGeometry::create(S, S), groundMat);
    ground->rotation.x = -math::PI / 2;
    ground->receiveShadow = true;
    scene.add(ground);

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

    // Create horizontal roads (extend along X)
    for (float z : zs) {
        auto road = makePlane(inner, roadW, asphalt);
        road->position.set(0, y, z);
        road->receiveShadow = true;
        scene.add(road);
    }

    // Create vertical roads (extend along Z)
    for (float x : xs) {
        auto road = makePlane(roadW, inner, asphalt);
        road->position.set(x, y, 0);
        road->receiveShadow = true;
        scene.add(road);
    }

    // Lane markings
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
            scene.add(stripe);
        };

        // Horizontal roads: dashed center (yellow), solid sides (white)
        for (float z : zs) {
            for (int n = 0; n < count; ++n) {
                const float x = start + static_cast<float>(n) * (dash + gap) + 0.5f * dash;
                addStripe(x, z, dash, sw, Color(1.0f, 0.9f, 0.25f));
            }
            addStripe(0, z + halfW - sw * 0.5f, inner, sw, Color::white);
            addStripe(0, z - halfW + sw * 0.5f, inner, sw, Color::white);
        }

        // Vertical roads: dashed center (yellow), solid sides (white)
        for (float x : xs) {
            for (int n = 0; n < count; ++n) {
                const float z = start + static_cast<float>(n) * (dash + gap) + 0.5f * dash;
                addStripe(x, z, sw, dash, Color(1.0f, 0.9f, 0.25f));
            }
            addStripe(x + halfW - sw * 0.5f, 0, sw, inner, Color::white);
            addStripe(x - halfW + sw * 0.5f, 0, sw, inner, Color::white);
        }
    }

    // Buildings
    if (cfg.addBuildings && N >= 2) {
        RNG rng(cfg.seed);

        // Build palette
        std::vector<Color> palette = {
            Color(0.8f, 0.2f, 0.2f), // red
            Color(0.2f, 0.6f, 0.9f), // blue
            Color(0.9f, 0.75f, 0.2f),// yellow
            Color(0.6f, 0.6f, 0.6f), // gray
            Color(0.5f, 0.8f, 0.5f), // greenish
            Color(0.85f, 0.5f, 0.3f) // orange
        };

        // Compute cell centers between roads
        std::vector<float> xCenters, zCenters;
        for (int i = 0; i < N - 1; ++i) {
            xCenters.push_back((xs[i] + xs[i + 1]) * 0.5f);
            zCenters.push_back((zs[i] + zs[i + 1]) * 0.5f);
        }

        float cellSpanX;
        if (N <= 1) cellSpanX = inner; else cellSpanX = step; // same spacing
        const float cellSpanZ = cellSpanX;
        const float safety = std::max(roadW, 6.f);

        // Clamp building count per cell to a sane range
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
                    scene.add(mesh);
                }
            }
        }
    }

    // Trees
    if (cfg.addTrees) {
        RNG rng(cfg.seed == 0u ? 1234567u : cfg.seed + 1337u); // different stream from buildings

        const float half = S * 0.5f;
        const float halfRoad = roadW * 0.5f;
        const float clearance = std::max(0.f, cfg.treeClearance);

        auto tooCloseToRoad = [&](float x, float z) {
            for (float xi : xs) {
                if (std::abs(x - xi) < (halfRoad + clearance)) return true;
            }
            for (float zi : zs) {
                if (std::abs(z - zi) < (halfRoad + clearance)) return true;
            }
            return false;
        };

        const int tries = std::max(cfg.treeCount * 4, cfg.treeCount); // allow rejections
        int placed = 0;
        for (int t = 0; t < tries && placed < cfg.treeCount; ++t) {
            const float x = rng.frand(-half, half);
            const float z = rng.frand(-half, half);
            if (std::abs(x) > inner * 0.5f + margin || std::abs(z) > inner * 0.5f + margin) continue; // outside ground
            if (tooCloseToRoad(x, z)) continue;

            // Random sizes
            const float totalH = rng.frand(cfg.treeMinH, cfg.treeMaxH);
            const float trunkH = totalH * rng.frand(0.5f, 0.65f);
            const float trunkR = std::max(0.1f, totalH * 0.06f);
            const float crownR = rng.frand(cfg.crownMin, cfg.crownMax);

            // Materials
            auto trunkMat = MeshPhongMaterial::create(); trunkMat->color = Color(0.4f, 0.25f, 0.1f);
            auto leafMat  = MeshPhongMaterial::create(); leafMat->color  = Color(0.1f, 0.5f, 0.15f);

            // Geometries
            auto trunkGeo = CylinderGeometry::create(trunkR * 0.7f, trunkR, trunkH, 8);
            auto crownGeo = SphereGeometry::create(crownR, 12, 10);

            auto trunk = Mesh::create(trunkGeo, trunkMat);
            trunk->position.set(x, trunkH * 0.5f, z);
            trunk->receiveShadow = true;

            auto crown = Mesh::create(crownGeo, leafMat);
            crown->position.set(x, trunkH + crownR * 0.9f, z);
            crown->castShadow = true;

            scene.add(trunk);
            scene.add(crown);
            ++placed;
        }
    }
}
