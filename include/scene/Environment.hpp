#pragma once
#include <threepp/threepp.hpp>

struct EnvironmentConfig {
    float groundSize{400.f}, roadWidth{14.f}, curbHeight{0.2f}, curbWidth{0.5f}, sidewalkWidth{2.5f};
    bool curved{true};
    float curveAmp{6.f}, curveFreq{0.015f}, roadSegment{8.f};
    bool addBuildings{true}, addTrees{true}, addGrass{true};
    int minBuildingsPerCell{1}, maxBuildingsPerCell{4}, treeCount{300}, grassStrandsPerChunk{35};
    float treeTargetHeight{16.f}, buildingTargetHeight{18.f}, grassTargetHeight{1.2f};
};
