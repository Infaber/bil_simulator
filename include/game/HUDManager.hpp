#pragma once
#include <memory>
#include <string>
#include <threepp/threepp.hpp>

class HUDManager {
  public:
    HUDManager() = default;
    void init(const std::string& assetRoot, int width, int height);
    void resize(int width, int height);
    void setBackingScale(float s); // set device/backing pixel scale
    void setCoinCount(int count);
    void setHealth(int hp);
    void setSpeed(float mps); // speedometer
    void reportDamage(float dmg); // show recent damage
    void showVictory();
    void showGameOver(); // display game over overlay and text
    void reset();
    void tick(float dt); // fade damage indicator
    void render(threepp::GLRenderer& renderer);
  private:
    std::unique_ptr<threepp::HUD> hud_;
    std::shared_ptr<threepp::Text2D> coinText_, healthText_, victoryText_, speedText_, damageText_;
    std::shared_ptr<threepp::Text2D> gameOverText_;
    std::shared_ptr<threepp::Text2D> restartText_;
    std::shared_ptr<threepp::Mesh> coinIcon_;
    std::shared_ptr<threepp::Mesh> overlay_; // screen darkener
    int lastCoin_{-1}; int lastHealth_{-1};
    float lastSpeed_{-1.f};
    bool victoryVisible_{false};
    bool gameOverVisible_{false};
    float damageTimer_{0.f}; float lastDamage_{0.f};
    int hudW_{0}, hudH_{0};
    float pixelScale_{1.f};
    void updateCoin(); void updateHealth(); void updateVictory(); void updateSpeed(); void updateDamage();
    void updateGameOver();
};
