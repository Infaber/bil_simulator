#pragma once

#include <memory>
#include <string>

// Forward declarations
namespace threepp {
    class AudioListener;
    class PositionalAudio;
    class Object3D;
}

// EngineAudio
// -----------
// Manages car engine and crash sounds using threepp's audio system.
//
// Features:
//   - Idle sound: plays when not accelerating
//   - Acceleration sound: plays when throttle applied
//   - Crash sound: one-shot effect when colliding
//
// Usage:
//   1. Create with audio listener and car mesh
//   2. Call update() each frame with acceleration state
//   3. Call playCrash() when collision detected
class EngineAudio {
public:
    EngineAudio(std::shared_ptr<threepp::AudioListener> listener,
                std::shared_ptr<threepp::Object3D> carMesh);
    ~EngineAudio() = default;

    /// Update engine sound based on acceleration state
    void update(bool isAccelerating);

    /// Play crash sound effect (one-shot, plays over engine sound)
    void playCrash();

    /// Check if audio is properly initialized
    bool isInitialized() const { return idleAudio_ || accelAudio_; }

private:
    std::shared_ptr<threepp::AudioListener> listener_;
    std::shared_ptr<threepp::Object3D> carMesh_;

    std::shared_ptr<threepp::PositionalAudio> idleAudio_;
    std::shared_ptr<threepp::PositionalAudio> accelAudio_;
    std::shared_ptr<threepp::PositionalAudio> crashAudio_;

    bool currentlyAccelerating_{false};
    int debugCounter_{0};

    void loadAudioFiles();
    std::shared_ptr<threepp::PositionalAudio> createAudio(const std::string& path, float volume, bool loop);
};

