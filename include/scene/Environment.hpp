#pragma once
#include <threepp/threepp.hpp>
#include <memory>

// Configuration for procedural environment generation
struct EnvironmentConfig {
    float groundSize = 400.f;      // overall size of ground plane (square)
    float roadWidth  = 12.f;       // width of each road
    int   gridCount  = 3;          // number of roads in each direction (odd recommended)
    float margin     = 30.f;       // margin from ground edge when drawing roads

    // Curved roads
    bool  curved          = true;  // enable meandering roads
    float curveAmp        = 6.f;   // base amplitude of waviness (units)
    float curveFreq       = 0.015f;// base frequency (cycles per unit)
    float roadSegment     = 8.f;   // segment length for tessellating roads

    // Lane markings
    bool  addMarkings   = true;    // tip: set false when curved for a cleaner look (can be added later)
    float stripeLength  = 3.5f;
    float stripeGap     = 6.5f;   // dash spacing
    float stripeWidth   = 0.4f;   // thin stripe width

    // Buildings
    bool  addBuildings  = true;
    // Per-cell building count range
    int   minBuildingsPerCell = 1;
    int   maxBuildingsPerCell = 4;
    float minW = 8.f, maxW = 16.f; // building footprint size range (width)
    float minD = 8.f, maxD = 16.f; // (depth)
    float minH = 10.f, maxH = 30.f;// (height)

    // Trees
    bool  addTrees      = true;
    int   treeCount     = 150;     // total number of trees over the map
    float treeClearance = 6.f;     // distance from road edges to keep trees away
    float treeMinH      = 4.f, treeMaxH = 8.f;   // overall height
    float crownMin      = 2.f, crownMax = 4.f;   // crown height/width base

    // Random seed; if 0, a random_device-based seed will be used
    unsigned int seed = 0u;
};

// Default environment: keeps backwards compatibility
void applyEnvironment(threepp::Scene& scene);

// Procedural environment with configuration: keeps backwards compatibility
void applyEnvironment(threepp::Scene& scene, const EnvironmentConfig& cfg);

// Factory: build and return a Group containing the generated environment
std::shared_ptr<threepp::Group> createEnvironment(const EnvironmentConfig& cfg);
