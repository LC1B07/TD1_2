#include "player.h"
#include "../Controller/Controller.h"
#include "../ResourceManager/ResourceManager.h"

namespace {
// 友達のスプライト仕様を共通化（全シーン原寸描画）。
constexpr int kPlayerAttackWidth = 256;
constexpr int kPlayerAttackFrames = 4;
constexpr int kPlayerFrameSize = 128;
constexpr int kPlayerIdleFrames = 5;
constexpr int kPlayerRunFrames = 3;
constexpr int kPlayerIdleDuration = 10;
constexpr int kPlayerRunDuration = 6;
struct SpritePose {
	int texture, frame, sourceWidth;
	float anchorX;
	bool flip;
};
SpritePose GetPlayerPose(const PlayerState& state, bool clashing, bool allowRun, int clashTimer) {
	const Player& player = state.player;
	const bool right = player.direction == 1;
	const bool run = allowRun && player.running && player.onGround && state.dashTimer == 0 && !clashing;
	const bool second = state.swordComboStage == 2;
	int attackTexture = -1;
	if (state.swordSwingTimer > 0 || clashing)
		attackTexture = ResourceManager::LoadTexture(
		    second ? (right ? "./Resources/player_attck2R.png" : "./Resources/player_attck2L.png") : (right ? "./Resources/player_attckR.png" : "./Resources/player_attckL.png"));
	if (clashing) {
		const int tex = ResourceManager::LoadTexture("./Resources/player_tubazeri.png");
		if (tex >= 0)
			return {tex, 0, kPlayerAttackWidth, 128.0f, !right};
	}
	if (attackTexture >= 0) {
		int frame = clashing ? (clashTimer / 4) % kPlayerAttackFrames : (kSwordSwingFrames - state.swordSwingTimer) * kPlayerAttackFrames / kSwordSwingFrames;
		if (frame < 0)
			frame = 0;
		if (frame >= kPlayerAttackFrames)
			frame = kPlayerAttackFrames - 1;
		return {attackTexture, frame, kPlayerAttackWidth, second ? (right ? 106.0f : 150.0f) : (right ? 140.0f : 116.0f), false};
	}
	const int tex =
	    ResourceManager::LoadTexture(run ? (right ? "./Resources/Player_runR.png" : "./Resources/Player_runL.png") : (right ? "./Resources/player_idel.png" : "./Resources/player_idel_L.png"));
	return {tex, run ? (player.animTimer / kPlayerRunDuration) % kPlayerRunFrames : (player.animTimer / kPlayerIdleDuration) % kPlayerIdleFrames, kPlayerFrameSize, 64.0f, false};
}
bool DrawPose(float x, float y, const SpritePose& pose, int shakeX, int shakeY, unsigned int color) {
	if (pose.texture < 0)
		return false;
	const int h = (int)(kPlayerFrameSize * kPlayerDrawScale);
	const int w = (int)(pose.sourceWidth * kPlayerDrawScale);
	const int px = (int)(x + kPlayerHalfWidth - pose.anchorX * kPlayerDrawScale) + shakeX;
	const int py = (int)(y + kPlayerHeight - h) + shakeY;
	const int left = pose.flip ? px + w : px, right = pose.flip ? px : px + w;
	Novice::DrawQuad(left, py, right, py, left, py + h, right, py + h, pose.frame * pose.sourceWidth, 0, pose.sourceWidth, kPlayerFrameSize, pose.texture, color);
	return true;
}
void ArmCounter(PlayerState& state) {
	state.counterArmed = true;
	state.counterWindowTimer = kJustCounterWindow;
	state.counterCooldown = kCounterRetryCooldown;
}
} // namespace

