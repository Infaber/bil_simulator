#include "game/CarBuilder.hpp"
#include <threepp/threepp.hpp>
#include "threepp/loaders/OBJLoader.hpp"
#include <filesystem>
#include <stdexcept>
#include <cmath>

using namespace threepp;

namespace game {

/**
 * Build 3D car mesh from OBJ files with proper wheel hierarchy.
 * Process:
 * 1. Load car body OBJ
 * 2. Load wheel OBJ(s) and extract meshes
 * 3. Create pivot hierarchy for each wheel (steer → spin → mesh)
 * 4. Transform wheel positions from world to car-local coordinates
 * 5. Auto-scale car to standard size (4.5 units)
 */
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
        // This lambda handles coordinate transformations to place wheels correctly
        auto processWheels = [&](const std::shared_ptr<Object3D>& obj) {
            std::vector<Mesh*> meshes;
            obj->traverse([&](Object3D& n){ if(auto m=dynamic_cast<Mesh*>(&n)) meshes.push_back(m); });

            for (auto* m : meshes) {
                // Calculate bounding box for wheel center and radius
                Box3 box; box.setFromObject(*m); Vector3 size, centerL; box.getSize(size); box.getCenter(centerL);

                // Transform wheel center and position from world space to carRoot's local space
                // This is necessary because OBJ files use world coordinates
                Vector3 centerW = centerL; m->localToWorld(centerW);
                Vector3 centerR = centerW; carRoot->worldToLocal(centerR);  // Wheel pivot point

                Vector3 posW; m->getWorldPosition(posW);
                Vector3 posR = posW; carRoot->worldToLocal(posR);           // Mesh position

                Quaternion rotW; m->getWorldQuaternion(rotW);
                Vector3 scaleW; m->getWorldScale(scaleW);

                // Create pivot hierarchy: steerPivot for turning → spinPivot for rotation
                auto steer = Group::create(); steer->name = "WheelSteerPivot";
                steer->position.copy(centerR);  // Pivot at wheel center

                auto spin = Group::create(); spin->name = "WheelSpinPivot";

                // Clone the wheel mesh
                auto clone = std::dynamic_pointer_cast<Mesh>(m->clone()); if(!clone) continue;

                // Ensure normals for lighting
                if(auto g=clone->geometry(); g && !g->getAttribute("normal")) g->computeVertexNormals();

                // Apply material if missing
                if(!clone->material()){ auto mat=MeshPhongMaterial::create(); mat->color=spec.color; mat->shininess=100; clone->material()=mat; }
                clone->castShadow = clone->receiveShadow = true;

                // Position mesh relative to spin pivot
                clone->position.copy(posR - centerR);
                clone->quaternion.copy(rotW);
                clone->scale.copy(scaleW);

                // Build hierarchy
                spin->add(clone); steer->add(spin); carRoot->add(steer);

                // Estimate wheel radius from bounding box
                const float rad = std::max({size.x,size.y,size.z}) * 0.5f;
                result.wheels.emplace_back(spin.get(), Vector3(1,0,0), rad);
            }
        };

        // Try all wheel paths (front, rear, or generic)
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

        // Auto scale to 4.5 units
        Box3 bb; bb.setFromObject(*carRoot); Vector3 sz; bb.getSize(sz);
        float scale = 1.f, maxXZ = std::max(sz.x, sz.z);
        if (std::isfinite(maxXZ) && maxXZ > 1e-5f) scale = 4.5f / maxXZ;
        carRoot->scale.set(scale, scale, scale); carRoot->scale.multiplyScalar(spec.scale);
        carRoot->position.y = 0.3f;  // Slight elevation

        result.root = carRoot; return result;
    } catch(...) {
        // Fallback: simple box car if OBJ loading fails
        auto mat = MeshPhongMaterial::create(); mat->color = spec.color; mat->shininess = 80;
        auto mesh = Mesh::create(BoxGeometry::create(1.5f,0.6f,2.8f), mat);
        mesh->position.y = 0.3f; mesh->castShadow = mesh->receiveShadow = true;
        auto root = Group::create(); root->add(mesh); root->scale.set(spec.scale,spec.scale,spec.scale);
        result.root = root; return result;
    }
}

}
