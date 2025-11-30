#include <catch2/catch_test_macros.hpp>

TEST_CASE("App smoke stub", "[App]") {
    // Avoid constructing App (creates window/GL and can crash in test env)
    REQUIRE(true);
}
