#include "game/CarBuilder.hpp"
#include "threepp/loaders/OBJLoader.hpp"
#include <threepp/core/BufferAttribute.hpp>
#include <threepp/math/Box3.hpp>
#include <threepp/math/Matrix4.hpp>
#include <filesystem>
#include <algorithm>
#include <iostream>

using namespace threepp;

namespace {

void centerMeshAtWorldGeoCenter(threepp::Mesh& mesh) {
    auto geom = mesh.geometry();
    if (!geom) return;
    if (!geom->boundingBox) geom->computeBoundingBox();
    if (!geom->boundingBox) return;

    Vector3 cLocal; geom->boundingBox->getCenter(cLocal);
    Vector3 cWorld = cLocal.clone();
    mesh.localToWorld(cWorld);

    if (cLocal.lengthSq() > 0) {
        Matrix4 T; T.makeTranslation(-cLocal.x, -cLocal.y, -cLocal.z);
        geom->applyMatrix4(T);
        geom->computeBoundingBox();
    }

    Vector3 newLocalPos = cWorld.clone();
    if (mesh.parent) mesh.parent->worldToLocal(newLocalPos);
    mesh.position.copy(newLocalPos);
}

void collectWheelMeshes(threepp::Object3D& wheelGroup, std::vector<threepp::Mesh*>& out) {
    wheelGroup.traverse([&](threepp::Object3D& obj){ if (auto m = dynamic_cast<threepp::Mesh*>(&obj)) out.push_back(m); });
}

std::shared_ptr<threepp::BufferGeometry> buildGeometry(const std::vector<float>& positions,
                                                       const std::vector<float>* normals,
                                                       const std::vector<float>* uvs) {
    if (positions.empty()) return nullptr;
    auto g = std::make_shared<threepp::BufferGeometry>();
    g->setAttribute("position", threepp::FloatBufferAttribute::create(positions, 3));
    if (normals && !normals->empty()) g->setAttribute("normal", threepp::FloatBufferAttribute::create(*normals, 3));
    if (uvs && !uvs->empty()) g->setAttribute("uv", threepp::FloatBufferAttribute::create(*uvs, 2));
    g->computeBoundingBox();
    return g;
}

// Split combined left/right wheel mesh into two meshes by separating triangles along widest non-spin axis.
std::vector<threepp::Mesh*> splitDualWheelMesh(threepp::Mesh& mesh) {
    auto geom = mesh.geometry();
    if (!geom) return { &mesh };
    if (!geom->boundingBox) geom->computeBoundingBox();
    if (!geom->boundingBox) return { &mesh };

    // Only split indexed geometries for safety
    if (!geom->hasIndex()) return { &mesh };

    Vector3 gsize; geom->boundingBox->getSize(gsize);
    int axes[3] = {0,1,2};
    float dims[3] = {gsize.x, gsize.y, gsize.z};
    std::sort(axes, axes+3, [&](int a, int b){ return dims[a] < dims[b]; });
    int sepAxis = (dims[axes[2]] >= dims[axes[1]]) ? axes[2] : axes[1];

    Vector3 gcenter; geom->boundingBox->getCenter(gcenter);
    const float centerCoord = (sepAxis==0? gcenter.x : sepAxis==1? gcenter.y : gcenter.z);

    auto posAttr = geom->getAttribute<float>("position");
    if (!posAttr) return { &mesh };
    auto norAttr = geom->getAttribute<float>("normal");
    auto uvAttr  = geom->getAttribute<float>("uv");

    const IntBufferAttribute* idx = geom->getIndex();

    std::vector<float> posL, posR, norL, norR, uvL, uvR;
    auto appendTri = [&](size_t i0, size_t i1, size_t i2, bool toLeft){
        auto& pOut = toLeft ? posL : posR;
        auto& nOut = toLeft ? norL : norR;
        auto& uOut = toLeft ? uvL  : uvR;
        for (size_t k : {i0,i1,i2}) {
            pOut.push_back(posAttr->getX(k));
            pOut.push_back(posAttr->getY(k));
            pOut.push_back(posAttr->getZ(k));
        }
        if (norAttr) {
            for (size_t k : {i0,i1,i2}) {
                nOut.push_back(norAttr->getX(k));
                nOut.push_back(norAttr->getY(k));
                nOut.push_back(norAttr->getZ(k));
            }
        }
        if (uvAttr) {
            for (size_t k : {i0,i1,i2}) {
                uOut.push_back(uvAttr->getX(k));
                uOut.push_back(uvAttr->getY(k));
            }
        }
    };

    auto triSide = [&](size_t ia, size_t ib, size_t ic){
        float a = (sepAxis==0? posAttr->getX(ia) : sepAxis==1? posAttr->getY(ia) : posAttr->getZ(ia));
        float b = (sepAxis==0? posAttr->getX(ib) : sepAxis==1? posAttr->getY(ib) : posAttr->getZ(ib));
        float c = (sepAxis==0? posAttr->getX(ic) : sepAxis==1? posAttr->getY(ic) : posAttr->getZ(ic));
        float avg = (a+b+c) / 3.0f;
        return avg < centerCoord;
    };

    const int triCount = idx->count() / 3;
    int leftTris = 0, rightTris = 0;
    for (int t = 0; t < triCount; ++t) {
        size_t i0 = static_cast<size_t>(idx->getX(t*3+0));
        size_t i1 = static_cast<size_t>(idx->getX(t*3+1));
        size_t i2 = static_cast<size_t>(idx->getX(t*3+2));
        bool left = triSide(i0,i1,i2);
        if (left) leftTris++; else rightTris++;
        appendTri(i0,i1,i2,left);
    }

    if (leftTris < 20 || rightTris < 20) return { &mesh };

    auto gL = buildGeometry(posL, norAttr? &norL : nullptr, uvAttr? &uvL : nullptr);
    auto gR = buildGeometry(posR, norAttr? &norR : nullptr, uvAttr? &uvR : nullptr);
    if (!gL || !gR) return { &mesh };

    std::shared_ptr<threepp::Material> mat = mesh.material();
    auto leftMesh  = threepp::Mesh::create(gL, mat);
    auto rightMesh = threepp::Mesh::create(gR, mat);
    leftMesh->castShadow = mesh.castShadow; leftMesh->receiveShadow = mesh.receiveShadow;
    rightMesh->castShadow = mesh.castShadow; rightMesh->receiveShadow = mesh.receiveShadow;

    leftMesh->position.copy(mesh.position); leftMesh->quaternion.copy(mesh.quaternion); leftMesh->scale.copy(mesh.scale);
    rightMesh->position.copy(mesh.position); rightMesh->quaternion.copy(mesh.quaternion); rightMesh->scale.copy(mesh.scale);

    if (mesh.parent) {
        mesh.parent->add(*leftMesh);
        mesh.parent->add(*rightMesh);
        mesh.parent->remove(mesh);
    }

    centerMeshAtWorldGeoCenter(*leftMesh);
    centerMeshAtWorldGeoCenter(*rightMesh);

    return { leftMesh.get(), rightMesh.get() };
}

} // namespace

