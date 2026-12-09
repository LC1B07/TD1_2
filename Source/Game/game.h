
#pragma once

#include <Novice.h>
#include <cmath>
#include <cstring>

// シーンの種類
enum Scene {
	SCENE_TITLE,       // タイトル
	SCENE_BGM,         // BGM
	SCENE_CREDITS,     // クレジット
	SCENE_TUTORIAL,    // チュートリアル
	SCENE_BOSS_SELECT, // ボス選択
	SCENE_BOSS_A,      // ボスA
	SCENE_BOSS_B,      // ボスB
	SCENE_CLEAR,       // クリア
	SCENE_GAMEOVER     // ゲームオーバー
};

// 画面サイズ
const int kWidth = 1920;
const int kHeight = 1080;

// ボス戦の設定
// 龍戦と同じ地面・プレイヤー当たり判定・画像倍率。
constexpr float kGroundY = 830.0f;
constexpr float kPlayerWidth = 38.0f;
constexpr float kPlayerHeight = 96.0f;
constexpr float kPlayerHalfWidth = kPlayerWidth * 0.5f;
constexpr float kPlayerHalfHeight = kPlayerHeight * 0.5f;
constexpr float kPlayerDrawScale = 1.0f;
constexpr float kCharacterScale = 2.0f; // 旧64px描画から128pxへ
constexpr float kSwordHandOffset = 12.0f * kCharacterScale;
constexpr float kTutorialBossWidth = 100.0f;
constexpr float kTutorialBossHeight = 120.0f;
const float kGravity = 0.55f;
const float kJumpPower = -12.0f;
const float kMoveSpeed = 6.5f;
const float kSecondJumpPower = -11.0f;
const int kMaxJumpCount = 2;

// ダッシュ
const float kDashSpeed = 16.0f;
const int kDashDuration = 10;
const int kDashCooldown = 30;
const int kDashWaveFrames = 18;
const int kKickWaveFrames = 18; // 三段目の衝撃波（演出専用）
const float kKickWaveSpeed = 8.0f;
const int kDashAfterimageCount = 8;
const int kDashAfterimageFrames = 18;

// 剣
const int kSwordSwingFrames = 16;
const float kSwordLength = 72.0f * kCharacterScale;
// 通常攻撃判定はplayer.cppのコマ別判定へ移動。

const int kSwordHitStart = 14;
const int kSwordHitEnd = 3;

// ボスの攻撃
const int kShotInterval = 180;

// カウンター
const float kCounterBulletSpeed = 23.0f;
const int kCounterShakeFrames = 12;
const float kCounterShakePower = 14.0f;

const int kCounterHitStopFrames = 3;
const int kCounterSlowFrames = 12;
const float kCounterSlowScale = 0.25f;

const int kCounterRetryCooldown = 30;
const int kJustCounterWindow = 8;

// ダッシュカウンター
const float kDashCounterBulletSpeed = 32.0f;
const int kDashCounterHitStopFrames = 5;
const int kDashCounterSlowFrames = 18;
const int kDashCounterShakeFrames = 16;
const float kDashCounterShakePower = 20.0f;
const int kDashCounterFlashFrames = 9;
const int kDashCounterImpactFrames = 24;

// プレイヤー
struct Player {
	float x, y;
	int direction;
	float velocityY;
	bool onGround;
	int hp = 100;
	int invincibleTimer = 0;
	int jumpCount = 0; // 着地するまでのジャンプ回数
	int animTimer = 0;
	bool running = false;
};

// ダッシュ残像
struct DashAfterimage {
	float x = 0.0f, y = 0.0f;
	int timer = 0;
	int texture = -1; // 記録時の向き・姿勢の画像
	int frame = 0;
	int sourceWidth = 128;
	float anchorX = 64.0f;
};

// ダッシュ衝撃波
struct DashWave {
	float x, y;
	int timer;
};

