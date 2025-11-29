#pragma once

#include <threepp/threepp.hpp>
#include <memory>
#include <vector>
#include <random>

struct CoinItem {
    threepp::Vector3 position{};
    std::shared_ptr<threepp::Object3D> mesh;
    float initialY{0.f};
    float animTime{0.f};
    bool collected{false};
};

class CoinManager {
public:
    explicit CoinManager(threepp::Scene& scene);
    void update(const threepp::Vector3& carPosition, float dt);
    void spawnCoin(const threepp::Vector3& position);
    void spawnRandomCoin(float roadZ, float roadCenterX);
    [[nodiscard]] int coinCount() const { return coinCount_; }
    void resetCount() { coinCount_ = 0; }
private:
    threepp::Scene& scene_;
    std::vector<CoinItem> coins_;
    std::mt19937 rng_;
    int coinCount_{0};
    std::shared_ptr<threepp::Object3D> loadCoinModel();
};
