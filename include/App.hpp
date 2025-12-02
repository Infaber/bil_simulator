#pragma once
#include "Car.hpp"
#include "threepp/threepp.hpp"
#include "scene/Environment.hpp"
#include "physics/PhysicsWorld.hpp"
#include <memory>

class InputHandler; class CameraController; class TerrainStreamer; struct CarSpec;
class Sky; class WheelAnimator; class LineFollowerMode; class EngineAudio; class CoinManager;

#if __has_include(<threepp/audio/Audio.hpp>)
#include <threepp/audio/Audio.hpp>
#define THREEPP_AUDIO_AVAILABLE 1
#else
#define THREEPP_AUDIO_AVAILABLE 0
#endif

// Main game application
class App {
public:
    App();
    ~App();
    void run();

private:
    enum class AppState { Playing, Victory, GameOver };
    AppState state_{AppState::Playing};

    threepp::Canvas canvas_;
    threepp::GLRenderer renderer_;
    std::shared_ptr<threepp::Scene> scene_;
    std::shared_ptr<threepp::PerspectiveCamera> camera_;
    std::shared_ptr<threepp::Group> carMesh_, lights_;
    EnvironmentConfig envCfg_;
    CarInput input_;
    std::shared_ptr<InputHandler> inputHandler_;

    std::unique_ptr<CameraController> cameraController_;
    std::unique_ptr<TerrainStreamer> streamer_;
    std::unique_ptr<PhysicsWorld> physics_;
    std::unique_ptr<WheelAnimator> wheelAnimator_;
    std::unique_ptr<Sky> sky_;
    std::unique_ptr<class PowerupManager> powerupManager_;
    std::unique_ptr<LineFollowerMode> lineFollower_;
    std::unique_ptr<CoinManager> coinManager_;

    std::unique_ptr<class HUDManager> hudManager_;
    int health_{100}, indexFrameCounter_{}; int lastHealthHUD_{-1};
    float damageCooldown_{}; bool victoryShown_{}; int lastCoinCountHUD_{-1};
    float victoryElapsed_{0.f};
    float victoryCameraTimer_{0.f};
    int victoryCameraIndex_{0};
    bool resetting_{false};
    bool pendingReset_{false}; // Added pending reset flag

#if THREEPP_AUDIO_AVAILABLE
    std::shared_ptr<threepp::AudioListener> audioListener_;
    std::unique_ptr<EngineAudio> engineAudio_;
#endif

    void setupScene();
    void loadDefaultCar();
    void createCarFromSpec(const CarSpec& spec);
    void restartGame();
};