void ResetPlayer(Player& player, float x, int hp) { player = {x, kGroundY - kPlayerHeight, 1, 0.0f, true, hp, 0, 0}; }
bool DamagePlayer(Player& player, int damage, int invincibleFrames) {
	if (player.hp <= 0 || player.invincibleTimer > 0)
		return false;
	player.hp -= damage;
	if (player.hp < 0)
		player.hp = 0;
	player.invincibleTimer = invincibleFrames;
	return true;
}
PlayerInput ReadPlayerInput(const char keys[], const char preKeys[], bool leftMousePressed, bool rightMousePressed, PlayerAttackMode mode) {
	PlayerInput input;
	auto pressed = [&](int key) { return keys[key] && !preKeys[key]; };
	const bool pad = Controller::IsConnected();
	if (keys[DIK_A] || (pad && (Controller::IsDown(kPadButton2) || Controller::IsLeftStickLeftDown())))
		input.moveX -= 1.0f;
	if (keys[DIK_D] || (pad && (Controller::IsDown(kPadButton3) || Controller::IsLeftStickRightDown())))
		input.moveX += 1.0f;
	if (keys[DIK_W] || (pad && (Controller::IsDown(kPadButton0) || Controller::IsLeftStickUpDown())))
		input.moveY -= 1.0f;
	if (keys[DIK_S] || (pad && (Controller::IsDown(kPadButton1) || Controller::IsLeftStickDownDown())))
		input.moveY += 1.0f;
	input.jumpPressed = pressed(DIK_SPACE) || Controller::IsPressed(kPadButton10);
	input.dashPressed = pressed(DIK_LSHIFT) || Controller::IsPressed(kPadButton11) || Controller::IsPressed(kPadButton14);
	input.attackPressed = pressed(DIK_H) || leftMousePressed || Controller::IsPressed(kPadButton15);
	if (mode == PlayerAttackMode::CombinedCounter)
		input.attackPressed |= rightMousePressed;
	if (mode == PlayerAttackMode::SeparateCounter) {
		input.counterPressed = pressed(DIK_J) || rightMousePressed || Controller::IsPressed(kPadButton13);
		input.dashPressed |= Controller::IsPressed(kPadButton8) || Controller::IsPressed(kPadButton9);
	}
	return input;
}
void QueuePlayerInput(PlayerState& state, const PlayerInput& input, PlayerAttackMode mode) {
	if (input.jumpPressed)
		state.jumpRequest = true;
	if (input.dashPressed)
		state.dashRequest = true;
	if (input.counterPressed && mode == PlayerAttackMode::SeparateCounter && state.counterCooldown == 0) {
		state.swordRequest = true;
		state.normalSwordRequest = false;
		state.normalSwordActive = false;
		state.swordComboQueued = false;
		state.swordComboStage = 1;
		ArmCounter(state);
		return;
	}
	if (!input.attackPressed)
		return;
	if (state.normalSwordActive && state.swordSwingTimer > 0 && state.swordComboStage == 1) {
		state.swordComboQueued = true;
	} else if (state.swordRequest && state.normalSwordRequest && state.swordSwingTimer == 0) {
		state.swordComboQueued = true; // 停止中の二段目入力も保持
	} else if (!state.swordRequest && state.swordSwingTimer == 0 && (mode != PlayerAttackMode::CombinedCounter || state.counterCooldown == 0)) {
		state.swordComboStage = 1;
		state.swordComboQueued = false;
		state.swordRequest = state.normalSwordRequest = true;
		if (mode == PlayerAttackMode::CombinedCounter)
			ArmCounter(state);
	}
}
void TickPlayerTimers(PlayerState& state) {
	if (state.dashCooldown > 0)
		--state.dashCooldown;
	if (state.dashWave.timer > 0)
		--state.dashWave.timer;
	for (auto& image : state.dashImages)
		if (image.timer > 0)
			--image.timer;
	if (state.counterCooldown > 0)
		--state.counterCooldown;
}
// ジャスト判定はヒットストップ中に消費しない（判定時点は各ボスが決める）。
bool UpdatePlayerCounterWindow(PlayerState& state, int hitStopTimer, bool canCounter) {
	const bool justWindow = canCounter && state.counterArmed && state.counterWindowTimer > 0;
	if (hitStopTimer == 0 && state.counterWindowTimer > 0 && --state.counterWindowTimer == 0)
		state.counterArmed = false;
	return justWindow;
}
bool PlayerResourcesReady() {
	const char* paths[] = {"./Resources/player_idel.png",   "./Resources/player_idel_L.png", "./Resources/Player_runR.png",    "./Resources/Player_runL.png",   "./Resources/player_tubazeri.png",
	                       "./Resources/player_attckL.png", "./Resources/player_attckR.png", "./Resources/player_attck2R.png", "./Resources/player_attck2L.png"};
	bool ready = true;
	for (const char* path : paths)
		if (ResourceManager::LoadTexture(path) < 0)
			ready = false;
	return ready;
}
void CancelPlayerActions(PlayerState& state) {
	state.dashTimer = state.swordSwingTimer = 0;
	state.dashRequest = state.jumpRequest = state.swordRequest = state.normalSwordRequest = state.normalSwordActive = false;
	state.swordComboQueued = false;
	state.swordComboStage = 1;
	state.counterArmed = false;
	state.counterWindowTimer = 0;
	state.player.running = false;
}

