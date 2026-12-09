#pragma once

#include "../../Game/game.h"

// チュートリアル専用の設定値。調整するときは基本的にここを変更する。
namespace BossTutorial {

// エリア設定
const int kTutorialAreaCount = 2;
const float kTutorialPlayerStartX = 100.0f;
const float kTutorialAreaRightLimit = (float)kWidth - kPlayerWidth; // プレイヤーの右端が画面端に届く位置

// エリア番号
enum AreaIndex {
	AREA_SANDBAG = 0,
	AREA_TUTORIAL_BOSS = 1
};

// 敵の初期配置・サイズ
const float kTutorialSandbagX = 500.0f;
const float kTutorialSandbagWidth = 128.0f;
const float kTutorialSandbagHeight = 256.0f;
// サンドバッグ画像の描画位置と、透明部分を除いた当たり判定。
const float kTutorialSandbagOffsetY = 30.0f;
const float kTutorialSandbagHitboxOffsetY = 18.0f;
const float kTutorialSandbagHitboxHeight = 226.0f;
const float kTutorialBossX = 600.0f;
const float kTutorialBossWidth = 256.0f;
const float kTutorialBossHeight = 256.0f;
const int kTutorialEnemyMaxHP = 300;

// 敵AIの距離設定
const float kTutorialBossDetectionRange = 300.0f;
const float kTutorialPunchRange = 64.0f;
const float kTutorialWindSlashRange = 150.0f;

// 敵の移動・攻撃設定
const float kTutorialEnemyMoveSpeed = 2.0f;
const int kTutorialPunchDuration = 24;
const int kTutorialPunchCooldown = 45;
const int kTutorialWindSlashCooldown = 90;
const int kTutorialPlayerInvincibleFrames = 45;
const int kTutorialEnemyDamage = 10;
const int kTutorialWindSlashDuration = 18;
const int kTutorialWindSlashRecovery = 24;
const float kTutorialWindSlashSpeed = 12.0f;
const int kTutorialWindSlashMax = 8;
const int kTutorialSwordDamage = 10;

// 攻撃判定サイズ
const float kTutorialPunchHitWidth = 64.0f;
const float kTutorialPunchHitHeight = 128.0f;
const float kTutorialWindSlashHitWidth = 128.0f;
const float kTutorialWindSlashHitHeight = 32.0f;

// 攻撃判定を有効にする殴り攻撃の残りフレーム範囲
const int kTutorialPunchHitStart = 16;
const int kTutorialPunchHitEnd = 8;

// 敵の行動状態
enum class EnemyAction {
	Idle,
	Move,
	Punch,
	WindSlash,
	Recovery
};

struct Enemy {
	float x = 0.0f;
	float y = 0.0f;
	float width = 0.0f;
	float height = 0.0f;
	int hp = 0;
	bool alive = false;
	int direction = -1;
	EnemyAction action = EnemyAction::Idle;
	int actionTimer = 0;
	int attackCooldown = 0;
	bool approachAfterWindSlash = false;
};

struct WindSlash {
	float x = 0.0f;
	float y = 0.0f;
	int direction = 1;
	bool active = false;
};

struct State {
	int currentArea = 0;
	Enemy enemies[kTutorialAreaCount] = {};
	WindSlash windSlashes[kTutorialWindSlashMax] = {};
	int areaChangeFlashTimer = 0;
};

// 初期化
void Reset(State& tutorial, GameState& gameState);

// 更新
void Update(State& tutorial, GameState& gameState, Scene& currentScene, const char keys[], const char preKeys[]);

// 描画
void Draw(const State& tutorial, const GameState& gameState);

} // namespace BossTutorial
