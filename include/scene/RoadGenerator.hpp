#pragma once

#include <memory>
#include <vector>
#include <threepp/threepp.hpp>

// RoadGenerator
// -------------
// Generates complete road geometry including the main surface, raised curbs,
// vertical curb faces, and sidewalks along a curved centerline path.
//
// Features:
//   - Smooth ribbon tessellation following a curved path
//   - Perpendicular offsets for multi-lane support
//   - Proper UV mapping for texture tiling
//   - Separate materials for road, sidewalk, and curb surfaces
//
// Usage:
//   1. Create with RoadMaterials struct containing road/sidewalk/curb materials
//   2. Call generateRoad() with a centerline and dimensions
//   3. All meshes are added to the provided parent group
class RoadGenerator {
public:
    struct RoadMaterials {
        std::shared_ptr<threepp::MeshPhongMaterial> road;
        std::shared_ptr<threepp::MeshPhongMaterial> sidewalk;
        std::shared_ptr<threepp::MeshPhongMaterial> curbSide;
    };

    RoadGenerator(RoadMaterials materials);

    // Generate a complete road segment (road + curbs + sidewalks)
    void generateRoad(
        threepp::Group& parent,
        const std::vector<threepp::Vector3>& centerline,
        float roadWidth,
        float curbWidth,
        float curbHeight,
        float sidewalkWidth
    );

private:
    RoadMaterials materials_;

    std::shared_ptr<threepp::Mesh> createRoadRibbon(
        const std::vector<threepp::Vector3>& centers,
        float width,
        const std::shared_ptr<threepp::MeshPhongMaterial>& material
    );

    std::shared_ptr<threepp::Mesh> createVerticalWall(
        const std::vector<threepp::Vector3>& centers,
        float y0, float y1,
        const std::shared_ptr<threepp::MeshPhongMaterial>& material,
        int sideSign
    );

    std::vector<threepp::Vector3> computeTangents(const std::vector<threepp::Vector3>& centers);

    // Create dashed lane markings along the centerline
    void createLaneMarkings(
        threepp::Group& parent,
        const std::vector<threepp::Vector3>& centerline,
        float roadHeight
    );
};

