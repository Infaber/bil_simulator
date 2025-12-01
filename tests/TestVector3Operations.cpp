#include <catch2/catch_test_macros.hpp>
#include <threepp/math/Vector3.hpp>
#include <cmath>

using namespace threepp;

TEST_CASE("Vector3 default constructor initializes to zero", "[vector]") {
    Vector3 v;
    REQUIRE(v.x == 0.f);
    REQUIRE(v.y == 0.f);
    REQUIRE(v.z == 0.f);
}

TEST_CASE("Vector3 constructor sets values", "[vector]") {
    Vector3 v(1.f, 2.f, 3.f);
    REQUIRE(v.x == 1.f);
    REQUIRE(v.y == 2.f);
    REQUIRE(v.z == 3.f);
}

TEST_CASE("Vector3 set modifies values", "[vector]") {
    Vector3 v;
    v.set(4.f, 5.f, 6.f);
    REQUIRE(v.x == 4.f);
    REQUIRE(v.y == 5.f);
    REQUIRE(v.z == 6.f);
}

TEST_CASE("Vector3 addition", "[vector]") {
    Vector3 a(1.f, 2.f, 3.f);
    Vector3 b(4.f, 5.f, 6.f);
    Vector3 c = a + b;
    REQUIRE(c.x == 5.f);
    REQUIRE(c.y == 7.f);
    REQUIRE(c.z == 9.f);
}

TEST_CASE("Vector3 subtraction", "[vector]") {
    Vector3 a(5.f, 7.f, 9.f);
    Vector3 b(1.f, 2.f, 3.f);
    Vector3 c = a - b;
    REQUIRE(c.x == 4.f);
    REQUIRE(c.y == 5.f);
    REQUIRE(c.z == 6.f);
}

TEST_CASE("Vector3 scalar multiplication", "[vector]") {
    Vector3 v(1.f, 2.f, 3.f);
    Vector3 scaled = v * 2.f;
    REQUIRE(scaled.x == 2.f);
    REQUIRE(scaled.y == 4.f);
    REQUIRE(scaled.z == 6.f);
}

TEST_CASE("Vector3 length calculation", "[vector]") {
    Vector3 v(3.f, 4.f, 0.f);
    REQUIRE(v.length() == 5.f);
}

TEST_CASE("Vector3 normalize", "[vector]") {
    Vector3 v(3.f, 4.f, 0.f);
    v.normalize();
    REQUIRE(std::fabs(v.length() - 1.f) < 0.001f);
}

TEST_CASE("Vector3 dot product", "[vector]") {
    Vector3 a(1.f, 0.f, 0.f);
    Vector3 b(0.f, 1.f, 0.f);
    REQUIRE(a.dot(b) == 0.f);

    Vector3 c(1.f, 2.f, 3.f);
    Vector3 d(4.f, 5.f, 6.f);
    REQUIRE(c.dot(d) == 32.f); // 1*4 + 2*5 + 3*6
}

TEST_CASE("Vector3 cross product", "[vector]") {
    Vector3 a(1.f, 0.f, 0.f);
    Vector3 b(0.f, 1.f, 0.f);
    Vector3 c = a.clone().cross(b);
    REQUIRE(c.x == 0.f);
    REQUIRE(c.y == 0.f);
    REQUIRE(c.z == 1.f);
}

TEST_CASE("Vector3 distance between points", "[vector]") {
    Vector3 a(0.f, 0.f, 0.f);
    Vector3 b(3.f, 4.f, 0.f);
    REQUIRE(a.distanceTo(b) == 5.f);
}

TEST_CASE("Vector3 copy constructor", "[vector]") {
    Vector3 a(1.f, 2.f, 3.f);
    Vector3 b = a.clone();
    REQUIRE(b.x == a.x);
    REQUIRE(b.y == a.y);
    REQUIRE(b.z == a.z);
}

