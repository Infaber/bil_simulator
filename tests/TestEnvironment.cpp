#include <catch2/catch_test_macros.hpp>
#include "scene/Environment.hpp"
TEST_CASE("Environment road width", "[Environment]") { EnvironmentConfig cfg; REQUIRE(cfg.roadWidth == Approx(14.f)); }

