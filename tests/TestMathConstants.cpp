#include <catch2/catch_test_macros.hpp>

TEST_CASE("Pi constant sanity", "[math]") {
    const double pi = 3.14159265358979323846;
    REQUIRE(pi > 3.14);
    REQUIRE(pi < 3.142);
}
