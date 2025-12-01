#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

TEST_CASE("std::abs returns absolute value", "[math]") {
    REQUIRE(std::abs(-5) == 5);
    REQUIRE(std::abs(5) == 5);
    REQUIRE(std::abs(0) == 0);
}

TEST_CASE("std::abs handles floating point", "[math]") {
    REQUIRE(std::fabs(-3.14f) > 3.13f);
    REQUIRE(std::fabs(-3.14f) < 3.15f);
}

TEST_CASE("std::min returns smaller value", "[math]") {
    REQUIRE(std::min(5, 10) == 5);
    REQUIRE(std::min(10, 5) == 5);
    REQUIRE(std::min(-5, 5) == -5);
}

TEST_CASE("std::max returns larger value", "[math]") {
    REQUIRE(std::max(5, 10) == 10);
    REQUIRE(std::max(10, 5) == 10);
    REQUIRE(std::max(-5, 5) == 5);
}

TEST_CASE("std::clamp constrains value to range", "[math]") {
    REQUIRE(std::clamp(5, 0, 10) == 5);
    REQUIRE(std::clamp(-5, 0, 10) == 0);
    REQUIRE(std::clamp(15, 0, 10) == 10);
}

TEST_CASE("std::sin produces values in range [-1, 1]", "[math]") {
    REQUIRE(std::sin(0.0) == 0.0);
    REQUIRE(std::fabs(std::sin(M_PI / 2.0)) < 1.001);
    REQUIRE(std::fabs(std::sin(M_PI / 2.0)) > 0.999);
}

TEST_CASE("std::cos produces values in range [-1, 1]", "[math]") {
    REQUIRE(std::fabs(std::cos(0.0) - 1.0) < 0.001);
    REQUIRE(std::fabs(std::cos(M_PI) - (-1.0)) < 0.001);
}

TEST_CASE("std::sqrt produces correct results", "[math]") {
    REQUIRE(std::sqrt(4.0) == 2.0);
    REQUIRE(std::sqrt(9.0) == 3.0);
    REQUIRE(std::fabs(std::sqrt(2.0) - 1.414) < 0.001);
}

TEST_CASE("std::pow raises to power", "[math]") {
    REQUIRE(std::pow(2.0, 3.0) == 8.0);
    REQUIRE(std::pow(10.0, 2.0) == 100.0);
    REQUIRE(std::pow(5.0, 0.0) == 1.0);
}

TEST_CASE("std::atan2 computes angle correctly", "[math]") {
    REQUIRE(std::atan2(0.0, 1.0) == 0.0);
    REQUIRE(std::fabs(std::atan2(1.0, 0.0) - M_PI/2.0) < 0.001);
}

