#include "game/HUDManager.hpp"
#include <threepp/objects/HUD.hpp>
#include <threepp/objects/Text.hpp>
#include <threepp/loaders/FontLoader.hpp>
#include <threepp/loaders/TextureLoader.hpp>

using namespace threepp;

void HUDManager::init(const std::string& assetRoot, int width, int height) {
    hudW_ = width; hudH_ = height; pixelScale_ = 1.f;
    hud_ = std::make_unique<HUD>(std::pair<int,int>{width,height});

    auto font = FontLoader().defaultFont();  // Load embedded font

    // Coin counter (top center, gold color)
    TextGeometry::Options coinOpts(font, 28.f, 3);
    coinText_ = Text2D::create(coinOpts, "0"); coinText_->setColor(Color::gold);
    hud_->add(coinText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::TOP)
                         .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                         .setNormalizedPosition({0.5f,1.f}).setMargin({30,14}));

    // Health display (top left, light green)
    TextGeometry::Options healthOpts(font, 24.f, 3);
    healthText_ = Text2D::create(healthOpts, "HP: 100"); healthText_->setColor(Color(0x90EE90));
    hud_->add(healthText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::TOP)
                          .setHorizontalAlignment(HUD::HorizontalAlignment::LEFT)
                          .setNormalizedPosition({0.f,1.f}).setMargin({12,10}));

    // Victory text (center, yellow, hidden initially)
    TextGeometry::Options victoryOpts(font, 84.f, 8);
    victoryText_ = Text2D::create(victoryOpts, "VICTORY!"); victoryText_->setColor(Color::yellow);
    hud_->add(victoryText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::CENTER)
                           .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                           .setNormalizedPosition({0.5f,0.85f}));
    victoryText_->visible = false;

    // Game Over text (center, red, hidden initially)
    TextGeometry::Options goOpts(font, 72.f, 8);
    gameOverText_ = Text2D::create(goOpts, "GAME OVER\nOut of health");
    gameOverText_->setColor(Color::red);
    hud_->add(gameOverText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::CENTER)
                             .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                             .setNormalizedPosition({0.5f,0.85f}));
    gameOverText_->visible = false;

    // Restart hint (under game over text)
    TextGeometry::Options restartOpts(font, 28.f, 3);
    restartText_ = Text2D::create(restartOpts, "Press R to restart");
    restartText_->setColor(Color::white);
    hud_->add(restartText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::CENTER)
                              .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                              .setNormalizedPosition({0.5f,0.20f}));
    restartText_->visible = false;

    // Coin icon (next to coin counter)
    try {
        auto coinTex = TextureLoader().load(assetRoot + "/assets/coin/CoinPic.png");
        if (coinTex) {
            auto iconGeo = PlaneGeometry::create(48.f, 48.f);
            auto iconMat = MeshBasicMaterial::create(); iconMat->map = coinTex; iconMat->transparent = true;
            coinIcon_ = Mesh::create(iconGeo, iconMat);
            hud_->add(*coinIcon_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::TOP)
                                  .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                                  .setNormalizedPosition({0.5f,1.f}).setMargin({-30,8}));
        }
    } catch (...) {}

    // Speed text (bottom-left)
    TextGeometry::Options speedOpts(font, 20.f, 3);
    speedText_ = Text2D::create(speedOpts, "0 km/h"); speedText_->setColor(Color::white);
    hud_->add(speedText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::BOTTOM)
                               .setHorizontalAlignment(HUD::HorizontalAlignment::LEFT)
                               .setNormalizedPosition({0.f,0.f}).setMargin({12,12}));

    // Damage indicator (middle)
    TextGeometry::Options dmgOpts(font, 22.f, 3);
    damageText_ = Text2D::create(dmgOpts, ""); damageText_->setColor(Color::red); damageText_->visible = false;
    hud_->add(damageText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::CENTER)
                               .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                               .setNormalizedPosition({0.5f,0.6f}).setMargin({0,0}));

    lastCoin_ = -1; lastHealth_ = -1; victoryVisible_ = false; gameOverVisible_ = false;
}

void HUDManager::resize(int width, int height) {
    hudW_ = width; hudH_ = height;
    if (hud_) hud_->setSize({width,height});
}

void HUDManager::setBackingScale(float s) {
    pixelScale_ = (s > 0.f ? s : 1.f);
}

void HUDManager::setCoinCount(int count) {
    if (count != lastCoin_) { lastCoin_ = count; updateCoin(); }
}

void HUDManager::setHealth(int hp) {
    if (hp != lastHealth_) { lastHealth_ = hp; updateHealth(); }
}

void HUDManager::setSpeed(float mps) { // convert to km/h
    float kmh = mps * 3.6f;
    if (std::fabs(kmh - lastSpeed_) > 0.25f) { lastSpeed_ = kmh; updateSpeed(); }
}

