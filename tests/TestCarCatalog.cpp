#include <catch2/catch_test_macros.hpp>
#include "game/CarCatalog.hpp"

TEST_CASE("CarCatalog is prebuilt and non-empty", "[CarCatalog]") {
    const auto& cats = CarCatalog::all();
    REQUIRE_FALSE(cats.empty());
    // Spot-check a couple of expected entries
    REQUIRE(cats.size() >= 3);
    CHECK(cats[0].name.find("Aventador") != std::string::npos);
}

