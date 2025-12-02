#pragma once
#include <threepp/threepp.hpp>
#include <memory>
#include <vector>
#include <random>

struct CoinItem {
    threepp::Vector3 position{};
    std::shared_ptr<threepp::Object3D> mesh;
    float initialY{}, animTime{};
    bool collected{};
};

class CoinManager {
public:
    explicit CoinManager(threepp::Scene& scene);
    ~CoinManager(); // Ensure meshes are removed on shutdown
    void update(const threepp::Vector3& carPos, float dt);
    void spawnCoin(const threepp::Vector3& pos);
    void spawnRandomCoin(float roadZ, float roadCenterX);
    void reset();
    [[nodiscard]] int coinCount() const { return coinCount_; }

private:
    threepp::Scene& scene_;
    std::vector<CoinItem> coins_;
    std::mt19937 rng_;
    int coinCount_{};
    std::shared_ptr<threepp::Object3D> loadCoinModel();
};
