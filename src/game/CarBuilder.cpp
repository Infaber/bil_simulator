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
        if (spec.modelPath.empty()) throw std::runtime_error("Missing body");
        const std::string bodyPath = std::string(PROJECT_SOURCE_DIR) + "/" + spec.modelPath;
        if (!std::filesystem::exists(bodyPath)) throw std::runtime_error("Body not found");

        OBJLoader loader;
        auto carRoot = Group::create(); carRoot->name = "CarRoot";
        carRoot->add(loader.load(bodyPath));

        // Process wheels: extract meshes, build pivot hierarchy, add to root
        auto processWheels = [&](const std::shared_ptr<Object3D>& obj) {
            std::vector<Mesh*> meshes;
            obj->traverse([&](Object3D& n){ if(auto m=dynamic_cast<Mesh*>(&n)) meshes.push_back(m); });
            for (auto* m : meshes) {
                Box3 box; box.setFromObject(*m); Vector3 size, centerL; box.getSize(size); box.getCenter(centerL);
                Vector3 centerW = centerL; m->localToWorld(centerW); Vector3 centerR = centerW; carRoot->worldToLocal(centerR);
                Vector3 posW; m->getWorldPosition(posW); Vector3 posR = posW; carRoot->worldToLocal(posR);
                Quaternion rotW; m->getWorldQuaternion(rotW); Vector3 scaleW; m->getWorldScale(scaleW);
                auto steer = Group::create(); steer->name = "WheelSteerPivot"; steer->position.copy(centerR);
                auto spin = Group::create(); spin->name = "WheelSpinPivot";
                auto clone = std::dynamic_pointer_cast<Mesh>(m->clone()); if(!clone) continue;
                if(auto g=clone->geometry(); g && !g->getAttribute("normal")) g->computeVertexNormals();
                if(!clone->material()){ auto mat=MeshPhongMaterial::create(); mat->color=spec.color; mat->shininess=100; clone->material()=mat; }
                clone->castShadow = clone->receiveShadow = true;
                clone->position.copy(posR - centerR); clone->quaternion.copy(rotW); clone->scale.copy(scaleW);
                spin->add(clone); steer->add(spin); carRoot->add(steer);
                const float rad = std::max({size.x,size.y,size.z}) * 0.5f; result.wheels.emplace_back(spin.get(), Vector3(1,0,0), rad);
            }
        };

        // Try all wheel paths
        for (const auto& p : {spec.wheelsModelPath, spec.frontWheelsModelPath, spec.rearWheelsModelPath}) {
            if (p.empty()) continue;
            std::string abs = std::string(PROJECT_SOURCE_DIR) + "/" + p;
            if (!std::filesystem::exists(abs)) continue;
            try { auto w = loader.load(abs); if(w) processWheels(w); } catch(...) {}
        }

        // Setup body materials & shadows
        carRoot->traverse([&](Object3D& o){
            if(auto mesh=dynamic_cast<Mesh*>(&o)){
                if(auto g=mesh->geometry(); g && !g->getAttribute("normal")) g->computeVertexNormals();
                if(!mesh->material()){ auto m=MeshPhongMaterial::create(); m->color=spec.color; m->shininess=100; mesh->material()=m; }
                mesh->castShadow=mesh->receiveShadow=true;
            }
        });

        // Auto scale to ~4.5 units
        Box3 bb; bb.setFromObject(*carRoot); Vector3 sz; bb.getSize(sz);
        float scale = 1.f, maxXZ = std::max(sz.x, sz.z);
        if (std::isfinite(maxXZ) && maxXZ > 1e-5f) scale = 4.5f / maxXZ;
        carRoot->scale.set(scale, scale, scale); carRoot->scale.multiplyScalar(spec.scale);
        carRoot->position.y = 0.3f;

        result.root = carRoot; return result;
    } catch(...) {
        // Fallback box car
        auto mat = MeshPhongMaterial::create(); mat->color = spec.color; mat->shininess = 80;
        auto mesh = Mesh::create(BoxGeometry::create(1.5f,0.6f,2.8f), mat);
        mesh->position.y = 0.3f; mesh->castShadow = mesh->receiveShadow = true;
        auto root = Group::create(); root->add(mesh); root->scale.set(spec.scale,spec.scale,spec.scale);
        result.root = root; return result;
    }
}

}
