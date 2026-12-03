#include "BossTutorial.h"

#include "../../Player/player.h"
#include "../../Controller/Controller.h"
#include "../../Effect/effect.h"

#include <cmath>

namespace BossTutorial {
namespace {

// プレイヤーの横方向中心座標
float GetPlayerCenterX(const Player& player) {
	return player.x + 18.0f;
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

// 敵の行動更新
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

	// プレイヤーがいる方向を向く
	enemy.direction = playerCenterX < enemyCenterX ? -1 : 1;

	// チュートリアルボスのみ認識距離を持つ
	if (hasDetectionRange && distance > kTutorialBossDetectionRange) {
		enemy.action = EnemyAction::Idle;
		enemy.actionTimer = 0;
		return;
	}

	// 攻撃・硬直中は行動タイマーを進める
	if (enemy.action == EnemyAction::Punch ||
		enemy.action == EnemyAction::WindSlash ||
		enemy.action == EnemyAction::Recovery) {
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

	// 風切り後は連続攻撃せず、一定距離までプレイヤーに接近する
	if (enemy.approachAfterWindSlash) {
		if (distance >= kTutorialWindSlashRange) {
			enemy.action = EnemyAction::Move;
			enemy.x += enemy.direction * kTutorialEnemyMoveSpeed;
			return;
		}
		enemy.approachAfterWindSlash = false;
	}

	// 近距離：殴り攻撃
	if (distance <= kTutorialPunchRange) {
		if (enemy.attackCooldown == 0) {
			enemy.action = EnemyAction::Punch;
			enemy.actionTimer = kTutorialPunchDuration;
			enemy.attackCooldown = kTutorialPunchCooldown;
		}
		return;
	}

	// 中距離：プレイヤーに接近
	if (distance < kTutorialWindSlashRange) {
		enemy.action = EnemyAction::Move;
		enemy.x += enemy.direction * kTutorialEnemyMoveSpeed;
		return;
	}

	// 遠距離：風切り攻撃
	enemy.action = EnemyAction::WindSlash;
	enemy.actionTimer = kTutorialWindSlashDuration;
	enemy.approachAfterWindSlash = true;
	CreateWindSlash(tutorial, enemy);
}

// プレイヤーの剣攻撃による敵へのダメージ
void CheckSwordHit(GameState& gameState, Enemy& enemy) {
	if (!enemy.alive) {
		return;
	}

	if (IsSwordHitTarget(gameState, enemy.x, enemy.y, enemy.width, enemy.height)) {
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

// プレイヤー入力
void UpdateTutorialInput(GameState& gameState, const char keys[], const char preKeys[]) {
	// カウンター入力
	const bool counterPressed =
		(keys[DIK_J] != 0 && preKeys[DIK_J] == 0) ||
		Controller::IsPressed(Controller::Button::kPadButton14) ||
		Controller::IsPressed(Controller::Button::kPadButton15);

	if (counterPressed) {
		gameState.swordRequest = true;
		gameState.normalSwordRequest = false;
		if (gameState.counterCooldown == 0) {
			gameState.counterArmed = true;
			gameState.counterWindowTimer = kJustCounterWindow;
			gameState.counterCooldown = kCounterRetryCooldown;
		}
	}

	gameState.justWindow = gameState.counterArmed && gameState.counterWindowTimer > 0;
	if (gameState.counterWindowTimer > 0) {
		--gameState.counterWindowTimer;
		if (gameState.counterWindowTimer == 0) {
			gameState.counterArmed = false;
		}
	}

	// ダッシュ
	const bool dashPressed =
		(keys[DIK_LSHIFT] != 0 && preKeys[DIK_LSHIFT] == 0) ||
		Controller::IsPressed(Controller::Button::kPadButton9) ||
		Controller::IsPressed(Controller::Button::kPadButton8);
	if (dashPressed) {
		gameState.dashRequest = true;
	}

	// ジャンプ
	const bool jumpPressed =
		(keys[DIK_SPACE] != 0 && preKeys[DIK_SPACE] == 0) ||
		Controller::IsPressed(Controller::Button::kPadButton10);
	if (jumpPressed) {
		gameState.jumpRequest = true;
	}

	// 通常攻撃
	const bool swordPressed =
		(keys[DIK_H] != 0 && preKeys[DIK_H] == 0) ||
		Controller::IsPressed(Controller::Button::kPadButton11);
	if (swordPressed) {
		gameState.swordRequest = true;
		gameState.normalSwordRequest = true;
	}
}

// エリア切り替え
void ChangeArea(State& tutorial, GameState& gameState) {
	if (tutorial.currentArea >= kTutorialAreaCount - 1) {
		return;
	}

	if (gameState.player.x >= kTutorialAreaRightLimit) {
		++tutorial.currentArea;
		gameState.player.x = kTutorialPlayerStartX;
		gameState.player.direction = 1;
		gameState.player.velocityY = 0.0f;
		gameState.player.y = kGroundY - 48.0f;
		gameState.player.onGround = true;
		gameState.dashTimer = 0;
		gameState.dashRequest = false;
		tutorial.areaChangeFlashTimer = 12;
	}
}

} // namespace

void Reset(State& tutorial, GameState& gameState) {
	tutorial = {};
	gameState = {};

	gameState.player = {kTutorialPlayerStartX, kGroundY - 48.0f, 1, 0.0f, true};
	gameState.shakeTotalFrames = kCounterShakeFrames;
	gameState.shakeMaxPower = kCounterShakePower;

	InitializeEnemy(tutorial.enemies[0], kTutorialSandbagX, kTutorialSandbagWidth, kTutorialSandbagHeight);
	InitializeEnemy(tutorial.enemies[1], kTutorialSandbagX, kTutorialSandbagWidth, kTutorialSandbagHeight);
	InitializeEnemy(tutorial.enemies[2], kTutorialBossX, kTutorialBossWidth, kTutorialBossHeight);
}

void Update(State& tutorial, GameState& gameState, Scene& currentScene, const char keys[], const char preKeys[]) {
	if (tutorial.currentArea < 0 || tutorial.currentArea >= kTutorialAreaCount) {
		return;
	}

	UpdateTutorialInput(gameState, keys, preKeys);
	UpdateEffectTimers(gameState);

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

		UpdatePlayer(gameState, keys);

		Enemy& currentEnemy = tutorial.enemies[tutorial.currentArea];
		CheckSwordHit(gameState, currentEnemy);

		if (tutorial.currentArea == 1) {
			UpdateEnemy(tutorial, currentEnemy, gameState.player, false);
		} else if (tutorial.currentArea == 2) {
			UpdateEnemy(tutorial, currentEnemy, gameState.player, true);
			if (!currentEnemy.alive) {
				currentScene = SCENE_BOSS_SELECT;
			}
		}

		UpdateWindSlashes(tutorial);
		ChangeArea(tutorial, gameState);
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
	Novice::DrawBox(0, 0, kWidth, kHeight, 0.0f, area == 2 ? 0x20202FFF : 0x151F2AFF, kFillModeSolid);
	Novice::DrawBox(0, (int)kGroundY + shakeY, kWidth, kHeight - (int)kGroundY, 0.0f, 0x394653FF, kFillModeSolid);
	Novice::DrawBox(0, (int)kGroundY + shakeY, kWidth, 4, 0.0f, 0xA0B5C8FF, kFillModeSolid);

	Novice::ScreenPrintf(30, 30, "TUTORIAL AREA : %d / %d", area + 1, kTutorialAreaCount);
	Novice::ScreenPrintf(30, 58, "A/D: MOVE  SPACE: JUMP  SHIFT: DASH  H: SWORD  J: COUNTER");
	Novice::ScreenPrintf(30, 86, "Reach the right edge to enter the next area.");

	// ダッシュ残像
	for (int i = 0; i < kDashAfterimageCount; ++i) {
		const DashAfterimage& image = gameState.dashImages[i];
		if (image.timer > 0) {
			Novice::DrawBox((int)image.x + shakeX, (int)image.y + shakeY, 36, 48, 0.0f,
				WithAlpha(0x4BBFFF00u, image.timer * 9), kFillModeSolid);
		}
	}

	// プレイヤー
	Novice::DrawBox((int)gameState.player.x + shakeX, (int)gameState.player.y + shakeY, 36, 48, 0.0f, 0x66BFFFFFu, kFillModeSolid);
	DrawSword(gameState.player, gameState.swordSwingTimer, shakeX, shakeY);

	if (gameState.normalSwordActive && gameState.swordSwingTimer <= kSwordHitStart && gameState.swordSwingTimer >= kSwordHitEnd) {
		const float hitX = gameState.player.direction == 1
			? gameState.player.x + 18.0f
			: gameState.player.x + 18.0f - kSwordHitWidth;
		const float hitY = gameState.player.y + 24.0f - kSwordHitHeight * 0.5f;
		Novice::DrawBox((int)hitX + shakeX, (int)hitY + shakeY, (int)kSwordHitWidth, (int)kSwordHitHeight,
			0.0f, 0x66EFFFFFu, kFillModeWireFrame);
	}

	// 現在のエリアの敵
	if (enemy.alive) {
		const unsigned int enemyColor = area == 2 ? 0xB94D5FFF : 0xB88A55FF;
		Novice::DrawBox((int)enemy.x + shakeX, (int)enemy.y + shakeY, (int)enemy.width, (int)enemy.height,
			0.0f, enemyColor, kFillModeSolid);
		Novice::DrawBox((int)enemy.x + shakeX, (int)enemy.y + shakeY, (int)enemy.width, (int)enemy.height,
			0.0f, 0xFFFFFFFF, kFillModeWireFrame);
		Novice::ScreenPrintf((int)enemy.x + shakeX, (int)enemy.y - 35 + shakeY, "HP: %d / %d", enemy.hp, kTutorialEnemyMaxHP);

		// 殴り攻撃判定
		if (enemy.action == EnemyAction::Punch &&
			enemy.actionTimer <= kTutorialPunchHitStart && enemy.actionTimer >= kTutorialPunchHitEnd) {
			const float hitX = enemy.direction == 1
				? enemy.x + enemy.width
				: enemy.x - kTutorialPunchHitWidth;
			Novice::DrawBox((int)hitX + shakeX, (int)(enemy.y + enemy.height - kTutorialPunchHitHeight) + shakeY,
				(int)kTutorialPunchHitWidth, (int)kTutorialPunchHitHeight, 0.0f, 0xFF777766u, kFillModeWireFrame);
		}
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
		Novice::ScreenPrintf(30, 125, "ENEMY ACTION : %s", actionName);
	}

	if (tutorial.areaChangeFlashTimer > 0) {
		Novice::DrawBox(0, 0, kWidth, kHeight, 0.0f,
			WithAlpha(0xFFFFFFFFu, tutorial.areaChangeFlashTimer * 12), kFillModeSolid);
	}
}

} // namespace BossTutorial
