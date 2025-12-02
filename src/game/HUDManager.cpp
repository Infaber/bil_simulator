#include "game/HUDManager.hpp"
#include <threepp/objects/HUD.hpp>
#include <threepp/objects/Text.hpp>
#include <threepp/loaders/FontLoader.hpp>
#include <threepp/loaders/TextureLoader.hpp>
#include <cmath>

using namespace threepp;

/**
 * Initialize all HUD elements (coin counter, health, speed, game-over screens, etc.)
 * Uses threepp's HUD system to overlay 2D elements on top of the 3D scene.
 */
void HUDManager::init(const std::string& assetRoot, int width, int height) {
    hudW_ = width; hudH_ = height; pixelScale_ = 1.f;
    hud_ = std::make_unique<HUD>(std::pair<int,int>{width,height});

    auto font = FontLoader().defaultFont();  // Embedded font (no file loading needed)

    // Coin counter
    // Font size 28, extrusion depth 3 for slight 3D effect
    TextGeometry::Options coinOpts(font, 28.f, 3);
    coinText_ = Text2D::create(coinOpts, "0"); coinText_->setColor(Color::gold);
    // Normalized position {0.5, 1.0} = center-top, margin offsets from that anchor
    hud_->add(coinText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::TOP)
                         .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                         .setNormalizedPosition({0.5f,1.f}).setMargin({30,14}));

    // Health display
    TextGeometry::Options healthOpts(font, 24.f, 3);
    healthText_ = Text2D::create(healthOpts, "HP: 100"); healthText_->setColor(Color(0x90EE90));
    hud_->add(healthText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::TOP)
                          .setHorizontalAlignment(HUD::HorizontalAlignment::LEFT)
                          .setNormalizedPosition({0.f,1.f}).setMargin({12,10}));

    // Victory text
    TextGeometry::Options victoryOpts(font, 84.f, 8);
    victoryText_ = Text2D::create(victoryOpts, "VICTORY!"); victoryText_->setColor(Color::yellow);
    hud_->add(victoryText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::CENTER)
                           .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                           .setNormalizedPosition({0.5f,0.85f}));
    victoryText_->visible = false;

    // Game Over text
    TextGeometry::Options goOpts(font, 72.f, 8);
    gameOverText_ = Text2D::create(goOpts, "GAME OVER\nOut of health");
    gameOverText_->setColor(Color::red);
    hud_->add(gameOverText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::CENTER)
                             .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                             .setNormalizedPosition({0.5f,0.85f}));
    gameOverText_->visible = false;

    // Restart hint
    TextGeometry::Options restartOpts(font, 28.f, 3);
    restartText_ = Text2D::create(restartOpts, "Press R to restart");
    restartText_->setColor(Color::white);
    hud_->add(restartText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::CENTER)
                              .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                              .setNormalizedPosition({0.5f,0.20f}));
    restartText_->visible = false;

    // Coin icon
    try {
        auto coinTex = TextureLoader().load(assetRoot + "/assets/coin/CoinPic.png");
        if (coinTex) {
            auto iconGeo = PlaneGeometry::create(48.f, 48.f);
            auto iconMat = MeshBasicMaterial::create(); iconMat->map = coinTex; iconMat->transparent = true;
            coinIcon_ = Mesh::create(iconGeo, iconMat);
            // Negative margin offsets left from center
            hud_->add(*coinIcon_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::TOP)
                                  .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                                  .setNormalizedPosition({0.5f,1.f}).setMargin({-30,8}));
        }
    } catch (...) {}  // Silently ignore if texture fails to load

    // Speedometer
    TextGeometry::Options speedOpts(font, 20.f, 3);
    speedText_ = Text2D::create(speedOpts, "0 km/h"); speedText_->setColor(Color::white);
    hud_->add(speedText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::BOTTOM)
                               .setHorizontalAlignment(HUD::HorizontalAlignment::LEFT)
                               .setNormalizedPosition({0.f,0.f}).setMargin({12,12}));

    // Damage indicator
    TextGeometry::Options dmgOpts(font, 22.f, 3);
    damageText_ = Text2D::create(dmgOpts, ""); damageText_->setColor(Color::red); damageText_->visible = false;
    hud_->add(damageText_, HUD::Options().setVerticalAlignment(HUD::VerticalAlignment::CENTER)
                               .setHorizontalAlignment(HUD::HorizontalAlignment::CENTER)
                               .setNormalizedPosition({0.5f,0.6f}).setMargin({0,0}));

    // Initialize tracking state
    lastCoin_ = -1; lastHealth_ = -1; victoryVisible_ = false; gameOverVisible_ = false;
}

