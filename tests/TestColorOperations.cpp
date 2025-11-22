#include <catch2/catch_test_macros.hpp>
#include <threepp/math/Color.hpp>
TEST_CASE("Color basic operations", "[Color]") { threepp::Color c(1,0,0); REQUIRE(c.r == Approx(1.f)); }

