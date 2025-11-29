#include "game/CarBuilder.hpp"
#include <threepp/threepp.hpp>
#include "threepp/loaders/OBJLoader.hpp"
#include <filesystem>
#include <stdexcept>

using namespace threepp;

namespace game {

BuiltCar buildCar(const CarSpec& spec) {
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif
    BuiltCar result{};
    try {
        if (spec.modelPath.empty()) throw std::runtime_error("Missing body model path");
        const std::string bodyPath = std::string(PROJECT_SOURCE_DIR) + "/" + spec.modelPath;
        if (!std::filesystem::exists(bodyPath)) throw std::runtime_error("Body model not found: " + bodyPath);

        OBJLoader loader;
        auto carRoot = Group::create(); carRoot->name = "CarRoot";
        carRoot->add(loader.load(bodyPath));

        // Wheel processing lambda
        auto processWheelObject = [&](const std::shared_ptr<Object3D>& wheelObject) {
            std::vector<Mesh*> wheelMeshes;
            wheelObject->traverse([&](Object3D& n){ if(auto m=dynamic_cast<Mesh*>(&n)) wheelMeshes.push_back(m); });
            for (auto* original : wheelMeshes) {
                Box3 box; box.setFromObject(*original); Vector3 size; box.getSize(size); Vector3 centerLocal; box.getCenter(centerLocal);
                Vector3 centerWorld = centerLocal; original->localToWorld(centerWorld);
                Vector3 centerRoot = centerWorld; carRoot->worldToLocal(centerRoot);
                Vector3 worldPos; original->getWorldPosition(worldPos); Vector3 worldPosRoot = worldPos; carRoot->worldToLocal(worldPosRoot);
                Quaternion worldRot; original->getWorldQuaternion(worldRot); Vector3 worldScale; original->getWorldScale(worldScale);
                auto steerPivot = Group::create(); steerPivot->name = "WheelSteerPivot"; steerPivot->position.copy(centerRoot);
                auto spinPivot = Group::create(); spinPivot->name = "WheelSpinPivot";
                auto cloneObj = original->clone(); if(!cloneObj) continue; auto wheelMesh = std::dynamic_pointer_cast<Mesh>(cloneObj); if(!wheelMesh) continue;
                if(auto geo=wheelMesh->geometry(); geo && !geo->getAttribute("normal")) geo->computeVertexNormals();
                if(!wheelMesh->material()){ auto mat=MeshPhongMaterial::create(); mat->color=spec.color; mat->shininess=100; wheelMesh->material()=mat; }
                wheelMesh->castShadow = wheelMesh->receiveShadow = true;
                Vector3 localOffset = worldPosRoot - centerRoot; wheelMesh->position.copy(localOffset); wheelMesh->quaternion.copy(worldRot); wheelMesh->scale.copy(worldScale);
                spinPivot->add(wheelMesh); steerPivot->add(spinPivot); carRoot->add(steerPivot);
                const float radius = std::max({size.x,size.y,size.z}) * 0.5f; result.wheels.emplace_back(spinPivot.get(), Vector3(1,0,0), radius);
            }
        };

        // Try wheel sets (unified / front / rear)
        for (const std::string& p : {spec.wheelsModelPath, spec.frontWheelsModelPath, spec.rearWheelsModelPath}) {
            if (p.empty()) continue; std::string abs = std::string(PROJECT_SOURCE_DIR) + "/" + p; if (!std::filesystem::exists(abs)) continue;
            try { auto w = loader.load(abs); if(w) processWheelObject(w); } catch(...) { /* ignore */ }
        }

        // Ensure all body meshes have normals/material & shadows
        carRoot->traverse([&](Object3D& o){ if(auto mesh=dynamic_cast<Mesh*>(&o)){ if(auto g=mesh->geometry(); g && !g->getAttribute("normal")) g->computeVertexNormals(); if(!mesh->material()){ auto m=MeshPhongMaterial::create(); m->color=spec.color; m->shininess=100; mesh->material()=m; } mesh->castShadow=mesh->receiveShadow=true; }});

        // Auto uniform scale (planar XZ) then apply spec.scale
        Box3 bb; bb.setFromObject(*carRoot); Vector3 carSize; bb.getSize(carSize);
        float uniformScale = 1.f; float planarMax = std::max(carSize.x, carSize.z);
        if (std::isfinite(planarMax) && planarMax > 1e-5f) uniformScale = 4.5f / planarMax; // target ~4.5 units length/width
        carRoot->scale.set(uniformScale, uniformScale, uniformScale); carRoot->scale.multiplyScalar(spec.scale);
        carRoot->position.y = 0.3f;

        result.root = carRoot; return result;
    } catch(...) {
        // Fallback simple box car
        auto mat = MeshPhongMaterial::create(); mat->color = spec.color; mat->shininess = 80;
        auto geom = BoxGeometry::create(1.5f,0.6f,2.8f); auto mesh = Mesh::create(geom,mat); mesh->position.y = 0.3f; mesh->castShadow = mesh->receiveShadow = true;
        auto root = Group::create(); root->add(mesh); root->scale.set(spec.scale,spec.scale,spec.scale);
        result.root = root; return result;
    }
}

} // namespace game
