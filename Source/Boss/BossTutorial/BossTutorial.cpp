#include "BossTutorial.h"

#include "../../Player/player.h"
#include "../../Controller/Controller.h"
#include "../../Effect/effect.h"
#include "../../ResourceManager/ResourceManager.h"

#include <cmath>

namespace BossTutorial {
namespace {

// プレイヤーの横方向中心座標
float GetPlayerCenterX(const Player& player) {
	return player.x + kPlayerHalfWidth;
}

// 敵の横方向中心座標
float GetEnemyCenterX(const Enemy& enemy) {
	return enemy.x + enemy.width * 0.5f;
}

// プレイヤーと敵の水平距離
float GetDistanceX(const Player& player, const Enemy& enemy) {
	return fabsf(GetPlayerCenterX(player) - GetEnemyCenterX(enemy));
}

// 敵の初期化
void InitializeEnemy(Enemy& enemy, float x, float width, float height) {
	enemy = {};
	enemy.x = x;
	enemy.y = kGroundY - height;
	enemy.width = width;
	enemy.height = height;
	enemy.hp = kTutorialEnemyMaxHP;
	enemy.alive = true;
	enemy.direction = -1;
	enemy.action = EnemyAction::Idle;
}

// 風切りを生成
void CreateWindSlash(State& tutorial, const Enemy& enemy) {
	for (int i = 0; i < kTutorialWindSlashMax; ++i) {
		if (!tutorial.windSlashes[i].active) {
			WindSlash& slash = tutorial.windSlashes[i];
			slash.active = true;
			slash.direction = enemy.direction;
			slash.x = enemy.direction == 1
				? enemy.x + enemy.width
				: enemy.x - kTutorialWindSlashHitWidth;
			slash.y = enemy.y + enemy.height - 64.0f;
			return;
		}
	}
}

// チュートリアルボスの行動更新。流浪の侍をイメージし、距離に応じて接近・攻撃する。
void UpdateEnemy(State& tutorial, Enemy& enemy, const Player& player, bool hasDetectionRange) {
	if (!enemy.alive) {
		return;
	}

	if (enemy.attackCooldown > 0) {
		--enemy.attackCooldown;
	}

	const float playerCenterX = GetPlayerCenterX(player);
	const float enemyCenterX = GetEnemyCenterX(enemy);
	const float distance = GetDistanceX(player, enemy);
	enemy.direction = playerCenterX < enemyCenterX ? -1 : 1;

	if (hasDetectionRange && distance > kTutorialBossDetectionRange) {
		enemy.action = EnemyAction::Idle;
		enemy.actionTimer = 0;
		return;
	}

	// 攻撃中・硬直中はタイマーだけを進める。
	if (enemy.action == EnemyAction::Punch || enemy.action == EnemyAction::WindSlash || enemy.action == EnemyAction::Recovery) {
		if (enemy.actionTimer > 0) {
			--enemy.actionTimer;
		}
		if (enemy.actionTimer <= 0) {
			if (enemy.action == EnemyAction::WindSlash) {
				enemy.action = EnemyAction::Recovery;
				enemy.actionTimer = kTutorialWindSlashRecovery;
			} else {
				enemy.action = EnemyAction::Idle;
			}
		}
		return;
	}

	// 風切り後、連続で遠距離攻撃せずにプレイヤーへ接近する。
	if (enemy.approachAfterWindSlash) {
		if (distance >= kTutorialWindSlashRange) {
			enemy.action = EnemyAction::Move;
			enemy.x += enemy.direction * kTutorialEnemyMoveSpeed;
			return;
		}
		enemy.approachAfterWindSlash = false;
	}

	// 近距離：殴り攻撃。
	if (distance <= kTutorialPunchRange) {
		if (enemy.attackCooldown == 0) {
			enemy.action = EnemyAction::Punch;
			enemy.actionTimer = kTutorialPunchDuration;
			enemy.attackCooldown = kTutorialPunchCooldown;
		}
		return;
	}

	// 中距離：流浪の侍が間合いを詰める。
	if (distance < kTutorialWindSlashRange) {
		enemy.action = EnemyAction::Move;
		enemy.x += enemy.direction * kTutorialEnemyMoveSpeed;
		return;
	}

	// 遠距離：クールダウン終了後に風切り攻撃。
	if (enemy.attackCooldown == 0) {
		enemy.action = EnemyAction::WindSlash;
		enemy.actionTimer = kTutorialWindSlashDuration;
		enemy.attackCooldown = kTutorialWindSlashCooldown;
		enemy.approachAfterWindSlash = true;
		CreateWindSlash(tutorial, enemy);
	} else {
		enemy.action = EnemyAction::Idle;
	}
}

// プレイヤーが敵の攻撃範囲に入ったかを判定する。
bool IsPlayerHit(float x, float y, float width, float height, const Player& player) {
	return IsHit(x, y, width, height, player.x, player.y, kPlayerWidth, kPlayerHeight);
}

// チュートリアルボスの攻撃をプレイヤーへ反映する。無敵時間中の多重ヒットはDamagePlayer側で防ぐ。
void CheckEnemyAttackHit(State& tutorial, Enemy& enemy, GameState& gameState) {
	if (!enemy.alive) {
		return;
	}

	if (enemy.action == EnemyAction::Punch &&
		enemy.actionTimer <= kTutorialPunchHitStart && enemy.actionTimer >= kTutorialPunchHitEnd) {
		const float hitX = enemy.direction == 1
			? enemy.x + enemy.width
			: enemy.x - kTutorialPunchHitWidth;
		const float hitY = enemy.y + enemy.height - kTutorialPunchHitHeight;
		if (IsPlayerHit(hitX, hitY, kTutorialPunchHitWidth, kTutorialPunchHitHeight, gameState.player)) {
			DamagePlayer(gameState.player, kTutorialEnemyDamage, kTutorialPlayerInvincibleFrames);
		}
	}

	for (int i = 0; i < kTutorialWindSlashMax; ++i) {
		WindSlash& slash = tutorial.windSlashes[i];
		if (!slash.active) {
			continue;
		}
		if (IsPlayerHit(slash.x, slash.y, kTutorialWindSlashHitWidth, kTutorialWindSlashHitHeight, gameState.player)) {
			DamagePlayer(gameState.player, kTutorialEnemyDamage, kTutorialPlayerInvincibleFrames);
			slash.active = false;
		}
	}
}

// プレイヤーの剣攻撃による敵へのダメージ
void CheckSwordHit(GameState& gameState, Enemy& enemy, bool isSandbag) {
	if (!enemy.alive) {
		return;
	}

	// サンドバッグは画像の透明部分を当たり判定から除外する。
	// 画像の不透明範囲は各128x256フレーム内でY=18～243。
	const float hitboxY = isSandbag ? enemy.y + kTutorialSandbagHitboxOffsetY : enemy.y;
	const float hitboxHeight = isSandbag ? kTutorialSandbagHitboxHeight : enemy.height;

	if (IsSwordHitTarget(gameState, enemy.x, hitboxY, enemy.width, hitboxHeight)) {
		enemy.hp -= kTutorialSwordDamage;
		if (enemy.hp < 0) {
			enemy.hp = 0;
		}

		gameState.swordHitBoss = true;
		gameState.swordHitFlashTimer = 8;

		if (enemy.hp == 0) {
			enemy.alive = false;
		}
	}
}

// 風切りの移動
void UpdateWindSlashes(State& tutorial) {
	for (int i = 0; i < kTutorialWindSlashMax; ++i) {
		WindSlash& slash = tutorial.windSlashes[i];
		if (!slash.active) {
			continue;
		}

		slash.x += slash.direction * kTutorialWindSlashSpeed;

		if (slash.x < -kTutorialWindSlashHitWidth || slash.x > kWidth + kTutorialWindSlashHitWidth) {
			slash.active = false;
		}
	}
}

// エリア切り替え
void ChangeArea(State& tutorial, GameState& gameState) {
	if (tutorial.currentArea >= kTutorialAreaCount - 1) {
		return;
	}

	Enemy& clearedEnemy = tutorial.enemies[tutorial.currentArea];
	// 敵を倒すまでは右端に到達しても進行させない。
	if (clearedEnemy.alive) {
		return;
	}

	// UpdatePlayer() が player.x を kWidth - kPlayerWidth に制限するため、
	// プレイヤー左上座標がこの値に到達した時点で次のエリアへ進める。
	if (gameState.player.x < kTutorialAreaRightLimit - 0.5f) {
		return;
	}

	++tutorial.currentArea;
	const int savedHp = gameState.player.hp;
	ResetPlayer(gameState.player, kTutorialPlayerStartX, savedHp);
	gameState.dashTimer = 0;
	gameState.dashCooldown = 0;
	gameState.dashRequest = false;
	gameState.swordSwingTimer = 0;
	gameState.swordRequest = false;
	gameState.normalSwordRequest = false;
	gameState.normalSwordActive = false;
	tutorial.areaChangeFlashTimer = 12;
}

} // namespace

void Reset(State& tutorial, GameState& gameState) {
	tutorial = {};
	gameState = {};

	ResetPlayer(gameState.player, kTutorialPlayerStartX);
	gameState.shakeTotalFrames = kCounterShakeFrames;
	gameState.shakeMaxPower = kCounterShakePower;

	InitializeEnemy(tutorial.enemies[AREA_SANDBAG], kTutorialSandbagX, kTutorialSandbagWidth, kTutorialSandbagHeight);
	// サンドバッグの描画座標をY方向へ30px下げる。
	tutorial.enemies[AREA_SANDBAG].y += kTutorialSandbagOffsetY;
	InitializeEnemy(tutorial.enemies[AREA_TUTORIAL_BOSS], kTutorialBossX, kTutorialBossWidth, kTutorialBossHeight);
}

void Update(State& tutorial, GameState& gameState, Scene& currentScene, const char keys[], const char preKeys[]) {
	if (tutorial.currentArea < 0 || tutorial.currentArea >= kTutorialAreaCount) {
		return;
	}

	UpdateEffectTimers(gameState);
	TickPlayerInvincibility(gameState.player);

	// 既存のプレイヤー入力システムを利用する。
	// チュートリアルでは通常攻撃と独立カウンターを使用する。
	const PlayerAttackMode attackMode = PlayerAttackMode::SeparateCounter;
	const PlayerInput input = ReadPlayerInput(keys, preKeys, false, false, attackMode);
	QueuePlayerInput(gameState, input, attackMode);
	gameState.justWindow = UpdatePlayerCounterWindow(gameState, gameState.hitStopTimer);

	float gameSpeed = 1.0f;
	if (gameState.hitStopTimer > 0) {
		gameSpeed = 0.0f;
		--gameState.hitStopTimer;
	} else if (gameState.slowTimer > 0) {
		gameSpeed = kCounterSlowScale;
		--gameState.slowTimer;
	}

	gameState.gameFrameAccumulator += gameSpeed;
	if (gameState.gameFrameAccumulator >= 1.0f) {
		gameState.gameFrameAccumulator -= 1.0f;

		UpdatePlayer(gameState, input, attackMode);

		Enemy& currentEnemy = tutorial.enemies[tutorial.currentArea];
		CheckSwordHit(gameState, currentEnemy, tutorial.currentArea == AREA_SANDBAG);

		if (tutorial.currentArea == AREA_TUTORIAL_BOSS) {
			UpdateEnemy(tutorial, currentEnemy, gameState.player, true);
			CheckEnemyAttackHit(tutorial, currentEnemy, gameState);
			if (!currentEnemy.alive) {
				currentScene = SCENE_BOSS_SELECT;
			}
		}

		UpdateWindSlashes(tutorial);
		ChangeArea(tutorial, gameState);
	}

	if (gameState.player.hp <= 0) {
		currentScene = SCENE_GAMEOVER;
	}

	if (tutorial.areaChangeFlashTimer > 0) {
		--tutorial.areaChangeFlashTimer;
	}
}

void Draw(const State& tutorial, const GameState& gameState) {
	const int area = tutorial.currentArea;
	const Enemy& enemy = tutorial.enemies[area];
	const int shakeX = gameState.shakeX;
	const int shakeY = gameState.shakeY;

	// エリア背景（仮描画。画像素材導入後に差し替え可能）
	Novice::DrawBox(0, 0, kWidth, kHeight, 0.0f, area == AREA_TUTORIAL_BOSS ? 0x20202FFF : 0x151F2AFF, kFillModeSolid);
	Novice::DrawBox(0, (int)kGroundY + shakeY, kWidth, kHeight - (int)kGroundY, 0.0f, 0x394653FF, kFillModeSolid);
	Novice::DrawBox(0, (int)kGroundY + shakeY, kWidth, 4, 0.0f, 0xA0B5C8FF, kFillModeSolid);

	Novice::ScreenPrintf(30, 30, "TUTORIAL AREA : %d / %d", area + 1, kTutorialAreaCount);
	Novice::ScreenPrintf(30, 58, "A/D: MOVE  SPACE: JUMP  SHIFT: DASH  H: SWORD  J: COUNTER");
	if (area == AREA_SANDBAG) {
		if (enemy.alive) {
			Novice::ScreenPrintf(30, 86, "Defeat the training target first.");
		} else {
			Novice::ScreenPrintf(30, 86, "TARGET CLEARED! Move to the RIGHT EDGE.");
		}
	} else {
		Novice::ScreenPrintf(30, 86, "Defeat the wandering samurai.");
	}
	Novice::ScreenPrintf(30, 114, "PLAYER HP : %d", gameState.player.hp);

	// プレイヤーのダッシュ残像・衝撃波・蹴り波を共通描画する。
	DrawPlayerDashEffects(gameState, shakeX, shakeY);
	DrawPlayerKickWave(gameState, shakeX, shakeY);

	// 全シーン共通のスプライト描画を使用する。
	if (gameState.player.invincibleTimer == 0 || (gameState.player.invincibleTimer / 5) % 2 == 0) {
		DrawPlayerSprite(gameState, shakeX, shakeY);
	}
	// 現在のエリアの敵
	if (enemy.alive) {
		if (area == AREA_SANDBAG) {
			// Resources/images/Tutorial/PunchingBag.png は 128x256 の絵が横に3枚並ぶ素材。
			// まずは先頭フレームを使用して、仮の図形描画を画像に差し替える。
			const int x = (int)enemy.x + shakeX;
			const int y = (int)enemy.y + shakeY;
			static const int punchingBagTexture =
				ResourceManager::LoadTexture("./Resources/images/Tutorial/PunchingBag.png");

			if (punchingBagTexture >= 0) {
				Novice::DrawSpriteRect(
					x, y,
					0, 0,
					128, 256,
					punchingBagTexture,
					1.0f, 1.0f,
					0.0f,
					0xFFFFFFFF
				);
			}
		} else {
			// 仮描画：笠・羽織・袴を組み合わせた流浪の侍シルエット。
			const int x = (int)enemy.x + shakeX;
			const int y = (int)enemy.y + shakeY;
			Novice::DrawBox(x + 72, y + 22, 112, 34, 0.0f, 0x292B35FF, kFillModeSolid); // 笠
			Novice::DrawBox(x + 94, y + 52, 68, 54, 0.0f, 0xC6A77AFF, kFillModeSolid); // 顔
			Novice::DrawBox(x + 62, y + 104, 132, 100, 0.0f, 0x343C4AFF, kFillModeSolid); // 羽織
			Novice::DrawBox(x + 80, y + 204, 42, 52, 0.0f, 0x242630FF, kFillModeSolid); // 左袴
			Novice::DrawBox(x + 134, y + 204, 42, 52, 0.0f, 0x242630FF, kFillModeSolid); // 右袴
			Novice::DrawBox(x + 124, y + 112, 8, 84, 0.0f, 0xA43B32FF, kFillModeSolid); // 帯
		}
		Novice::ScreenPrintf((int)enemy.x + shakeX, (int)enemy.y - 35 + shakeY, "HP: %d / %d", enemy.hp, kTutorialEnemyMaxHP);

	}

	// 風切り
	for (int i = 0; i < kTutorialWindSlashMax; ++i) {
		const WindSlash& slash = tutorial.windSlashes[i];
		if (!slash.active) {
			continue;
		}
		Novice::DrawBox((int)slash.x + shakeX, (int)slash.y + shakeY,
			(int)kTutorialWindSlashHitWidth, (int)kTutorialWindSlashHitHeight,
			0.0f, 0x8DEBFFFF, kFillModeSolid);
	}

	// 敵の行動表示
	if (enemy.alive) {
		const char* actionName = "IDLE";
		switch (enemy.action) {
		case EnemyAction::Move: actionName = "APPROACH"; break;
		case EnemyAction::Punch: actionName = "PUNCH"; break;
		case EnemyAction::WindSlash: actionName = "WIND SLASH"; break;
		case EnemyAction::Recovery: actionName = "RECOVERY"; break;
		default: break;
		}
		Novice::ScreenPrintf(30, 145, "ENEMY ACTION : %s", actionName);
	}

	if (tutorial.areaChangeFlashTimer > 0) {
		Novice::DrawBox(0, 0, kWidth, kHeight, 0.0f,
			WithAlpha(0xFFFFFFFFu, tutorial.areaChangeFlashTimer * 12), kFillModeSolid);
	}
}

} // namespace BossTutorial
