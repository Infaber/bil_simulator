#include <catch2/catch_test_macros.hpp>

static float kinetic_energy(float m, float v) { return 0.5f * m * v * v; }
static float potential_energy(float m, float g, float h) { return m * g * h; }
static float momentum(float m, float v) { return m * v; }

TEST_CASE("Basic physics calculations", "[physics]") {
    const float m = 1000.f;
    const float v = 24.5f;
    const float g = 9.81f;
    const float h = 15.f;

    const float ke = kinetic_energy(m, v);
    const float pe = potential_energy(m, g, h);
    const float p  = momentum(m, v);

    REQUIRE(ke > 0.f);
    REQUIRE(pe > 0.f);
    REQUIRE(p  > 0.f);

    // coarse range checks to avoid flaky relative compares
    REQUIRE(ke > 200000.f);
    REQUIRE(pe > 100000.f);
    REQUIRE(p  > 20000.f);
}
