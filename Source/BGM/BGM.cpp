#include "BGM.h"

#include <Novice.h>
#include <algorithm>

#include "../ResourceManager/ResourceManager.h"

namespace BGM {
namespace {

int currentAudioHandle = -1;
int currentVoiceHandle = -1;
Type currentType = Type::NONE;
float bgmVolume = 0.5f;
float seVolume = 0.7f;

// BGM素材を追加したら、ここに実際のファイルパスを設定する。
// nullptrの種類は再生対象が未登録として扱う。
const char* GetBGMPath(Type type) {
    switch (type) {
    case Type::TITLE:
        return nullptr; // 例: "./Resources/Sounds/title.mp3"
    case Type::TUTORIAL:
        return nullptr; // 例: "./Resources/Sounds/tutorial.mp3"
    case Type::BOSS_A:
        return nullptr; // 例: "./Resources/Sounds/boss_a.mp3"
    case Type::BOSS_B:
        return nullptr; // 例: "./Resources/Sounds/boss_b.mp3"
    case Type::CLEAR:
        return nullptr; // 例: "./Resources/Sounds/clear.mp3"
    case Type::GAMEOVER:
        return nullptr; // 例: "./Resources/Sounds/gameover.mp3"
    case Type::NONE:
    default:
        return nullptr;
    }
}

const char* GetSEPath(SE type) {
    switch (type) {
    case SE::COIN:
        return "./Resources/Sounds/coin_se.mp3";
    default:
        return nullptr;
    }
}

float ClampVolume(float volume) {
    return std::max(0.0f, std::min(1.0f, volume));
}

} // namespace

void Initialize() {
    currentAudioHandle = -1;
    currentVoiceHandle = -1;
    currentType = Type::NONE;
}

void Play(Type type) {
    if (type == Type::NONE) {
        Stop();
        return;
    }

    // 同じBGMが既に選択されている場合は再生し直さない。
    if (type == currentType && currentVoiceHandle >= 0) {
        return;
    }

    const char* path = GetBGMPath(type);
    if (!path) {
        Stop();
        currentType = type;
        return;
    }

    const int audioHandle = ResourceManager::LoadAudio(path);
    if (audioHandle < 0) {
        Stop();
        currentType = Type::NONE;
        return;
    }

    Stop();
    currentAudioHandle = audioHandle;
    currentVoiceHandle = Novice::PlayAudio(currentAudioHandle, true, bgmVolume);
    currentType = type;
}

void Stop() {
    if (currentVoiceHandle >= 0) {
        Novice::StopAudio(currentVoiceHandle);
    }
    currentAudioHandle = -1;
    currentVoiceHandle = -1;
    currentType = Type::NONE;
}

void PlaySE(SE type) {
    const char* path = GetSEPath(type);
    if (!path) {
        return;
    }

    const int audioHandle = ResourceManager::LoadAudio(path);
    if (audioHandle < 0) {
        return;
    }

    // SEはBGMと別のボイスとして再生するため、BGMを止めない。
    Novice::PlayAudio(audioHandle, false, seVolume);
}

void SetBGMVolume(float volume) {
    bgmVolume = ClampVolume(volume);
    if (currentVoiceHandle >= 0) {
        Novice::SetAudioVolume(currentVoiceHandle, bgmVolume);
    }
}

void SetSEVolume(float volume) {
    seVolume = ClampVolume(volume);
}

void Finalize() {
    Stop();
}

} // namespace BGM
