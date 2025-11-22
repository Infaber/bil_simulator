#include <catch2/catch_test_macros.hpp>
#include "App.hpp"

TEST_CASE("App constructs and destroys cleanly", "[App]") {
    REQUIRE_NOTHROW(App());
}