bool UpdatePlayer(PlayerState& state, const PlayerInput& input, PlayerAttackMode mode) {
	if (state.swordSwingTimer > 0)
		--state.swordSwingTimer;
	if (!state.normalSwordActive && !state.normalSwordRequest)
		state.swordComboQueued = false;
	if (state.swordSwingTimer == 0 && !state.swordRequest) {
		if (state.swordComboQueued && state.swordComboStage == 1 && state.normalSwordActive) {
			state.swordComboStage = 2;
			state.swordSwingTimer = kSwordSwingFrames;
			state.swordHitBoss = false; // 二段目も一度だけ命中
			if (mode == PlayerAttackMode::CombinedCounter)
				ArmCounter(state);
		} else {
			state.normalSwordActive = false;
			state.swordComboQueued = false;
			state.swordComboStage = 1;
		}
		state.swordComboQueued = false;
	}
	if (state.swordRequest) {
		state.swordSwingTimer = kSwordSwingFrames;
		state.normalSwordActive = state.normalSwordRequest;
		state.swordHitBoss = false;
	}
	state.swordRequest = false;
	state.normalSwordRequest = false;
	// A/Dで左右移動。W/Sは空中ダッシュの方向指定。
	float moveX = input.moveX;
	const bool running = moveX != 0.0f && state.player.onGround && state.dashTimer == 0;
	if (running != state.player.running)
		state.player.animTimer = 0;
	else
		state.player.animTimer = (state.player.animTimer + 1) % 1800;
	state.player.running = running;
	if (moveX < 0.0f)
		state.player.direction = -1;
	else if (moveX > 0.0f)
		state.player.direction = 1;

	// 地上で一段目、空中で二段目のジャンプを行う。
	if (state.player.onGround)
		state.player.jumpCount = 0;
	if (state.jumpRequest && state.dashTimer == 0 && state.player.jumpCount < kMaxJumpCount) {
		state.player.velocityY = state.player.jumpCount == 0 ? kJumpPower : kSecondJumpPower;
		++state.player.jumpCount;
		state.player.onGround = false;
		state.dashRequest = false; // 同時入力時はジャンプを優先する。
	}
	state.jumpRequest = false;

	// Shiftダッシュ：地上では左右、空中ではW/Sで上下にも移動できる。
	// 空中でW+ Dなどを同時押しすると斜めダッシュ（速度は正規化）。
	if (state.dashRequest && state.dashCooldown == 0 && state.dashTimer == 0) {
		float inputDashX = moveX;
		float inputDashY = 0.0f;
		if (!state.player.onGround) {
			inputDashY = input.moveY;
		}
		// 方向キーなしなら現在向いている左右へダッシュ。
		if (inputDashX == 0.0f && inputDashY == 0.0f) {
			inputDashX = (float)state.player.direction;
		}
		float dashLength = sqrtf(inputDashX * inputDashX + inputDashY * inputDashY);
		state.dashDirX = inputDashX / dashLength;
		state.dashDirY = inputDashY / dashLength;
		state.dashTimer = kDashDuration;
		state.dashCooldown = kDashCooldown;
		state.dashWave = {state.player.x + kPlayerHalfWidth, state.player.y + kPlayerHalfHeight, kDashWaveFrames};
		// 空中ダッシュ開始時に落下速度をリセット。
		if (!state.player.onGround)
			state.player.velocityY = 0.0f;
	}
	state.dashRequest = false;
	const bool recordDashImage = state.dashTimer > 0;
	if (state.dashTimer > 0) {
		state.player.x += state.dashDirX * kDashSpeed;
		state.player.y += state.dashDirY * kDashSpeed;
		--state.dashTimer;
		// ダッシュ中は重力を止めて、指定した方向へまっすぐ進む。
		state.player.velocityY = 0.0f;

	} else {
		state.player.x += moveX * kMoveSpeed;
		state.player.velocityY += kGravity;
		state.player.y += state.player.velocityY;
	}

	// 地面への着地処理。
	if (state.player.y >= kGroundY - kPlayerHeight) {
		state.player.y = kGroundY - kPlayerHeight;
		state.player.velocityY = 0.0f;
		state.player.onGround = true;
		state.player.jumpCount = 0; // 着地で二段ジャンプを回復する。
		// 地面に当たったら下向きダッシュを終了する。
		if (state.dashDirY > 0.0f)
			state.dashTimer = 0;
	} else {
		state.player.onGround = false;
	}
	// プレイヤーが画面外に出ないように制限。
	if (state.player.x < 0.0f)
		state.player.x = 0.0f;
	if (state.player.x > kWidth - kPlayerWidth)
		state.player.x = kWidth - kPlayerWidth;
	if (state.player.y < 0.0f) {
		state.player.y = 0.0f;
		if (state.player.velocityY < 0.0f)
			state.player.velocityY = 0.0f;
	}

	// 座標補正後の位置と、その瞬間の画像・コマを残像に保存する。
	if (recordDashImage) {
		const SpritePose pose = GetPlayerPose(state, false, false, 0);
		state.dashImages[state.dashImageIndex] = {state.player.x, state.player.y, kDashAfterimageFrames, pose.texture, pose.frame, pose.sourceWidth, pose.anchorX};
		state.dashImageIndex = (state.dashImageIndex + 1) % kDashAfterimageCount;
	}
	return recordDashImage;
}

