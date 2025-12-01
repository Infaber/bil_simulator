#include <catch2/catch_test_macros.hpp>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

TEST_CASE("M_PI is approximately 3.14159", "[constants]") {
    REQUIRE(std::fabs(M_PI - 3.14159) < 0.001);
}

TEST_CASE("2*PI is approximately 6.28318", "[constants]") {
    REQUIRE(std::fabs(2.0 * M_PI - 6.28318) < 0.001);
}

TEST_CASE("PI/2 is approximately 1.5708", "[constants]") {
    REQUIRE(std::fabs(M_PI / 2.0 - 1.5708) < 0.001);
}

TEST_CASE("PI/4 is approximately 0.7854", "[constants]") {
    REQUIRE(std::fabs(M_PI / 4.0 - 0.7854) < 0.001);
}

TEST_CASE("Radians to degrees conversion", "[constants]") {
    const double rad2deg = 180.0 / M_PI;
    REQUIRE(std::fabs(M_PI * rad2deg - 180.0) < 0.001);
    REQUIRE(std::fabs((M_PI / 2.0) * rad2deg - 90.0) < 0.001);
}

TEST_CASE("Degrees to radians conversion", "[constants]") {
    const double deg2rad = M_PI / 180.0;
    REQUIRE(std::fabs(180.0 * deg2rad - M_PI) < 0.001);
    REQUIRE(std::fabs(90.0 * deg2rad - M_PI / 2.0) < 0.001);
}

