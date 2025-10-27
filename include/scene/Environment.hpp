#pragma once
#include <threepp/threepp.hpp>
#include <memory>

// EnvironmentConfig
// ------------------
// Minimal set of parameters used by the static environment generator.
// This is kept for legacy/simple scenes; the runtime uses TerrainStreamer
// for dynamic generation. These values drive ground size, road shape, and
// the presence and density of buildings/trees.
struct EnvironmentConfig {
    float groundSize = 400.f;      // width/height of square ground plane
    float roadWidth  = 14.f;       // road ribbon width
    float sidewalkWidth = 2.5f;    // sidewalk width on each side of the road

    // Curved road shape parameters
    bool  curved          = true;  // enable curved road (always true in current impl)
    float curveAmp        = 6.f;   // sine amplitude for road centerline offset
    float curveFreq       = 0.015f;// sine frequency along Z
    float roadSegment     = 8.f;   // sampling step for tessellation

    // Buildings placement: toggle and rough count range
    bool  addBuildings  = true;
    int   minBuildingsPerCell = 1;
    int   maxBuildingsPerCell = 4;

    // Trees placement: toggle and total count across the map
    bool  addTrees      = true;
    int   treeCount     = 300;
};

// Build and attach a default environment to a scene using default config.
void applyEnvironment(threepp::Scene& scene);

// Build and attach an environment using a provided config.
void applyEnvironment(threepp::Scene& scene, const EnvironmentConfig& cfg);

// Create (but do not attach) an environment Group based on cfg.
std::shared_ptr<threepp::Group> createEnvironment(const EnvironmentConfig& cfg);
