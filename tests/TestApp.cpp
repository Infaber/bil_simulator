#include <catch2/catch_test_macros.hpp>
#include "App.hpp"

TEST_CASE("App can be constructed", "[App]") {
    App app;
    // Her kan du legge til flere tester for App
    REQUIRE(true); // Sjekker bare at konstruksjon ikke feiler
}