bool IsSwordHitTarget(const PlayerState& state, float targetX, float targetY, float targetWidth, float targetHeight, float hitWidth, float hitHeight) {
	if (state.swordHitBoss || !state.normalSwordActive || state.swordSwingTimer > kSwordHitStart || state.swordSwingTimer < kSwordHitEnd)
		return false;
	const float hitX = state.player.x + kPlayerHalfWidth - (state.player.direction == -1 ? hitWidth : 0.0f);
	const float hitY = state.player.y + kPlayerHalfHeight - hitHeight * 0.5f;
	return IsHit(hitX, hitY, hitWidth, hitHeight, targetX, targetY, targetWidth, targetHeight);
}

// 剣の描画
void DrawSword(const Player& player, int swingTimer, int shakeX, int shakeY, float length, float handOffset) {

	const float pi = 3.14159265f;

	const float cx = player.x + kPlayerHalfWidth + player.direction * handOffset + shakeX;

	const float cy = player.y + kPlayerHalfHeight + shakeY;

	bool swinging = false;

	if (swingTimer > 0) {
		swinging = true;
	}

	float progress = 0.0f;

	if (swinging) {
		progress = (float)(kSwordSwingFrames - swingTimer) / (float)kSwordSwingFrames;
	}

	float baseAngle = -pi * 0.22f;

	if (swinging) {
		baseAngle = -pi * 0.75f + progress * pi;
	}

	float angle = 0.0f;

	if (player.direction == 1) {
		angle = baseAngle;
	} else {
		angle = pi - baseAngle;
	}

	// 剣の残像
	if (swinging) {

		for (int i = 1; i <= 4; ++i) {

			float oldProgress = progress - 0.055f * i;

			if (oldProgress < 0.0f) {
				continue;
			}

			float oldBase = -pi * 0.75f + oldProgress * pi;

			float oldAngle = 0.0f;

			if (player.direction == 1) {
				oldAngle = oldBase;
			} else {
				oldAngle = pi - oldBase;
			}

			float ex = cx + cosf(oldAngle) * length;
			float ey = cy + sinf(oldAngle) * length;

			Novice::DrawLine((int)cx, (int)cy, (int)ex, (int)ey, WithAlpha(0x63CFFFFFu, 100 - i * 19));
		}
	}

	const float dx = cosf(angle);
	const float dy = sinf(angle);

	const float tipX = cx + dx * length;
	const float tipY = cy + dy * length;

	// 剣の刃
	Novice::DrawLine((int)cx, (int)cy, (int)tipX, (int)tipY, 0x52BFFFFFu);

	Novice::DrawLine((int)(cx - dy * 2.0f), (int)(cy + dx * 2.0f), (int)(tipX - dy * 2.0f), (int)(tipY + dx * 2.0f), 0xE5F9FFFFu);

	// 柄
	Novice::DrawLine((int)(cx - dx * 12.0f), (int)(cy - dy * 12.0f), (int)cx, (int)cy, 0x326E9BFFu);

	// 鍔
	Novice::DrawLine((int)(cx - dy * 7.0f), (int)(cy + dx * 7.0f), (int)(cx + dy * 7.0f), (int)(cy - dx * 7.0f), 0xFFFFFFFFu);
}

