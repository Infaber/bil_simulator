#include "game/CarBuilder.hpp"

#include <threepp/threepp.hpp>
#include "threepp/loaders/OBJLoader.hpp"

#include <filesystem>
#include <stdexcept>
#include <iostream>

using namespace threepp;

namespace game {

BuiltCar buildCar(const CarSpec& spec) {
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif

    // Helper to convert relative paths to absolute
    auto makeAbsolutePath = [](const std::string& relativePath) {
        return std::string(PROJECT_SOURCE_DIR) + "/" + relativePath;
    };

    BuiltCar result{};

    try {
        OBJLoader loader;
        auto carRoot = Group::create();
        carRoot->name = "CarRoot";

        // Load car body (required)
        if (spec.modelPath.empty()) {
            throw std::runtime_error("Car body model path is empty");
        }

        const std::string bodyPath = makeAbsolutePath(spec.modelPath);
        if (!std::filesystem::exists(bodyPath)) {
            throw std::runtime_error("Car body model not found: " + bodyPath);
        }

        carRoot->add(loader.load(bodyPath));

        // Process wheel objects and set up pivot hierarchy for animation
        auto processWheelObject = [&](const std::shared_ptr<Object3D>& wheelObject) {
            // Find all wheel meshes in the loaded object
            std::vector<Mesh*> wheelMeshes;
            wheelObject->traverse([&](Object3D& node) {
                if (auto mesh = dynamic_cast<Mesh*>(&node)) {
                    wheelMeshes.push_back(mesh);
                }
            });

            for (auto* originalMesh : wheelMeshes) {
                // Calculate wheel bounding box and center (in original mesh space)
                Box3 boundingBox;
                boundingBox.setFromObject(*originalMesh);
                std::cout << "Wheel bounding box minY: " << boundingBox.min().y << " maxY: " << boundingBox.max().y << std::endl;
                Vector3 wheelCenterLocalMesh; // center in mesh's local space after bounding box
                boundingBox.getCenter(wheelCenterLocalMesh);

                // Convert center to world, then to carRoot-local
                Vector3 wheelCenterWorld = wheelCenterLocalMesh;
                originalMesh->localToWorld(wheelCenterWorld);
                Vector3 wheelCenterCarRoot = wheelCenterWorld; // will be mutated to carRoot local
                carRoot->worldToLocal(wheelCenterCarRoot);

                Vector3 wheelSize; boundingBox.getSize(wheelSize);

                // Extract world transform of original mesh
                Vector3 worldPosition; originalMesh->getWorldPosition(worldPosition);
                Quaternion worldRotation; originalMesh->getWorldQuaternion(worldRotation);
                Vector3 worldScale; originalMesh->getWorldScale(worldScale);

                // Convert world position to carRoot-local
                Vector3 worldPositionCarRoot = worldPosition;
                carRoot->worldToLocal(worldPositionCarRoot);

                // Create pivot hierarchy: steerPivot (Y-axis) -> spinPivot (X-axis)
                auto steerPivot = Group::create();
                steerPivot->name = "WheelSteerPivot";
                steerPivot->position.copy(wheelCenterCarRoot); // now in carRoot local space

                auto spinPivot = Group::create();
                spinPivot->name = "WheelSpinPivot";

                // Clone mesh
                auto clonedObject = originalMesh->clone();
                if (!clonedObject) continue;
                auto wheelMesh = std::dynamic_pointer_cast<Mesh>(clonedObject);
                if (!wheelMesh) continue;

                // Ensure geometry has proper normals
                if (auto geometry = wheelMesh->geometry()) {
                    if (geometry->getAttribute("normal") == nullptr) {
                        geometry->computeVertexNormals();
                    }
                }

                // Apply default material if missing
                if (!wheelMesh->material()) {
                    auto material = MeshPhongMaterial::create();
                    material->color = spec.color;
                    material->shininess = 100;
                    wheelMesh->material() = material;
                }

                wheelMesh->castShadow = true;
                wheelMesh->receiveShadow = true;

                // Position wheel mesh relative to pivot center using carRoot-local coordinates
                Vector3 localOffset = worldPositionCarRoot - wheelCenterCarRoot;
                wheelMesh->position.copy(localOffset);
                wheelMesh->quaternion.copy(worldRotation);
                wheelMesh->scale.copy(worldScale);

                spinPivot->add(wheelMesh);
                steerPivot->add(spinPivot);
                carRoot->add(steerPivot);

                const Vector3 rotationAxis{1.0f, 0.0f, 0.0f};
                const float wheelRadius = std::max({wheelSize.x, wheelSize.y, wheelSize.z}) * 0.5f;
                result.wheels.emplace_back(spinPivot.get(), rotationAxis, wheelRadius);
            }
        };

        // Load optional wheel models (can be split front/rear or unified)
        auto tryAddWheels = [&](const std::string& wheelPath) {
            if (wheelPath.empty()) return;

            const std::string absolutePath = makeAbsolutePath(wheelPath);
            if (std::filesystem::exists(absolutePath)) {
                try {
                    auto loadedWheels = loader.load(absolutePath);
                    if (loadedWheels) {
                        processWheelObject(loadedWheels);
                    }
                } catch (...) {
                    // Ignore wheel loading failures
                }
            }

        };

        tryAddWheels(spec.wheelsModelPath);
        tryAddWheels(spec.frontWheelsModelPath);
        tryAddWheels(spec.rearWheelsModelPath);

        // Ensure all meshes have proper normals and materials
        carRoot->traverse([&](Object3D& obj) {
            if (auto mesh = dynamic_cast<Mesh*>(&obj)) {
                // Compute normals if missing
                if (auto geometry = mesh->geometry()) {
                    if (geometry->getAttribute("normal") == nullptr) {
                        geometry->computeVertexNormals();
                    }
                }

                // Apply default material if missing
                if (!mesh->material()) {
                    auto material = MeshPhongMaterial::create();
                    material->color = spec.color;
                    material->shininess = 100;
                    mesh->material() = material;
                }

                // Enable shadows
                mesh->castShadow = true;
                mesh->receiveShadow = true;
            }
        });

        // Auto-scale car to target size (~4.5 units), then apply spec scale
        float uniformScale = 1.0f;
        {
            const auto previousScale = carRoot->scale;
            carRoot->scale.set(1.f, 1.f, 1.f);

            Box3 boundingBox;
            boundingBox.setFromObject(*carRoot);
            Vector3 carSize;
            boundingBox.getSize(carSize);

            const float planarMax = std::max(carSize.x, carSize.z);
            if (std::isfinite(planarMax) && planarMax > 1e-5f) {
                constexpr float targetSize = 4.5f;
                uniformScale = targetSize / planarMax;
            }

            carRoot->scale.copy(previousScale);
        }

        carRoot->scale.set(uniformScale, uniformScale, uniformScale);
        carRoot->scale.multiplyScalar(spec.scale);
        carRoot->position.y = 0.3f;

        result.root = carRoot;
        return result;

    } catch (...) {
        // Fallback: create simple box car if model loading fails
        auto material = MeshPhongMaterial::create();
        material->color = spec.color;
        material->shininess = 80;

        auto geometry = BoxGeometry::create(1.5f, 0.6f, 2.8f);
        auto mesh = Mesh::create(geometry, material);
        mesh->position.y = 0.3f;
        mesh->castShadow = true;
        mesh->receiveShadow = true;

        auto fallbackRoot = Group::create();
        fallbackRoot->add(mesh);
        fallbackRoot->scale.set(spec.scale, spec.scale, spec.scale);

        BuiltCar fallback;
        fallback.root = fallbackRoot;
        return fallback;
    }
}

} // namespace game
