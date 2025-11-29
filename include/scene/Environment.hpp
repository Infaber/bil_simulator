#pragma once
#include <threepp/threepp.hpp>

struct EnvironmentConfig {
    float groundSize = 400.f;
    float roadWidth = 14.f;
    float curbHeight = 0.20f;
    float curbWidth = 0.50f;
    float sidewalkWidth = 2.50f;
    bool curved = true;
    float curveAmp = 6.f;
    float curveFreq = 0.015f;
    float roadSegment = 8.f;
    bool addBuildings = true; int minBuildingsPerCell = 1; int maxBuildingsPerCell = 4;
    bool addTrees = true; int treeCount = 300; float treeTargetHeight = 16.f;
    float buildingTargetHeight = 18.f;
    bool addGrass = true; int grassStrandsPerChunk = 35; float grassTargetHeight = 1.2f;
};
