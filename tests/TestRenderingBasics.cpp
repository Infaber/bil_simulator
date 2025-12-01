#include <catch2/catch_test_macros.hpp>
#include <threepp/threepp.hpp>

using namespace threepp;

TEST_CASE("Scene can be created", "[rendering]") {
    auto scene = Scene::create();
    REQUIRE(scene != nullptr);
}

TEST_CASE("PerspectiveCamera can be created", "[rendering]") {
    auto camera = PerspectiveCamera::create(60, 16.0f/9.0f, 0.1f, 1000.f);
    REQUIRE(camera != nullptr);
    REQUIRE(camera->fov == 60.f);
}

TEST_CASE("Group can be created and added to scene", "[rendering]") {
    auto scene = Scene::create();
    auto group = Group::create();
    scene->add(group);
    REQUIRE(scene->children.size() >= 1);
}

TEST_CASE("Mesh can be created with geometry and material", "[rendering]") {
    auto geom = BoxGeometry::create(1, 1, 1);
    auto mat = MeshPhongMaterial::create();
    auto mesh = Mesh::create(geom, mat);
    REQUIRE(mesh != nullptr);
}

TEST_CASE("Material color can be set", "[rendering]") {
    auto mat = MeshPhongMaterial::create();
    mat->color = Color::red;
    REQUIRE(mat->color.r > 0.9f);
}

TEST_CASE("Object3D position can be modified", "[rendering]") {
    auto obj = Group::create();
    obj->position.set(10.f, 20.f, 30.f);
    REQUIRE(obj->position.x == 10.f);
    REQUIRE(obj->position.y == 20.f);
    REQUIRE(obj->position.z == 30.f);
}

TEST_CASE("Object3D rotation can be modified", "[rendering]") {
    auto obj = Group::create();
    obj->rotation.y = 1.57f; // ~90 degrees
    REQUIRE(obj->rotation.y > 1.5f);
    REQUIRE(obj->rotation.y < 1.6f);
}

TEST_CASE("Object3D scale can be modified", "[rendering]") {
    auto obj = Group::create();
    obj->scale.set(2.f, 2.f, 2.f);
    REQUIRE(obj->scale.x == 2.f);
    REQUIRE(obj->scale.y == 2.f);
    REQUIRE(obj->scale.z == 2.f);
}

TEST_CASE("DirectionalLight can be created", "[rendering]") {
    auto light = DirectionalLight::create(0xffffff, 1.0f);
    REQUIRE(light != nullptr);
}

TEST_CASE("AmbientLight can be created", "[rendering]") {
    auto light = AmbientLight::create(0xffffff, 0.5f);
    REQUIRE(light != nullptr);
}

TEST_CASE("BoxGeometry creates valid geometry", "[rendering]") {
    auto geom = BoxGeometry::create(2, 3, 4);
    REQUIRE(geom != nullptr);
}

TEST_CASE("SphereGeometry creates valid geometry", "[rendering]") {
    auto geom = SphereGeometry::create(1.0f, 16, 16);
    REQUIRE(geom != nullptr);
}

TEST_CASE("PlaneGeometry creates valid geometry", "[rendering]") {
    auto geom = PlaneGeometry::create(10.f, 10.f);
    REQUIRE(geom != nullptr);
}

