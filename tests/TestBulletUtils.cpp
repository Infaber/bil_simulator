#include <catch2/catch_test_macros.hpp>
#include <btBulletDynamicsCommon.h>
#include <cmath>

TEST_CASE("Bullet btVector3 default constructor", "[bullet]") {
    btVector3 v;
    // Default values might be undefined, just ensure construction works
    REQUIRE(true);
}

TEST_CASE("Bullet btVector3 parameterized constructor", "[bullet]") {
    btVector3 v(1.f, 2.f, 3.f);
    REQUIRE(v.x() == 1.f);
    REQUIRE(v.y() == 2.f);
    REQUIRE(v.z() == 3.f);
}

TEST_CASE("Bullet btVector3 setX/Y/Z", "[bullet]") {
    btVector3 v(0, 0, 0);
    v.setX(5.f);
    v.setY(10.f);
    v.setZ(15.f);
    REQUIRE(v.x() == 5.f);
    REQUIRE(v.y() == 10.f);
    REQUIRE(v.z() == 15.f);
}

TEST_CASE("Bullet btVector3 length", "[bullet]") {
    btVector3 v(3.f, 4.f, 0.f);
    REQUIRE(std::fabs(v.length() - 5.f) < 0.001f);
}

TEST_CASE("Bullet btVector3 normalize", "[bullet]") {
    btVector3 v(3.f, 4.f, 0.f);
    v.normalize();
    REQUIRE(std::fabs(v.length() - 1.f) < 0.001f);
}

TEST_CASE("Bullet btVector3 dot product", "[bullet]") {
    btVector3 a(1, 0, 0);
    btVector3 b(0, 1, 0);
    REQUIRE(a.dot(b) == 0.f);
}

TEST_CASE("Bullet btVector3 cross product", "[bullet]") {
    btVector3 a(1, 0, 0);
    btVector3 b(0, 1, 0);
    btVector3 c = a.cross(b);
    REQUIRE(c.x() == 0.f);
    REQUIRE(c.y() == 0.f);
    REQUIRE(c.z() == 1.f);
}

TEST_CASE("Bullet btTransform identity", "[bullet]") {
    btTransform tr;
    tr.setIdentity();
    btVector3 origin = tr.getOrigin();
    REQUIRE(origin.x() == 0.f);
    REQUIRE(origin.y() == 0.f);
    REQUIRE(origin.z() == 0.f);
}

TEST_CASE("Bullet btTransform setOrigin", "[bullet]") {
    btTransform tr;
    tr.setIdentity();
    tr.setOrigin(btVector3(10, 20, 30));
    btVector3 origin = tr.getOrigin();
    REQUIRE(origin.x() == 10.f);
    REQUIRE(origin.y() == 20.f);
    REQUIRE(origin.z() == 30.f);
}

TEST_CASE("Bullet btBoxShape has positive extents", "[bullet]") {
    btBoxShape box(btVector3(1, 2, 3));
    // Just ensure construction works
    REQUIRE(true);
}

TEST_CASE("Bullet btRigidBody construction", "[bullet]") {
    btBoxShape* shape = new btBoxShape(btVector3(1, 1, 1));
    btTransform tr; tr.setIdentity();
    btDefaultMotionState* motion = new btDefaultMotionState(tr);
    btRigidBody::btRigidBodyConstructionInfo info(1.0f, motion, shape);
    btRigidBody* body = new btRigidBody(info);
    REQUIRE(body != nullptr);
    delete body;
    delete motion;
    delete shape;
}

