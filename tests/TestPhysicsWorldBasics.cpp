#include <catch2/catch_test_macros.hpp>
#include "physics/PhysicsWorld.hpp"
#include "scene/Environment.hpp"
#include <threepp/threepp.hpp>

TEST_CASE("PhysicsWorld basic lifecycle", "[PhysicsWorld]") {
    auto scene = threepp::Scene::create();
    EnvironmentConfig cfg; // defaults
    PhysicsWorld world(scene, cfg);

    btTransform tr; // should fail before car set
    REQUIRE_FALSE(world.getCarTransform(tr));

    // Create simple car mesh
    auto carRoot = threepp::Group::create();
    carRoot->name = "CarRoot";
    auto bodyGeom = threepp::BoxGeometry::create(2,1,4);
    auto bodyMat = threepp::MeshBasicMaterial::create();
    auto bodyMesh = threepp::Mesh::create(bodyGeom, bodyMat);
    carRoot->add(bodyMesh);
    scene->add(carRoot);

    world.setCarMesh(carRoot);
    REQUIRE(world.getCarTransform(tr));

    // Apply forward input and step
    CarInput input; input.forward = true;
    world.applyInput(input, 1.f/60.f);
    world.step(1.f/60.f);

    // After step transform should still be retrievable
    REQUIRE(world.getCarTransform(tr));
}

