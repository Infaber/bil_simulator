#pragma once
#include <threepp/threepp.hpp>
#include <memory>

// EnvironmentConfig
// ------------------
// Minimal set of parameters used by the dynamic environment streamer and physics height profile.
// Drives ground size, road shape, and the presence/density of buildings/trees.
struct EnvironmentConfig {
    float groundSize = 400.f;      // width/height of square ground plane
    float roadWidth  = 14.f;       // road ribbon width
    float sidewalkWidth = 2.5f;    // sidewalk width on each side of the road

    // Streetscape
    float curbHeight   = 0.20f;    // curb height in meters
    float curbWidth    = 0.50f;    // curb (top) width in meters
    float sidewalkWidth = 2.50f;   // sidewalk width beyond curb on each side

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
