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
    auto makeAbs = [](const std::string& rel) { return std::string(PROJECT_SOURCE_DIR) + "/" + rel; };

    BuiltCar out{};

    try {
        OBJLoader loader;
        auto root = Group::create();
        root->name = "CarRoot";

        // Load body (required)
        int loaded = 0;
        if (!spec.modelPath.empty()) {
            const std::string body = makeAbs(spec.modelPath);
            if (std::filesystem::exists(body)) { root->add(loader.load(body)); loaded++; }
        }
        if (loaded == 0) throw std::runtime_error("body obj missing");

        // Helper: process a loaded object and extract its Mesh children as separate wheels
        auto processWheelObject = [&](const std::shared_ptr<Object3D>& obj) {
            // Gather mesh children (traverse)
            std::vector<Mesh*> meshes;
            obj->traverse([&](Object3D& o){ if (auto m = dynamic_cast<Mesh*>(&o)) meshes.push_back(m); });

            for (auto m : meshes) {
                // Compute world-space center and size of this mesh
                Box3 box; box.setFromObject(*m);
                Vector3 centerWorld; box.getCenter(centerWorld);
                Vector3 sizeWorld; box.getSize(sizeWorld);

                // Extract world transform of the original mesh
                Vector3 posW; m->getWorldPosition(posW);
                Quaternion quatW; m->getWorldQuaternion(quatW);
                Vector3 scaleW; m->getWorldScale(scaleW);

                // Create a pivot placed at the wheel's world center
                auto pivot = Group::create();
                pivot->name = "WheelPivot";
                pivot->position.copy(centerWorld);

                // Clone the mesh to keep ownership clean and avoid reparenting dangling refs
                auto objClone = m->clone();
                if (!objClone) continue;
                auto meshClone = std::dynamic_pointer_cast<Mesh>(objClone);
                if (!meshClone) continue;

                // Ensure geometry has normals and sensible material
                if (auto g = meshClone->geometry()) {
                    if (g->getAttribute("normal") == nullptr) g->computeVertexNormals();
                }
                if (!meshClone->material()) {
                    auto mat = MeshPhongMaterial::create();
                    mat->color = spec.color; mat->shininess = 100;
                    meshClone->material() = mat;
                }
                meshClone->castShadow = true; meshClone->receiveShadow = true;

                // Set clone's transform relative to the pivot (local = world - pivot)
                Vector3 localPos{posW.x - centerWorld.x, posW.y - centerWorld.y, posW.z - centerWorld.z};
                meshClone->position.copy(localPos);
                meshClone->quaternion.copy(quatW);
                meshClone->scale.copy(scaleW);

                // Own the clone and add pivot to the car root
                pivot->add(meshClone);
                root->add(pivot);

                // Record wheel pivot, axis and approximate radius
                Vector3 axis{1.0f, 0.0f, 0.0f};
                float radius = std::max(sizeWorld.x, std::max(sizeWorld.y, sizeWorld.z)) * 0.5f;
                out.wheels.emplace_back(static_cast<threepp::Object3D*>(pivot.get()), axis, radius);
            }
        };

        // Optional wheels (attach but recenter each so they rotate in place)
        auto tryAdd = [&](const std::string& rel) {
            if (rel.empty()) return; const std::string p = makeAbs(rel);
            if (std::filesystem::exists(p)) {
                try {
                    auto loadedObj = loader.load(p);
                    if (loadedObj) processWheelObject(loadedObj);
                } catch (...) {}
            }
        };
        tryAdd(spec.wheelsModelPath);
        tryAdd(spec.frontWheelsModelPath);
        tryAdd(spec.rearWheelsModelPath);

        // Ensure normals/materials and basic shadow flags (for body and any remaining items)
        root->traverse([&](Object3D& obj){
            if (auto m = dynamic_cast<Mesh*>(&obj)) {
                if (auto g = m->geometry()) {
                    if (g->getAttribute("normal") == nullptr) g->computeVertexNormals();
                }
                if (!m->material()) {
                    auto mat = MeshPhongMaterial::create();
                    mat->color = spec.color; mat->shininess = 100;
                    m->material() = mat;
                }
                m->castShadow = true; m->receiveShadow = true;
            }
        });

        // Autoscale to target planar size, then apply spec.scale
        float uniform = 1.0f;
        {
            auto prev = root->scale; root->scale.set(1,1,1);
            Box3 box; box.setFromObject(*root); Vector3 size; box.getSize(size);
            const float planarMax = std::max(size.x, size.z);
            if (std::isfinite(planarMax) && planarMax > 1e-5f) uniform = 4.5f / planarMax;
            root->scale.copy(prev);
        }
        root->scale.set(uniform, uniform, uniform);
        root->scale.multiplyScalar(spec.scale);
        root->position.y = 0.3f;

        out.root = root;
        // out.wheels already filled by processWheelObject calls
        return out;
    } catch (...) {
        // Simple fallback box car so app stays stable
        auto mat = MeshPhongMaterial::create(); mat->color = spec.color; mat->shininess = 80;
        auto geo = BoxGeometry::create(1.5, 0.6, 2.8);
        auto mesh = Mesh::create(geo, mat); mesh->position.y = 0.3f; mesh->castShadow = mesh->receiveShadow = true;
        auto root = Group::create(); root->add(mesh); root->scale.set(spec.scale, spec.scale, spec.scale);
        out.root = root; out.wheels.clear(); return out;
    }
}

} // namespace game
