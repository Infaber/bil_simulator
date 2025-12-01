#pragma once
#include <memory>
#include <string>

namespace threepp { class AudioListener; class PositionalAudio; class Object3D; }

// Car engine & crash audio manager
class EngineAudio {
public:
    EngineAudio(std::shared_ptr<threepp::AudioListener> listener, std::shared_ptr<threepp::Object3D> carMesh);
    ~EngineAudio() = default;

    void update(bool isAccelerating);
    void playCrash();
    bool isInitialized() const { return idleAudio_ || accelAudio_; }

private:
    std::shared_ptr<threepp::AudioListener> listener_;
    std::shared_ptr<threepp::Object3D> carMesh_;
    std::shared_ptr<threepp::PositionalAudio> idleAudio_, accelAudio_, crashAudio_;
    bool currentlyAccelerating_{};

    void loadAudioFiles();
    std::shared_ptr<threepp::PositionalAudio> createAudio(const std::string& path, float volume, bool loop);
};
