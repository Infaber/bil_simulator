#include <catch2/catch_test_macros.hpp>
#include "scene/Environment.hpp"

TEST_CASE("EnvironmentConfig defaults in sane ranges", "[env]") {
    EnvironmentConfig cfg{};
    REQUIRE(cfg.roadWidth >= 0.f);
    REQUIRE(cfg.curveFreq >= 0.f);
}
