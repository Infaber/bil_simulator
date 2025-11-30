#include <catch2/catch_test_macros.hpp>
#include "game/CarSpec.hpp"

TEST_CASE("CarSpec default scale", "[CarSpec]") {
    CarSpec spec;
    REQUIRE(spec.scale > 0.f);
}
