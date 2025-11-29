#pragma once

#include "scene/Environment.hpp"
#include <threepp/threepp.hpp>
#include <random>
#include <memory>
#include <vector>

class PropPlacer {
public:
    struct SharedResources {
        std::shared_ptr<threepp::BufferGeometry> boxGeom, cylinderGeom, sphereGeom;
        std::shared_ptr<threepp::MeshPhongMaterial> trunkMat, leafMat;
        std::vector<std::shared_ptr<threepp::MeshPhongMaterial>> buildingMats;
    };
    explicit PropPlacer(SharedResources resources);
    void placeBuildings(threepp::Group& parent,const EnvironmentConfig& cfg,std::mt19937& rng,float z0,float z1,float worldHalfWidth);
    void placeTrees(threepp::Group& parent,const EnvironmentConfig& cfg,std::mt19937& rng,float z0,float z1,float worldHalfWidth);
    void placeGrassStrands(threepp::Group& parent,const EnvironmentConfig& cfg,std::mt19937& rng,float z0,float z1,float worldHalfWidth);
private:
    SharedResources resources_;
    std::shared_ptr<threepp::Group> treePrefab_; float treePrefabBaseScale_{1.f};
    std::shared_ptr<threepp::Group> buildingPrefab_; float buildingPrefabBaseScale_{1.f};
    std::shared_ptr<threepp::Group> grassPrefab_; float grassPrefabBaseScale_{1.f};
};
