
#include "../Player/player.h"
#include "../Controller/Controller.h"
#include "../ResourceManager/ResourceManager.h"

// プレイヤー更新
void UpdatePlayer(GameState& state, const char keys[]) {

	Player& player = state.player;

	// 剣のタイマー
	if (state.swordSwingTimer > 0) {
		--state.swordSwingTimer;
	}

	if (state.swordSwingTimer == 0) {
		state.normalSwordActive = false;
	}

	// 剣の攻撃開始
	if (state.swordRequest) {

		state.swordSwingTimer = kSwordSwingFrames;

		state.normalSwordActive = state.normalSwordRequest;

		state.swordHitBoss = false;
	}

	state.swordRequest = false;
	state.normalSwordRequest = false;

	// 移動入力
	float moveX = 0.0f;

	// Aキーを押している間
	if (keys[DIK_A] != 0 || Controller::IsLeftStickLeftDown()) {
		moveX -= 1.0f;
	}

	// Dキーを押している間
	if (keys[DIK_D] != 0 || Controller::IsLeftStickRightDown()) {
		moveX += 1.0f;
	}

	// 友達の待機・走行アニメーション。物理や当たり判定とは独立。
	const bool running = moveX != 0.0f && player.onGround && state.dashTimer == 0;
	if (running != player.running)
		player.animTimer = 0;
	else
		player.animTimer = (player.animTimer + 1) % 1800;
	player.running = running;

	// 向き
	if (moveX < 0.0f) {
		player.direction = -1;
	} else if (moveX > 0.0f) {
		player.direction = 1;
	}

	// ジャンプ
	if (state.jumpRequest && player.onGround) {

		player.velocityY = kJumpPower;

		player.onGround = false;
	}

	state.jumpRequest = false;

	// ダッシュ開始
	if (state.dashRequest && state.dashCooldown == 0 && state.dashTimer == 0) {
		float inputDashX = moveX;
		float inputDashY = 0.0f;

		// 空中ダッシュ
		if (player.onGround == false) {

			// 上方向
			if (keys[DIK_W] != 0 || Controller::IsLeftStickUpDown()) {
				inputDashY -= 1.0f;
			}

			// 下方向
			if (keys[DIK_S] != 0 || Controller::IsLeftStickDownDown()) {
				inputDashY += 1.0f;
			}
		}

		// 入力がない場合は向いている方向
		if (inputDashX == 0.0f && inputDashY == 0.0f) {
			inputDashX = (float)player.direction;
		}

		float dashLength = sqrtf(inputDashX * inputDashX + inputDashY * inputDashY);

		state.dashDirX = inputDashX / dashLength;
		state.dashDirY = inputDashY / dashLength;

		state.dashTimer = kDashDuration;
		state.dashCooldown = kDashCooldown;

		state.dashWave = {player.x + kPlayerHalfWidth, player.y + kPlayerHalfHeight, kDashWaveFrames};

		if (player.onGround == false) {
			player.velocityY = 0.0f;
		}
	}

	state.dashRequest = false;

	// ダッシュ移動
	if (state.dashTimer > 0) {

		player.x += state.dashDirX * kDashSpeed;
		player.y += state.dashDirY * kDashSpeed;

		--state.dashTimer;

		player.velocityY = 0.0f;

		state.dashImages[state.dashImageIndex] = {player.x, player.y, 14, player.direction, player.animTimer, state.swordSwingTimer};

		state.dashImageIndex = (state.dashImageIndex + 1) % kDashAfterimageCount;
	} else {

		// 通常移動
		player.x += moveX * kMoveSpeed;

		player.velocityY += kGravity;

		player.y += player.velocityY;
	}

	// 着地
	if (player.y >= kGroundY - kPlayerHeight) {

		player.y = kGroundY - kPlayerHeight;

		player.velocityY = 0.0f;

		player.onGround = true;

		if (state.dashDirY > 0.0f) {
			state.dashTimer = 0;
		}
	} else {

		player.onGround = false;
	}

	// 画面外制限
	if (player.x < 0.0f) {
		player.x = 0.0f;
	}

	if (player.x > kWidth - kPlayerWidth) {
		player.x = kWidth - kPlayerWidth;
	}

	if (player.y < 0.0f) {

		player.y = 0.0f;

		if (player.velocityY < 0.0f) {
			player.velocityY = 0.0f;
		}
	}

	// 命中処理は各ボス側が担当。
}

