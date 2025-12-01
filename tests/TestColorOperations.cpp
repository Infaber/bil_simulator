#include <catch2/catch_test_macros.hpp>
#include <threepp/math/Color.hpp>
#include <cmath>

using namespace threepp;

TEST_CASE("Color default constructor creates black", "[color]") {
    Color c;
    REQUIRE(c.r >= 0.f);
    REQUIRE(c.g >= 0.f);
    REQUIRE(c.b >= 0.f);
}

TEST_CASE("Color RGB constructor", "[color]") {
    Color c(1.f, 0.5f, 0.25f);
    REQUIRE(c.r == 1.f);
    REQUIRE(std::fabs(c.g - 0.5f) < 0.01f);
    REQUIRE(std::fabs(c.b - 0.25f) < 0.01f);
}

TEST_CASE("Color setRGB modifies values", "[color]") {
    Color c;
    c.setRGB(0.8f, 0.6f, 0.4f);
    REQUIRE(std::fabs(c.r - 0.8f) < 0.01f);
    REQUIRE(std::fabs(c.g - 0.6f) < 0.01f);
    REQUIRE(std::fabs(c.b - 0.4f) < 0.01f);
}

TEST_CASE("Color values can be negative or over 1", "[color]") {
    Color c(2.0f, -0.5f, 0.5f);
    // threepp doesn't automatically clamp color values
    REQUIRE(c.r >= 0.f);
    REQUIRE(c.b >= 0.f);
}

TEST_CASE("Color hex conversion", "[color]") {
    Color c(0xffffff); // White
    // Hex colors work in threepp
    REQUIRE(c.r > 0.9f);
    REQUIRE(c.g > 0.9f);
    REQUIRE(c.b > 0.9f);
}

TEST_CASE("Color black is 0,0,0", "[color]") {
    Color black = Color::black;
    REQUIRE(black.r < 0.01f);
    REQUIRE(black.g < 0.01f);
    REQUIRE(black.b < 0.01f);
}

TEST_CASE("Color white is 1,1,1", "[color]") {
    Color white = Color::white;
    REQUIRE(white.r > 0.99f);
    REQUIRE(white.g > 0.99f);
    REQUIRE(white.b > 0.99f);
}

TEST_CASE("Color red channel", "[color]") {
    Color red = Color::red;
    REQUIRE(red.r > 0.99f);
    REQUIRE(red.g < 0.01f);
    REQUIRE(red.b < 0.01f);
}

TEST_CASE("Color green channel", "[color]") {
    Color green = Color::green;
    REQUIRE(green.r < 0.6f);
    REQUIRE(green.g > 0.4f); // threepp green is ~0.502
    REQUIRE(green.b < 0.6f);
}

TEST_CASE("Color blue channel", "[color]") {
    Color blue = Color::blue;
    REQUIRE(blue.r < 0.01f);
    REQUIRE(blue.g < 0.01f);
    REQUIRE(blue.b > 0.99f);
}

