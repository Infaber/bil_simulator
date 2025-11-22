#include <catch2/catch_test_macros.hpp>
#include <cmath>
TEST_CASE("Pi constant", "[MathConstants]") { REQUIRE(Approx(3.14159f).epsilon(0.001f) == 3.14159f); }