// Called when window is resized
void HUDManager::resize(int width, int height) {
    hudW_ = width; hudH_ = height;
    if (hud_) hud_->setSize({width,height});
}

// Set pixel density for high-DPI displays (retina screens)
void HUDManager::setBackingScale(float s) {
    pixelScale_ = (s > 0.f ? s : 1.f);
}

// Update coin count
void HUDManager::setCoinCount(int count) {
    if (count != lastCoin_) { lastCoin_ = count; updateCoin(); }
}

// Update health display
void HUDManager::setHealth(int hp) {
    if (hp != lastHealth_) { lastHealth_ = hp; updateHealth(); }
}

// Update speedometer converts m/s to km/h
// Only updates if speed changed by >0.25 km/h
void HUDManager::setSpeed(float mps) {
    float kmh = mps * 3.6f;  // m/s * 3.6 = km/h
    if (std::fabs(kmh - lastSpeed_) > 0.25f) { lastSpeed_ = kmh; updateSpeed(); }
}

// damage indicator when car takes damage
void HUDManager::reportDamage(float dmg) {
    if (dmg <= 0.f) return;
    lastDamage_ = dmg;
    damageTimer_ = 1.5f;  // Display for 1.5 seconds
    updateDamage();
}

// Show victory screen (called when player collects enough coins)
void HUDManager::showVictory() {
    if (!victoryVisible_) { victoryVisible_ = true; updateVictory(); }
}

// Show game-over screen and hide regular HUD elements
void HUDManager::showGameOver() {
    if (gameOverVisible_) return;
    gameOverVisible_ = true;

    // Show game-over texts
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

// Reset HUD to initial state (called when restarting game via 'R' key)
void HUDManager::reset() {
    lastCoin_ = -1; lastHealth_ = -1; victoryVisible_ = false; gameOverVisible_ = false;

    // Restore regular HUD elements to default state
    if (coinText_) { coinText_->setText("0"); coinText_->visible = true; }
    if (healthText_) { healthText_->setText("HP: 100"); healthText_->visible = true; }
    if (victoryText_) victoryText_->visible = false;
    if (gameOverText_) gameOverText_->visible = false;
    if (restartText_) restartText_->visible = false;
    if (overlay_) overlay_->visible = false;
    if (speedText_) speedText_->visible = true;
    if (damageText_) damageText_->visible = false;
    if (coinIcon_) coinIcon_->visible = true;

    // Notify HUD system that all elements need redraw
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

// Called every frame handles timed effects like damage indicator
void HUDManager::tick(float dt) {
    // Countdown damage indicator timer
    if (damageTimer_ > 0.f) {
        damageTimer_ -= dt;
        if (damageTimer_ <= 0.f) {
            damageTimer_ = 0.f;
            if (damageText_) {
                damageText_->visible = false;
                if (hud_) hud_->needsUpdate(*damageText_);
            }
        }
    }
}

// Internal update helpers modify text content and notify HUD system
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
    if (speedText_) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%3.0f km/h", lastSpeed_);
        speedText_->setText(buf);
        if (hud_) hud_->needsUpdate(*speedText_);
    }
}

void HUDManager::updateDamage() {
    if (damageText_) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "-%.0f HP", lastDamage_);
        damageText_->setText(buf);
        damageText_->visible = true;
        if (hud_) hud_->needsUpdate(*damageText_);
    }
}

void HUDManager::updateVictory() {
    if (victoryText_) {
        victoryText_->visible = victoryVisible_;
        if (hud_) hud_->needsUpdate(*victoryText_);
    }
}

void HUDManager::updateGameOver() {
    // Reserved for future game-over animations or effects
}

/**
 * Render HUD overlay on top of 3D scene.
 * Must disable autoClear to prevent erasing the 3D render underneath.
 */
void HUDManager::render(GLRenderer& renderer) {
    if (!hud_) return;

    // Save renderer state
    const bool prevAutoClear = renderer.autoClear, prevAutoClearColor = renderer.autoClearColor;

    // Disable clearing so HUD draws over 3D scene
    renderer.autoClear = renderer.autoClearColor = false;
    hud_->apply(renderer);

    // Restore renderer state for next frame
    renderer.autoClearColor = prevAutoClearColor;
    renderer.autoClear = prevAutoClear;
}