namespace game {

BuiltCar buildCar(const CarSpec& spec) {
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    auto makeAbs = [](const std::string& rel){ return std::string(PROJECT_SOURCE_DIR) + "/" + rel; };

    BuiltCar out{};

    const std::string bodyPath = makeAbs(spec.modelPath);
    const bool hasBody = !spec.modelPath.empty() && std::filesystem::exists(bodyPath);

    const std::string legacyWheelsPath = spec.wheelsModelPath.empty() ? std::string() : makeAbs(spec.wheelsModelPath);
    const bool hasLegacy = !spec.wheelsModelPath.empty() && std::filesystem::exists(legacyWheelsPath);

    const std::string frontPath = spec.frontWheelsModelPath.empty() ? std::string() : makeAbs(spec.frontWheelsModelPath);
    const bool hasFront = !spec.frontWheelsModelPath.empty() && std::filesystem::exists(frontPath);

    const std::string rearPath = spec.rearWheelsModelPath.empty() ? std::string() : makeAbs(spec.rearWheelsModelPath);
    const bool hasRear = !spec.rearWheelsModelPath.empty() && std::filesystem::exists(rearPath);

    try {
        if (!hasBody && !hasLegacy && !hasFront && !hasRear) throw std::runtime_error("obj not found");

        std::vector<threepp::Mesh*> wheelCandidates;
        OBJLoader loader;
        auto combined = Group::create();
        if (hasBody) combined->add(loader.load(bodyPath));
        if (hasLegacy) { auto legacy = loader.load(legacyWheelsPath); collectWheelMeshes(*legacy, wheelCandidates); combined->add(legacy); }
        if (hasFront)  { auto front  = loader.load(frontPath);        collectWheelMeshes(*front,  wheelCandidates); combined->add(front); }
        if (hasRear)   { auto rear   = loader.load(rearPath);         collectWheelMeshes(*rear,   wheelCandidates); combined->add(rear); }

        // Autoscale to target length
        const bool isDiscovered = (spec.modelPath.find("assets/cars/") != std::string::npos) ||
                                  (spec.frontWheelsModelPath.find("assets/cars/") != std::string::npos) ||
                                  (spec.rearWheelsModelPath.find("assets/cars/") != std::string::npos) ||
                                  (spec.wheelsModelPath.find("assets/cars/") != std::string::npos);
        float uniformScale = 0.01f;
        if (isDiscovered) {
            auto prevScale = combined->scale;
            combined->scale.set(1,1,1);
            Box3 box; box.setFromObject(*combined);
            Vector3 size; box.getSize(size);
            float maxDim = std::max({size.x, size.y, size.z});
            if (maxDim > 0.00001f && std::isfinite(maxDim)) uniformScale = 4.5f / maxDim;
            combined->scale.copy(prevScale);
        }
        combined->scale.set(uniformScale, uniformScale, uniformScale);
        combined->scale.multiplyScalar(spec.scale);
        combined->position.y = 0.3f;

        int overridden = 0;
        combined->traverse([&](Object3D& obj){
            if (auto m = dynamic_cast<Mesh*>(&obj)) {
                auto g = m->geometry();
                if (g && g->getAttribute("normal") == nullptr) g->computeVertexNormals();
                if (!m->material()) {
                    auto mat = MeshPhongMaterial::create();
                    mat->color = spec.color;
                    mat->specular = Color::white;
                    mat->shininess = 120;
                    m->material() = mat;
                    overridden++;
                }
                m->castShadow = true; m->receiveShadow = true;
            }
        });
        if (overridden > 0) std::cout << "[CarBuilder] Applied default mat to " << overridden << " submesh(es).\n";

        // Build wheels: split dual meshes, center, compute axis + radius
        std::vector<threepp::Mesh*> splitWheels;
        for (auto* m : wheelCandidates) { if (!m) continue; auto res = splitDualWheelMesh(*m); splitWheels.insert(splitWheels.end(), res.begin(), res.end()); }

        for (auto* m : splitWheels) {
            centerMeshAtWorldGeoCenter(*m);
            int spinAxisIndex = 0; float radius = 0.35f;
            if (auto g = m->geometry()) {
                if (!g->boundingBox) g->computeBoundingBox();
                if (g->boundingBox) {
                    Vector3 gsize; g->boundingBox->getSize(gsize);
                    Vector3 ws; m->getWorldScale(ws);
                    float dims[3] = {gsize.x * ws.x, gsize.y * ws.y, gsize.z * ws.z};
                    int idx[3] = {0,1,2};
                    std::sort(idx, idx+3, [&](int a, int b){ return dims[a] < dims[b]; });
                    spinAxisIndex = idx[0];
                    float diameterAvg = 0.5f * (dims[idx[1]] + dims[idx[2]]);
                    if (std::isfinite(diameterAvg) && diameterAvg > 0.01f) radius = 0.5f * diameterAvg;
                }
            } else {
                Box3 wbox; wbox.setFromObject(*m); Vector3 wsize; wbox.getSize(wsize);
                float dims[3] = {wsize.x, wsize.y, wsize.z}; int idx[3] = {0,1,2};
                std::sort(idx, idx+3, [&](int a, int b){ return dims[a] < dims[b]; });
                spinAxisIndex = idx[0]; float diameterAvg = 0.5f * (dims[idx[1]] + dims[idx[2]]);
                if (std::isfinite(diameterAvg) && diameterAvg > 0.05f) radius = 0.5f * diameterAvg;
            }
            Vector3 axis(1,0,0); if (spinAxisIndex == 1) axis.set(0,1,0); else if (spinAxisIndex == 2) axis.set(0,0,1);
            axis.normalize();
            out.wheels.emplace_back(static_cast<Object3D*>(m), axis, radius);
        }

        out.root = combined;
        return out;
    } catch (const std::exception& e) {
        // Fallback simple box car
        auto carMat = MeshPhongMaterial::create(); carMat->color = spec.color; carMat->shininess = 80;
        auto carGeo = BoxGeometry::create(1.5, 0.6, 2.8);
        auto fallbackMesh = Mesh::create(carGeo, carMat);
        fallbackMesh->position.y = 0.3f;
        auto root = Group::create(); root->add(fallbackMesh);
        root->scale.set(spec.scale, spec.scale, spec.scale);
        out.root = root;
        return out;
    }
}

} // namespace game