// 剣の有効フレームと攻撃範囲はプレイヤー側で共通管理。
// ボスごとの命中時の効果（HP、演出など）はここでは扱わない。
bool IsSwordHitTarget(const GameState& state, float targetX, float targetY, float targetWidth, float targetHeight) {
	if (state.swordHitBoss || !state.normalSwordActive || state.swordSwingTimer > kSwordHitStart || state.swordSwingTimer < kSwordHitEnd) {
		return false;
	}

	const float hitX = state.player.direction == 1 ? state.player.x + kPlayerHalfWidth : state.player.x + kPlayerHalfWidth - kSwordHitWidth;
	const float hitY = state.player.y + kPlayerHalfHeight - kSwordHitHeight * 0.5f;

	return IsHit(hitX, hitY, kSwordHitWidth, kSwordHitHeight, targetX, targetY, targetWidth, targetHeight);
}

// 剣の描画
void DrawSword(const Player& player, int swingTimer, int shakeX, int shakeY) {

	const float pi = 3.14159265f;

	const float cx = player.x + kPlayerHalfWidth + player.direction * kSwordHandOffset + shakeX;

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

			float ex = cx + cosf(oldAngle) * kSwordLength;
			float ey = cy + sinf(oldAngle) * kSwordLength;

			Novice::DrawLine((int)cx, (int)cy, (int)ex, (int)ey, WithAlpha(0x63CFFFFFu, 100 - i * 19));
		}
	}

	const float dx = cosf(angle);
	const float dy = sinf(angle);

	const float tipX = cx + dx * kSwordLength;
	const float tipY = cy + dy * kSwordLength;

	// 剣の刃
	Novice::DrawLine((int)cx, (int)cy, (int)tipX, (int)tipY, 0x52BFFFFFu);

	Novice::DrawLine((int)(cx - dy * 2.0f), (int)(cy + dx * 2.0f), (int)(tipX - dy * 2.0f), (int)(tipY + dx * 2.0f), 0xE5F9FFFFu);

	// 柄
	Novice::DrawLine((int)(cx - dx * 12.0f), (int)(cy - dy * 12.0f), (int)cx, (int)cy, 0x326E9BFFu);

	// 鍔
	Novice::DrawLine((int)(cx - dy * 7.0f), (int)(cy + dx * 7.0f), (int)(cx + dy * 7.0f), (int)(cy - dx * 7.0f), 0xFFFFFFFFu);
}

// 龍戦と同じ38x96判定・128px原寸スプライト。足元を地面に合わせる。
bool DrawPlayerSprite(const Player& player, int swingTimer, int shakeX, int shakeY, bool clashing, unsigned int color) {
	const bool right = player.direction == 1;
	const bool attacking = swingTimer > 0;
	const bool run = player.running && player.onGround && !attacking && !clashing;
	const int texture = ResourceManager::LoadTexture(
	    clashing    ? "./Resources/player_tubazeri.png"
	    : attacking ? (right ? "./Resources/player_attckR.png" : "./Resources/player_attckL.png")
	    : run       ? (right ? "./Resources/Player_runR.png" : "./Resources/Player_runL.png")
	                : (right ? "./Resources/player_idel.png" : "./Resources/player_idel_L.png"));
	if (texture < 0)
		return false;
	const int kPlayerFrameSize = 128;
	const int kPlayerAttackWidth = 256;
	int frame = run ? (player.animTimer / 6) % 3 : (player.animTimer / 10) % 5;
	if (attacking) {
		frame = (kSwordSwingFrames - swingTimer) * 4 / kSwordSwingFrames;
		if (frame < 0)
			frame = 0;
		if (frame > 3)
			frame = 3;
	}
	if (clashing)
		frame = 0;
	const int sourceWidth = (attacking || clashing) ? kPlayerAttackWidth : kPlayerFrameSize;
	const float anchorX = clashing ? 128.0f : attacking ? (right ? 140.0f : 116.0f) : 64.0f;
	const int size = (int)(kPlayerFrameSize * kPlayerDrawScale);
	const int drawWidth = (int)(sourceWidth * kPlayerDrawScale);
	const int px = (int)(player.x + kPlayerHalfWidth - anchorX * kPlayerDrawScale) + shakeX;
	const int py = (int)(player.y + kPlayerHeight - size) + shakeY;
	const int left = clashing && !right ? px + drawWidth : px;
	const int rightX = clashing && !right ? px : px + drawWidth;
	Novice::DrawQuad(left, py, rightX, py, left, py + size, rightX, py + size, frame * sourceWidth, 0, sourceWidth, kPlayerFrameSize, texture, color);
	return true;
}
bool DrawPlayerAfterimage(const DashAfterimage& image, int shakeX, int shakeY) {
	Player pose = {};
	pose.x = image.x;
	pose.y = image.y;
	pose.direction = image.direction;
	pose.animTimer = image.animTimer;
	return DrawPlayerSprite(pose, image.swordSwingTimer, shakeX, shakeY, false, WithAlpha(0x75CFFFFFu, image.timer * 9));
}
