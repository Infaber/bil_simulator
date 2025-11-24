#pragma once

#include <threepp/threepp.hpp>
#include <memory>
#include <vector>
#include <random>

struct CoinItem {
    threepp::Vector3 position{};
    std::shared_ptr<threepp::Object3D> mesh; // use Object3D to allow Group from OBJ
    float initialY{0.f};
    float animTime{0.f};
    bool collected{false};
};

// CoinManager
// -----------
// Spawns rotating/bobbing coin pickups and handles proximity collection.
class CoinManager {
public:
    explicit CoinManager(threepp::Scene& scene);

    // Per-frame update: animate, follow world, and check for collection
    void update(const threepp::Vector3& carPosition, float dt);

    // Spawn a coin at a world position
    void spawnCoin(const threepp::Vector3& position);

    // Spawn a coin near road center at given Z and X
    void spawnRandomCoin(float roadZ, float roadCenterX);

    // Stats
    int coinCount() const { return coinCount_; }
    void resetCount() { coinCount_ = 0; }

private:
    threepp::Scene& scene_;
    std::vector<CoinItem> coins_;
    std::mt19937 rng_;

    int coinCount_{0};

    // Asset loading
    std::shared_ptr<threepp::Object3D> loadCoinModel();
};

