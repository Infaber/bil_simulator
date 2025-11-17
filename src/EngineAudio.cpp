#include "EngineAudio.hpp"
#include <threepp/audio/Audio.hpp>
#include <iostream>
#include <filesystem>
#include <vector>

#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR ""
#endif

using namespace threepp;

namespace {
    std::string findAudioFile(const std::vector<std::string>& candidates) {
        for (const auto& candidate : candidates) {
            std::string path = std::string(PROJECT_SOURCE_DIR) + candidate;
            if (std::filesystem::exists(path)) {
                return path;
            }
        }
        return "";
    }
}

EngineAudio::EngineAudio(std::shared_ptr<AudioListener> listener,
                         std::shared_ptr<Object3D> carMesh)
    : listener_(std::move(listener)), carMesh_(std::move(carMesh)) {

    if (!listener_ || !carMesh_) {
        std::cerr << "[EngineAudio] Invalid listener or car mesh!" << std::endl;
        return;
    }

    loadAudioFiles();
}

void EngineAudio::loadAudioFiles() {
    // Find audio files
    const std::string idlePath = findAudioFile({
        "/assets/sound/IdleEngine.wav",
        "/assets/sound/idle engine.wav",
        "/assets/sound/idle.wav"
    });

    const std::string accelPath = findAudioFile({
        "/assets/sound/accelerate.wav",
        "/assets/sound/accel.wav"
    });

    const std::string crashPath = findAudioFile({
        "/assets/sound/CarCrash.wav",
        "/assets/sound/crash.wav"
    });

    // Log findings
    if (idlePath.empty()) {
        std::cerr << "[EngineAudio] Idle sound not found" << std::endl;
    } else {
        std::cout << "[EngineAudio] Found idle: " << idlePath << std::endl;
    }

    if (accelPath.empty()) {
        std::cerr << "[EngineAudio] Acceleration sound not found" << std::endl;
    } else {
        std::cout << "[EngineAudio] Found accel: " << accelPath << std::endl;
    }

    if (crashPath.empty()) {
        std::cerr << "[EngineAudio] Crash sound not found" << std::endl;
    } else {
        std::cout << "[EngineAudio] Found crash: " << crashPath << std::endl;
    }

    // Create audio sources
    idleAudio_ = createAudio(idlePath, 1.0f, true);
    accelAudio_ = createAudio(accelPath, 0.9f, true);
    crashAudio_ = createAudio(crashPath, 1.0f, false); // one-shot, not looped

    // Fallback: use accel as idle if idle missing
    if (!idleAudio_ && accelAudio_) {
        idleAudio_ = accelAudio_;
        std::cout << "[EngineAudio] Using accel sound as idle fallback" << std::endl;
    }

    // Start idle engine sound
    if (idleAudio_) {
        idleAudio_->play();
        std::cout << "[EngineAudio] Idle engine started" << std::endl;
    } else {
        std::cerr << "[EngineAudio] No engine sounds available!" << std::endl;
    }
}

std::shared_ptr<PositionalAudio> EngineAudio::createAudio(const std::string& path,
                                                           float volume,
                                                           bool loop) {
    if (path.empty()) return nullptr;

    try {
        auto audio = std::make_shared<PositionalAudio>(*listener_, path);
        audio->setLooping(loop);
        audio->setVolume(volume);
        carMesh_->add(audio);
        std::cout << "[EngineAudio] Loaded: " << path << std::endl;
        return audio;
    } catch (const std::exception& e) {
        std::cerr << "[EngineAudio] Failed to load " << path << ": " << e.what() << std::endl;
        return nullptr;
    } catch (...) {
        std::cerr << "[EngineAudio] Failed to load: " << path << std::endl;
        return nullptr;
    }
}

void EngineAudio::update(bool isAccelerating) {
    if (isAccelerating) {
        // Switch to acceleration sound
        if (!currentlyAccelerating_) {
            if (idleAudio_ && idleAudio_ != accelAudio_) {
                idleAudio_->stop();
            }
            if (accelAudio_) {
                accelAudio_->play();
            }
            currentlyAccelerating_ = true;
            std::cout << "[EngineAudio] -> Accelerating" << std::endl;
        }
    } else {
        // Switch to idle sound
        if (currentlyAccelerating_) {
            if (accelAudio_ && accelAudio_ != idleAudio_) {
                accelAudio_->stop();
            }
            if (idleAudio_) {
                idleAudio_->play();
            }
            currentlyAccelerating_ = false;
            std::cout << "[EngineAudio] -> Idle" << std::endl;
        }

        // Ensure idle is always playing when not accelerating
        if (idleAudio_ && !idleAudio_->isPlaying()) {
            idleAudio_->play();
            std::cout << "[EngineAudio] Idle restarted" << std::endl;
        }
    }

    // Periodic debug
    if ((debugCounter_++ % 180) == 0) {
        std::cout << "[EngineAudio] Accel=" << isAccelerating
                  << " State=" << (currentlyAccelerating_ ? "ACCEL" : "IDLE")
                  << " IdlePlaying=" << (idleAudio_ ? idleAudio_->isPlaying() : false)
                  << " AccelPlaying=" << (accelAudio_ ? accelAudio_->isPlaying() : false)
                  << std::endl;
    }
}

void EngineAudio::playCrash() {
    if (crashAudio_) {
        // Stop if already playing and restart
        if (crashAudio_->isPlaying()) {
            crashAudio_->stop();
        }
        crashAudio_->play();
        std::cout << "[EngineAudio] CRASH!" << std::endl;
    }
}