void HUDManager::reportDamage(float dmg) {
    if (dmg <= 0.f) return; lastDamage_ = dmg; damageTimer_ = 1.5f; updateDamage(); }

void HUDManager::showVictory() {
    if (!victoryVisible_) { victoryVisible_ = true; updateVictory(); }
}

void HUDManager::showGameOver() {
    if (gameOverVisible_) return;
    gameOverVisible_ = true;
    // Only show game-over texts; black overlay removed
    if (gameOverText_) { gameOverText_->visible = true; if (hud_) hud_->needsUpdate(*gameOverText_); }
    if (restartText_) { restartText_->visible = true; if (hud_) hud_->needsUpdate(*restartText_); }
    // Hide regular HUD elements
    if (coinText_) { coinText_->visible = false; hud_->needsUpdate(*coinText_); }
    if (healthText_) { healthText_->visible = false; hud_->needsUpdate(*healthText_); }
    if (speedText_) { speedText_->visible = false; hud_->needsUpdate(*speedText_); }
    if (damageText_) { damageText_->visible = false; hud_->needsUpdate(*damageText_); }
    if (coinIcon_) { coinIcon_->visible = false; hud_->needsUpdate(*coinIcon_); }
    if (victoryText_) { victoryText_->visible = false; hud_->needsUpdate(*victoryText_); }
}

void HUDManager::reset() {
    lastCoin_ = -1; lastHealth_ = -1; victoryVisible_ = false; gameOverVisible_ = false;
    // Restore regular HUD elements
    if (coinText_) { coinText_->setText("0"); coinText_->visible = true; }
    if (healthText_) { healthText_->setText("HP: 100"); healthText_->visible = true; }
    if (victoryText_) victoryText_->visible = false;
    if (gameOverText_) gameOverText_->visible = false;
    if (restartText_) restartText_->visible = false;
    if (overlay_) overlay_->visible = false;
    if (speedText_) speedText_->visible = true;
    if (damageText_) damageText_->visible = false;
    if (coinIcon_) coinIcon_->visible = true;
    if (hud_) {
        if (coinText_) hud_->needsUpdate(*coinText_);
        if (healthText_) hud_->needsUpdate(*healthText_);
        if (victoryText_) hud_->needsUpdate(*victoryText_);
        if (gameOverText_) hud_->needsUpdate(*gameOverText_);
        if (restartText_) hud_->needsUpdate(*restartText_);
        if (overlay_) hud_->needsUpdate(*overlay_);
        if (coinIcon_) hud_->needsUpdate(*coinIcon_);
        if (speedText_) hud_->needsUpdate(*speedText_);
    }
}

void HUDManager::tick(float dt) {
    if (damageTimer_ > 0.f) {
        damageTimer_ -= dt;
        if (damageTimer_ <= 0.f) { damageTimer_ = 0.f; if (damageText_) { damageText_->visible = false; if (hud_) hud_->needsUpdate(*damageText_); } }
    }
}

void HUDManager::updateCoin() {
    if (coinText_) {
        coinText_->setText(std::to_string(lastCoin_));
        if (hud_) hud_->needsUpdate(*coinText_);
    }
}

void HUDManager::updateHealth() {
    if (healthText_) {
        healthText_->setText(std::string("HP: ") + std::to_string(lastHealth_));
        if (hud_) hud_->needsUpdate(*healthText_);
    }
}

void HUDManager::updateSpeed() {
    if (speedText_) { char buf[32]; std::snprintf(buf, sizeof(buf), "%3.0f km/h", lastSpeed_); speedText_->setText(buf); if (hud_) hud_->needsUpdate(*speedText_); }
}

void HUDManager::updateDamage() {
    if (damageText_) {
        char buf[32]; std::snprintf(buf, sizeof(buf), "-%.0f HP", lastDamage_);
        damageText_->setText(buf); damageText_->visible = true; if (hud_) hud_->needsUpdate(*damageText_);
    }
}

void HUDManager::updateVictory() {
    if (victoryText_) {
        victoryText_->visible = victoryVisible_;
        if (hud_) hud_->needsUpdate(*victoryText_);
    }
}

void HUDManager::updateGameOver() {
    // Not used anymore; logic moved into showGameOver for hiding other elements.
}

void HUDManager::render(GLRenderer& renderer) {
    if (!hud_) return;
    const bool prevAutoClear = renderer.autoClear, prevAutoClearColor = renderer.autoClearColor;
    renderer.autoClear = renderer.autoClearColor = false;
    hud_->apply(renderer);
    renderer.autoClearColor = prevAutoClearColor; renderer.autoClear = prevAutoClear;
}