// 全シーン共通のプレイヤー状態。各戦闘が独立したインスタンスを所有する。
struct PlayerState {
	Player player = {};
	bool dashRequest = false;
	int dashTimer = 0;
	int dashCooldown = 0;
	float dashDirX = 0.0f, dashDirY = 0.0f;
	DashWave dashWave = {};
	DashWave kickWave = {};
	int kickWaveDirection = 1;
	DashAfterimage dashImages[kDashAfterimageCount] = {};
	int dashImageIndex = 0;
	int swordSwingTimer = 0;
	int swordComboStage = 1;		// 剣のコンボ段階
	int swordComboRecoveryTimer = 0; // 三段目終了後の硬直時間
	bool swordComboQueued = false;
	bool swordRequest = false;
	bool normalSwordRequest = false;
	bool normalSwordActive = false;
	bool swordHitBoss = false;
	int counterCooldown = 0;
	int counterWindowTimer = 0;
	bool counterArmed = false;
	bool jumpRequest = false;
};

// 鬼ボスの状態（チュートリアルの射撃ボスとは独立して使用）
enum class OniState { Idle, Move, Telegraph, Attack, Recovery, Dead, Down, Roar, Clash };

enum class OniAttack { Smash, Sweep, Charge, JumpSlam };

// 鬼専用のダメージ表示
struct OniDamagePopup {
	float x, y;
	int damage;
	int timer;
};

// 鬼の着地衝撃波（左右の先端を同時に進める）
struct OniShockwave {
	bool active = false;
	bool hasHit = false;
	float x = 0.0f;
	float distance = 0.0f;
	float speed = 0.0f;
	float width = 0.0f;
	float height = 0.0f;
	int stage = 0;
};

// ボス
struct Boss {
	// チュートリアルで使用。既存の並びは変更しない。
	float x, y;
	int shotTimer;

	// ボスA（鬼）のみで使用。
	int direction = -1;
	int hp = 0;
	OniState state = OniState::Idle;
	OniAttack attack = OniAttack::Smash;
	int stateTimer = 0;
	int oniAnimTimer = 0; // 鬼のアニメーション経過時間
	int attackCount = 0;
	bool hasHit = false;
	int clashClicks = 0;
	int clashClubTimer = 0; // 旧姿勢保持用
	float clashClubAngle = 0.0f;
	OniDamagePopup damagePopups[32] = {};
	int damagePopupIndex = 0;
	bool isEnraged = false;
	int chargeCount = 0;
	float roarStartX = 0.0f, roarStartY = 0.0f, roarTargetX = 0.0f;
	int jumpCount = 0;
	OniShockwave shockwaves[3] = {};
};

// 弾の残像
const int kTrailLength = 12;

struct TrailPoint {
	float x, y;
};

// 弾
struct Bullet {
	float x, y;
	float vx, vy;
	bool active;
	bool reflected;
	bool dashReflected;

	TrailPoint trail[kTrailLength];
	int trailCount;
};

// 弾の最大数
const int kMaxBullets = 20;

// カウンター演出
struct CounterEffect {
	float x;
	float y;
	int timer;
	bool enhanced;
};

// ゲーム全体の状態
struct GameState : PlayerState {
	Boss boss;
	Bullet bullets[kMaxBullets];

	CounterEffect counterEffect;

	int bossFlash = 0;

	int hitStopTimer = 0;
	int slowTimer = 0;

	float gameFrameAccumulator = 0.0f;

	int shakeTimer = 0;
	int shakeTotalFrames = kCounterShakeFrames;
	float shakeMaxPower = kCounterShakePower;

	int specialFlashTimer = 0;
	int specialImpactTimer = 0;

	float specialImpactX = 0.0f;
	float specialImpactY = 0.0f;

	int shakeX = 0;
	int shakeY = 0;

	int swordHitFlashTimer = 0;

	bool justWindow = false;
	// F1で鬼の攻撃判定表示を切り替えるデバッグフラグ。
	bool showOniAttackHitboxes = false;
};

// 共通関数
void DrawBackground();

unsigned int WithAlpha(unsigned int rgb, int alpha);

bool IsHit(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh);
