#pragma once
#include <memory>
#include <vector>
#include <threepp/threepp.hpp>

class RoadGenerator {
public:
    struct RoadMaterials {
        std::shared_ptr<threepp::MeshPhongMaterial> road, sidewalk, curbSide;
    };

    explicit RoadGenerator(RoadMaterials materials);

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

    void createLaneMarkings(
        threepp::Group& parent,
        const std::vector<threepp::Vector3>& centerline,
        float roadHeight
    );
};
