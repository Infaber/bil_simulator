#include <catch2/catch_test_macros.hpp>
#include <threepp/math/Vector3.hpp>
TEST_CASE("Vector3 addition", "[Vector3]") { threepp::Vector3 a(1,2,3), b(3,2,1); auto c=a+b; REQUIRE(c.x==4); REQUIRE(c.y==4); REQUIRE(c.z==4); }

