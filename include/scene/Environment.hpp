#pragma once
#include <threepp/threepp.hpp>
#include <memory>

// EnvironmentConfig
// -----------------
// Configuration parameters for procedurally generated environment.
// Controls terrain size, road geometry, and prop placement.
//
// Used by:
//   - TerrainStreamer: chunk generation and content placement
//   - PhysicsWorld: height calculation for curbs/sidewalks
struct EnvironmentConfig {
    // Terrain Dimensions
    float groundSize = 400.f;       ///< Width/depth of world in meters
    float roadWidth = 14.f;         ///< Road surface width in meters

    // Road Features
    float curbHeight = 0.20f;       ///< Curb elevation in meters
    float curbWidth = 0.50f;        ///< Curb top surface width in meters
    float sidewalkWidth = 2.50f;    ///< Sidewalk width beyond curb

    // Road Curvature (sine wave along Z-axis)
    bool curved = true;             ///< Enable curved road (currently always on)
    float curveAmp = 6.f;           ///< Lateral amplitude of road curves
    float curveFreq = 0.015f;       ///< Frequency of curves (cycles per meter)
    float roadSegment = 8.f;        ///< Distance between road vertices (tessellation)

    // Building Placement
    bool addBuildings = true;       ///< Enable building generation
    int minBuildingsPerCell = 1;    ///< Minimum buildings per chunk side
    int maxBuildingsPerCell = 4;    ///< Maximum buildings per chunk side

    // Tree Placement
    bool addTrees = true;           ///< Enable tree generation
    int treeCount = 300;            ///< Target tree density across world
};
