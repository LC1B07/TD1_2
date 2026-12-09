#include "BGM.h"

#include <Novice.h>
#include <algorithm>

// Windows.h の min/max マクロとの衝突を避ける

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
        return "./Resources/Sounds/BGM/SCENE_TITLE/PerituneMaterial_Shizima4.mp3";
    case Type::TUTORIAL:
        return "./Resources/Sounds/BGM/SCENE_TUTORIAL/tutorial_garden.mp3";
    case Type::BOSS_A:
        return "./Resources/Sounds/BGM/SCENE_BOSS_A_Oni/oni_theme.mp3";
    case Type::BOSS_B:
        return "./Resources/Sounds/BGM/SCENE_BOSS_B_Dragon/Devine-Fencer.mp3";
    case Type::CLEAR:
        return "./Resources/Sounds/BGM/SCENE_CLEAR/maizakura.mp3";
    case Type::GAMEOVER:
        return "./Resources/Sounds/BGM/SCENE_GAMEOVER/n103.mp3";
    case Type::NONE:
    default:
        return nullptr;
    }
}

const char* GetSEPath(SE type) {
    switch (type) {
    case SE::COIN: return "./Resources/Sounds/SE/Click/Osaisen1.mp3";
    case SE::CLICK: return "./Resources/Sounds/SE/Click/Osaisen1.mp3";
    case SE::DRAGON_BREATH: return "./Resources/Sounds/SE/SCENE_BOSS_B_Dragon/dragon_breath1.mp3";
    case SE::DRAGON_ROAR: return "./Resources/Sounds/SE/SCENE_BOSS_B_Dragon/ryu1.mp3";
    case SE::DRAGON_CHARGE: return "./Resources/Sounds/SE/SCENE_BOSS_B_Dragon/ryu_kousoku.mp3";
    case SE::DRAGON_DASH: return "./Resources/Sounds/SE/SCENE_BOSS_B_Dragon/ryu_tosin.mp3";
    case SE::EXPLOSION: return "./Resources/Sounds/SE/SCENE_BOSS_B_Dragon/small_explosion2.mp3";
    case SE::DRAGON_DEFEAT: return "./Resources/Sounds/SE/SCENE_BOSS_B_Dragon/UMA_scream.mp3";
    case SE::DRAGON_LIGHTNING: return "./Resources/Sounds/SE/SCENE_BOSS_B_Dragon/small_explosion2.mp3";
    case SE::PLAYER_JUMP: return "./Resources/Sounds/SE/Player/jump.mp3";
    case SE::PLAYER_ATTACK: return "./Resources/Sounds/SE/Player/Attck1.mp3";
    case SE::PLAYER_KICK: return "./Resources/Sounds/SE/Player/Attck3.mp3";
    case SE::PLAYER_HIT: return "./Resources/Sounds/SE/Player/Attck_Hit.mp3";
    case SE::PLAYER_DASH: return "./Resources/Sounds/SE/Player/Dash.mp3";
    case SE::PLAYER_PARRY: return "./Resources/Sounds/SE/Player/Parry.mp3";
    case SE::PLAYER_COUNTER: return "./Resources/Sounds/SE/Player/Counter.mp3";
    case SE::PLAYER_CLASH: return "./Resources/Sounds/SE/Player/Sword_clash.mp3";
    default: return nullptr;
    }
}

float ClampVolume(float volume) {
    return (std::max)(0.0f, (std::min)(1.0f, volume));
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

int PlaySE(SE type, float volumeScale) {
    const char* path = GetSEPath(type);
    if (!path) {
        return -1;
    }

    const int audioHandle = ResourceManager::LoadAudio(path);
    if (audioHandle < 0) {
        return -1;
    }

    // SEはBGMと別のボイスとして再生するため、BGMを止めない。
    return Novice::PlayAudio(audioHandle, false, ClampVolume(seVolume * volumeScale));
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

float GetBGMVolume() { return bgmVolume; }

float GetSEVolume() { return seVolume; }

void Finalize() {
    Stop();
}

} // namespace BGM