bool DrawPlayerSprite(const PlayerState& state, int shakeX, int shakeY, bool clashing, unsigned int color, bool allowRun, int clashTimer) {
	const SpritePose pose = GetPlayerPose(state, clashing, allowRun, clashTimer);
	return DrawPose(state.player.x, state.player.y, pose, shakeX, shakeY, color);
}
void DrawPlayerDashEffects(const PlayerState& state, int shakeX, int shakeY) {
	// リングバッファの古い残像から描画する。
	for (int i = 0; i < kDashAfterimageCount; ++i) {
		const DashAfterimage& a = state.dashImages[(state.dashImageIndex + i) % kDashAfterimageCount];
		if (a.timer <= 0)
			continue;
		const int alpha = a.timer * 160 / kDashAfterimageFrames;
		if (!DrawPose(a.x, a.y, {a.texture, a.frame, a.sourceWidth, a.anchorX, false}, shakeX, shakeY, WithAlpha(0x70CFFF00u, alpha)))
			Novice::DrawBox((int)a.x + shakeX, (int)a.y + shakeY, (int)kPlayerWidth, (int)kPlayerHeight, 0.0f, WithAlpha(0x4BBFFF00u, alpha), kFillModeSolid);
	}
	// ダッシュ開始地点から広がる二重の衝撃波。
	if (state.dashWave.timer > 0) {
		const int elapsed = kDashWaveFrames - state.dashWave.timer;
		const int cx = (int)state.dashWave.x + shakeX, cy = (int)state.dashWave.y + shakeY;
		const int alpha = state.dashWave.timer * 190 / kDashWaveFrames;
		const int radius = 12 + elapsed * 7;
		Novice::DrawEllipse(cx, cy, radius, radius, 0.0f, WithAlpha(0x7DDFFF00u, alpha), kFillModeWireFrame);
		if (radius > 18)
			Novice::DrawEllipse(cx, cy, radius - 18, radius - 18, 0.0f, WithAlpha(0xC5F7FF00u, alpha / 2), kFillModeWireFrame);
		if (elapsed < 4)
			Novice::DrawEllipse(cx, cy, 22 + elapsed * 5, 22 + elapsed * 5, 0.0f, WithAlpha(0xFFFFFFFFu, 140 - elapsed * 35), kFillModeWireFrame);
	}
}
