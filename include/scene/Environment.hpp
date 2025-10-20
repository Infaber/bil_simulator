#pragma once
#include <threepp/threepp.hpp>
#include <memory>

// Configuration for environment generation
struct EnvironmentConfig {
    float groundSize = 400.f;      // overall size of ground plane (square)
    float roadWidth  = 14.f;       // width of each road

    // Curved roads
    bool  curved          = true;  // enable meandering roads
    float curveAmp        = 6.f;   // base amplitude of waviness (units)
    float curveFreq       = 0.015f;// base frequency (cycles per unit)
    float roadSegment     = 8.f;   // segment length for tessellating roads

    // Buildings
    bool  addBuildings  = true;
    // Per-cell building count range
    int   minBuildingsPerCell = 1;
    int   maxBuildingsPerCell = 4;

    // Trees
    bool  addTrees      = true;
    int   treeCount     = 300;     // total number of trees over the map
};

// Default environment: keeps backwards compatibility
void applyEnvironment(threepp::Scene& scene);

// Procedural environment with configuration: keeps backwards compatibility
void applyEnvironment(threepp::Scene& scene, const EnvironmentConfig& cfg);

// Factory: build and return a Group containing the generated environment
std::shared_ptr<threepp::Group> createEnvironment(const EnvironmentConfig& cfg);
