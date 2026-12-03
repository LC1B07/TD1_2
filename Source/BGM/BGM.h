#pragma once

// BGM・SEの再生を管理する。
// 音声ファイルの読み込み自体はResourceManagerに任せる。
namespace BGM {

// シーンごとのBGM種類
// 実際のBGM素材を追加したら、BGM.cppのGetBGMPathにパスを登録する。
enum class Type {
    NONE,
    TITLE,
    TUTORIAL,
    BOSS_A,
    BOSS_B,
    CLEAR,
    GAMEOVER
};

// 効果音の種類
enum class SE {
    COIN
};

// Novice::Initialize() と ResourceManager::Preload() の後に呼ぶ。
void Initialize();

// 指定したBGMをループ再生する。同じBGMの再指定では再スタートしない。
void Play(Type type);

// 再生中のBGMを停止する。
void Stop();

// 効果音を1回再生する。
void PlaySE(SE type);

// 音量は0.0f～1.0f。
void SetBGMVolume(float volume);
void SetSEVolume(float volume);

// Novice::Finalize() の前に呼ぶ。
void Finalize();

} // namespace BGM
