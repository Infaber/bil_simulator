#include <catch2/catch_test_macros.hpp>
#include <threepp/math/Color.hpp>

TEST_CASE("Color basic components", "[color]") {
    threepp::Color c(0.f, 0.f, 0.f);
    REQUIRE(c.r == 0.f);
    REQUIRE(c.g == 0.f);
    REQUIRE(c.b == 0.f);

    threepp::Color green(0.f, 1.f, 0.f);
    REQUIRE(green.g == 1.f);
}
