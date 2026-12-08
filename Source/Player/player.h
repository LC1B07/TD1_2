#pragma once
#include "../Game/game.h"

// ボス固有のカウンター仕様だけを切り替える。
enum class PlayerSE { Jump, Attack, Kick, Hit, Dash, Parry, Counter, Clash };
void PlayPlayerSE(PlayerSE se);

enum class PlayerAttackMode { Normal, SeparateCounter, CombinedCounter };

struct PlayerInput {
	float moveX = 0.0f, moveY = 0.0f;
	bool attackPressed = false, counterPressed = false;
	bool jumpPressed = false, dashPressed = false;
};

PlayerInput ReadPlayerInput(const char keys[], const char preKeys[], bool leftMousePressed, bool rightMousePressed, PlayerAttackMode mode);

void QueuePlayerInput(PlayerState& state, const PlayerInput& input, PlayerAttackMode mode);

void TickPlayerTimers(PlayerState& state);

bool UpdatePlayerCounterWindow(PlayerState& state, int hitStopTimer, bool canCounter = true);

bool PlayerResourcesReady();

void CancelPlayerActions(PlayerState& state);

// 戻り値はこのゲームフレームにダッシュ移動したか（龍の強化反射判定用）。
bool UpdatePlayer(PlayerState& state, const PlayerInput& input, PlayerAttackMode mode = PlayerAttackMode::Normal);

void ResetPlayer(Player& player, float x, int hp = 100);

bool DamagePlayer(Player& player, int damage, int invincibleFrames);

bool IsSwordHitTarget(const PlayerState& state, float targetX, float targetY, float targetWidth, float targetHeight, float* hitX = nullptr, float* hitY = nullptr);

void DrawPlayerAttackHitboxes(const PlayerState& state, int shakeX, int shakeY);

void DrawPlayerKickWave(const PlayerState& state, int shakeX, int shakeY);

void DrawSword(const Player& player, int swingTimer, int shakeX, int shakeY, float length = kSwordLength, float handOffset = kSwordHandOffset);

bool DrawPlayerSprite(const PlayerState& state, int shakeX, int shakeY, bool clashing = false, unsigned int color = 0xFFFFFFFFu, bool allowRun = true, int clashTimer = 0);

void DrawPlayerDashEffects(const PlayerState& state, int shakeX, int shakeY);

// ボス戦の特殊状態でもプレイヤー自身の処理は共通側で行う。
void TickPlayerInvincibility(Player& player);
void FreezePlayer(PlayerState& state);
void UpdateBoundPlayer(Player& player, float groundX);
void UpdatePlayerAfterVictory(Player& player);
void ResetPlayerAfterVictory(PlayerState& state);
bool DrawBoundPlayer(const Player& player, int timer, int shakeX, int shakeY);
