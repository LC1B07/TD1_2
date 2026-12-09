#pragma once

// BGM・SEの再生を管理する。
// 音声ファイルの読み込み自体はResourceManagerに任せる。
namespace BGM {

// シーンごとのBGM種類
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
// 新しいSEを追加するときは、BGM.cppのGetSEPathにも対応するパスを追加する。
enum class SE {
    COIN,           // 既存コードとの互換用
    CLICK,          // メニュー決定
    DRAGON_BREATH,  // 竜のブレス
    DRAGON_ROAR,    // 竜の咆哮
    DRAGON_CHARGE,  // 竜のチャージ
    DRAGON_DASH,    // 竜の突進
    EXPLOSION,      // 爆発
    DRAGON_DEFEAT,  // 竜の撃破
    PLAYER_JUMP,
    PLAYER_ATTACK,
    PLAYER_KICK,
    PLAYER_HIT,
    PLAYER_DASH,
    PLAYER_PARRY,
    PLAYER_COUNTER,
    PLAYER_CLASH,
    DRAGON_LIGHTNING
};

// Novice::Initialize() と ResourceManager::Preload() の後に呼ぶ。
void Initialize();

// 指定したBGMをループ再生する。同じBGMの再指定では再スタートしない。
void Play(Type type);

// 再生中のBGMを停止する。
void Stop();

// 効果音を1回再生する。
int PlaySE(SE type, float volumeScale = 1.0f);

// 音量は0.0f～1.0f。
void SetBGMVolume(float volume);
void SetSEVolume(float volume);
float GetBGMVolume();
float GetSEVolume();

// Novice::Finalize() の前に呼ぶ。
void Finalize();

} // namespace BGM
