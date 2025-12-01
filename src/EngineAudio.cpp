#include "EngineAudio.hpp"
#include <threepp/audio/Audio.hpp>
#include <filesystem>

#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif

using namespace threepp;

namespace {
std::string findAudioFile(const std::vector<std::string>& candidates) {
    for (const auto& c : candidates) {
        std::string path = std::string(PROJECT_SOURCE_DIR) + c;
        if (std::filesystem::exists(path)) return path;
    }
    return "";
}
}

EngineAudio::EngineAudio(std::shared_ptr<AudioListener> listener, std::shared_ptr<Object3D> carMesh)
    : listener_(std::move(listener)), carMesh_(std::move(carMesh)) {
    if (!listener_ || !carMesh_) return;
    loadAudioFiles();
}

void EngineAudio::loadAudioFiles() {
    const std::string idlePath = findAudioFile({"/assets/sound/IdleEngine.wav","/assets/sound/idle engine.wav","/assets/sound/idle.wav"});
    const std::string accelPath = findAudioFile({"/assets/sound/accelerate.wav","/assets/sound/accel.wav"});
    const std::string crashPath = findAudioFile({"/assets/sound/CarCrash.wav","/assets/sound/crash.wav"});

    idleAudio_ = createAudio(idlePath, 1.0f, true);
    accelAudio_ = createAudio(accelPath, 0.9f, true);
    crashAudio_ = createAudio(crashPath, 1.0f, false);

    if (!idleAudio_ && accelAudio_) idleAudio_ = accelAudio_;
    if (idleAudio_) idleAudio_->play();
}

std::shared_ptr<PositionalAudio> EngineAudio::createAudio(const std::string& path, float volume, bool loop) {
    if (path.empty()) return nullptr;
    try {
        auto audio = std::make_shared<PositionalAudio>(*listener_, path);
        audio->setLooping(loop); audio->setVolume(volume); carMesh_->add(audio);
        return audio;
    } catch (...) { return nullptr; }
}

void EngineAudio::update(bool isAccelerating) {
    if (isAccelerating) {
        if (!currentlyAccelerating_) {
            if (idleAudio_ && idleAudio_ != accelAudio_) idleAudio_->stop();
            if (accelAudio_) accelAudio_->play();
            currentlyAccelerating_ = true;
        }
    } else {
        if (currentlyAccelerating_) {
            if (accelAudio_ && accelAudio_ != idleAudio_) accelAudio_->stop();
            if (idleAudio_) idleAudio_->play();
            currentlyAccelerating_ = false;
        }
        if (idleAudio_ && !idleAudio_->isPlaying()) idleAudio_->play();
    }
}

void EngineAudio::playCrash() {
    if (crashAudio_) { if (crashAudio_->isPlaying()) crashAudio_->stop(); crashAudio_->play(); }
}

