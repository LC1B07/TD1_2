#include "player.h"
#include "../Controller/Controller.h"
#include "../ResourceManager/ResourceManager.h"
#include "../BGM/BGM.h"

// プレイヤー共通SE。ResourceManagerのキャッシュを利用する。
void PlayPlayerSE(PlayerSE se) {
    BGM::SE sound = BGM::SE::PLAYER_JUMP;
    switch (se) {
    case PlayerSE::Jump: sound = BGM::SE::PLAYER_JUMP; break;
    case PlayerSE::Attack: sound = BGM::SE::PLAYER_ATTACK; break;
    case PlayerSE::Kick: sound = BGM::SE::PLAYER_KICK; break;
    case PlayerSE::Hit: sound = BGM::SE::PLAYER_HIT; break;
    case PlayerSE::Dash: sound = BGM::SE::PLAYER_DASH; break;
    case PlayerSE::Parry: sound = BGM::SE::PLAYER_PARRY; break;
    case PlayerSE::Counter: sound = BGM::SE::PLAYER_COUNTER; break;
    case PlayerSE::Clash: sound = BGM::SE::PLAYER_CLASH; break;
    }
    BGM::PlaySE(sound, se == PlayerSE::Clash ? 0.4f / 0.7f : 0.6f / 0.7f);
}

namespace {
// 友達のスプライト仕様を共通化（全シーン原寸描画）。
constexpr int kPlayerAttackWidth = 256;
constexpr int kPlayerAttackFrames = 4;
constexpr int kPlayerFrameSize = 128;
constexpr int kPlayerIdleFrames = 5;
constexpr int kPlayerRunFrames = 3;
constexpr int kPlayerIdleDuration = 10;
constexpr int kPlayerRunDuration = 6;
// 3段目終了から次の1段目までの共通硬直。60FPSで約0.23秒。
constexpr int kSwordComboRecoveryFrames = 14;
struct SpritePose {
	int texture, frame, sourceWidth;
	float anchorX;
	bool flip;
};
SpritePose GetPlayerPose(const PlayerState& state, bool clashing, bool allowRun, int clashTimer) {
	const Player& player = state.player;
	const bool right = player.direction == 1;
	const bool run = allowRun && state.swordSwingTimer == 0 && player.running && player.onGround && state.dashTimer == 0 && !clashing;
	const bool second = state.swordComboStage == 2;
	const bool third = state.swordComboStage == 3;
	int attackTexture = -1;
	if (state.swordSwingTimer > 0 || clashing)
		attackTexture = ResourceManager::LoadTexture(
		    third    ? (right ? "./Resources/images/Player/player_keriR.png" : "./Resources/images/Player/player_keriL.png")
		    : second ? (right ? "./Resources/images/Player/player_attck2R.png" : "./Resources/images/Player/player_attck2L.png")
		             : (right ? "./Resources/images/Player/player_attckR.png" : "./Resources/images/Player/player_attckL.png"));
	if (clashing) {
		const int tex = ResourceManager::LoadTexture("./Resources/images/Player/player_tubazeri.png");
		if (tex >= 0)
			return {tex, 0, kPlayerAttackWidth, 128.0f, !right};
	}
	if (attackTexture >= 0) {
		int frame = clashing ? (clashTimer / 4) % kPlayerAttackFrames : (kSwordSwingFrames - state.swordSwingTimer) * kPlayerAttackFrames / kSwordSwingFrames;
		if (frame < 0)
			frame = 0;
		if (frame >= kPlayerAttackFrames)
			frame = kPlayerAttackFrames - 1;
		return {attackTexture, frame, kPlayerAttackWidth, third ? (right ? 100.0f : 156.0f) : second ? (right ? 106.0f : 150.0f) : (right ? 140.0f : 116.0f), false};
	}
	const int tex = ResourceManager::LoadTexture(
	    run ? (right ? "./Resources/images/Player/Player_runR.png" : "./Resources/images/Player/Player_runL.png")
	        : (right ? "./Resources/images/Player/player_idel.png" : "./Resources/images/Player/player_idel_L.png"));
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
	if (keys[DIK_W] || (pad && (Controller::IsDown(kPadButton0) || Controller::IsLeftStickDownDown())))
		input.moveY -= 1.0f;
	if (keys[DIK_S] || (pad && (Controller::IsDown(kPadButton1) || Controller::IsLeftStickUpDown())))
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
	if (!input.attackPressed || state.swordComboRecoveryTimer > 0)
		return;
	if (state.normalSwordActive && state.swordSwingTimer > 0 && state.swordComboStage < 3) {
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
	// ヒットストップ・スロー中も硬直そのものは実時間で減らす。
	if (state.swordComboRecoveryTimer > 0)
		--state.swordComboRecoveryTimer;
	if (state.dashCooldown > 0)
		--state.dashCooldown;
	if (state.dashWave.timer > 0)
		--state.dashWave.timer;
	if (state.kickWave.timer > 0)
		--state.kickWave.timer;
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
	const char* paths[] = {"./Resources/images/Player/player_idel.png",   "./Resources/images/Player/player_idel_L.png",   "./Resources/images/Player/Player_runR.png",
	                       "./Resources/images/Player/Player_runL.png",   "./Resources/images/Player/player_tubazeri.png", "./Resources/images/Player/player_attckL.png",
	                       "./Resources/images/Player/player_attckR.png", "./Resources/images/Player/player_attck2R.png",  "./Resources/images/Player/player_attck2L.png"};
	bool ready = true;
	for (const char* path : paths)
		if (ResourceManager::LoadTexture(path) < 0)
			ready = false;
	return ready;
}
void CancelPlayerActions(PlayerState& state) {
	state.swordComboRecoveryTimer = 0;
	state.dashTimer = state.swordSwingTimer = 0;
	state.dashRequest = state.jumpRequest = state.swordRequest = state.normalSwordRequest = state.normalSwordActive = false;
	state.swordComboQueued = false;
	state.swordComboStage = 1;
	state.counterArmed = false;
	state.counterWindowTimer = 0;
	state.player.running = false;
	state.kickWave = {};
}

bool UpdatePlayer(PlayerState& state, const PlayerInput& input, PlayerAttackMode mode) {
	if (state.swordSwingTimer > 0) {
		--state.swordSwingTimer;
		if (state.swordSwingTimer == 0 && state.normalSwordActive && state.swordComboStage == 3) {
			// 最終段が終わった瞬間から両ボス共通の硬直を開始。
			state.swordComboRecoveryTimer = kSwordComboRecoveryFrames;
			state.swordComboQueued = false;
			// 龍の30Fのカウンター再受付時間は変更しない。
			// 16Fの攻撃中に減るため、残りは共通硬直14F以内に終了する。
		}
	}
	if (!state.normalSwordActive && !state.normalSwordRequest)
		state.swordComboQueued = false;
	if (state.swordSwingTimer == 0 && !state.swordRequest) {
		if (state.swordComboQueued && state.swordComboStage < 3 && state.normalSwordActive) {
			++state.swordComboStage;
			PlayPlayerSE(state.swordComboStage == 3 ? PlayerSE::Kick : PlayerSE::Attack);
			state.swordSwingTimer = kSwordSwingFrames;
			state.swordHitBoss = false; // 各段で一度だけ命中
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
		if (state.normalSwordActive)
			PlayPlayerSE(state.swordComboStage == 3 ? PlayerSE::Kick : PlayerSE::Attack);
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
		PlayPlayerSE(PlayerSE::Jump);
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
		PlayPlayerSE(PlayerSE::Dash);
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

	// 三段目の2コマ目に入った瞬間だけ、蹴りの衝撃波を発生させる。
	if (state.normalSwordActive && state.swordComboStage == 3 && state.swordSwingTimer == kSwordSwingFrames - 4) {
		state.kickWaveDirection = state.player.direction;
		state.kickWave = {state.player.x + kPlayerHalfWidth + state.kickWaveDirection * 35.0f, state.player.y + kPlayerHalfHeight, kKickWaveFrames};
	}
	// 座標補正後の位置と、その瞬間の画像・コマを残像に保存する。
	if (recordDashImage) {
		const SpritePose pose = GetPlayerPose(state, false, false, 0);
		state.dashImages[state.dashImageIndex] = {state.player.x, state.player.y, kDashAfterimageFrames, pose.texture, pose.frame, pose.sourceWidth, pose.anchorX};
		state.dashImageIndex = (state.dashImageIndex + 1) % kDashAfterimageCount;
	}
	return recordDashImage;
}

namespace {
// 1・2段目は右向き実画像の青い斬撃を8px単位で抽出したコマ別判定。
// 左向きは画像と同じように反転。3段目は画像未提供のため仮の足先判定。
struct AttackBox {
	float x, y, w, h;
};
constexpr float kAttackHitPadding = 3.0f;
constexpr AttackBox kAttack1_0[] = {
    {24, 48, 40, 8},
    {8,  56, 88, 8},
    {0,  64, 80, 8},
    {0,  72, 48, 8},
    {64, 72, 24, 8},
    {8,  80, 80, 8},
    {24, 88, 40, 8}
};
constexpr AttackBox kAttack1_1[] = {
    {184, 8,  40,  8},
    {160, 16, 80,  8},
    {152, 24, 88,  8},
    {152, 32, 16,  8},
    {176, 32, 64,  8},
    {168, 40, 64,  8},
    {40,  48, 32,  8},
    {152, 48, 72,  8},
    {32,  56, 64,  8},
    {120, 56, 96,  8},
    {24,  64, 64,  8},
    {104, 64, 104, 8},
    {24,  72, 168, 8},
    {24,  80, 152, 8},
    {40,  88, 104, 8}
};
constexpr AttackBox kAttack1_2[] = {
    {184, 8,  40,  8 },
    {160, 16, 80,  8 },
    {152, 24, 88,  8 },
    {152, 32, 16,  8 },
    {184, 32, 56,  8 },
    {184, 40, 40,  16},
    {48,  56, 48,  8 },
    {144, 56, 72,  8 },
    {32,  64, 40,  8 },
    {136, 64, 64,  8 },
    {24,  72, 48,  8 },
    {80,  72, 112, 8 },
    {24,  80, 56,  8 },
    {88,  80, 64,  8 },
    {48,  88, 80,  8 }
};
constexpr AttackBox kAttack1_3[] = {
    {184, 8,  40, 8},
    {160, 16, 80, 8},
    {152, 24, 88, 8},
    {152, 32, 16, 8},
    {184, 32, 40, 8},
    {232, 32, 8,  8},
    {184, 40, 24, 8},
    {216, 40, 8,  8},
    {192, 48, 32, 8},
    {184, 56, 32, 8},
    {160, 64, 40, 8},
    {152, 72, 8,  8},
    {168, 72, 8,  8},
    {184, 72, 8,  8},
    {136, 80, 16, 8}
};
constexpr AttackBox kAttack2_0[] = {
    {48, 8,  40, 8 },
    {32, 16, 56, 16},
    {32, 32, 8,  8 },
    {48, 32, 40, 8 },
    {48, 40, 8,  8 },
    {64, 40, 16, 8 },
    {48, 48, 24, 8 }
};
constexpr AttackBox kAttack2_1[] = {
    {56,  8,   40, 8 },
    {40,  16,  56, 8 },
    {136, 16,  16, 8 },
    {32,  24,  56, 16},
    {136, 24,  32, 8 },
    {136, 32,  40, 8 },
    {56,  40,  40, 8 },
    {112, 40,  72, 16},
    {120, 56,  72, 8 },
    {136, 64,  64, 8 },
    {144, 72,  56, 16},
    {104, 80,  24, 8 },
    {112, 88,  24, 8 },
    {152, 88,  48, 8 },
    {120, 96,  80, 8 },
    {136, 104, 64, 8 }
};
constexpr AttackBox kAttack2_2[] = {
    {56,  8,   40, 8 },
    {40,  16,  48, 8 },
    {136, 16,  8,  8 },
    {32,  24,  56, 16},
    {136, 24,  24, 8 },
    {136, 32,  32, 8 },
    {56,  40,  40, 8 },
    {112, 40,  72, 16},
    {120, 56,  72, 8 },
    {144, 64,  48, 8 },
    {144, 72,  56, 16},
    {104, 80,  24, 8 },
    {112, 88,  24, 8 },
    {152, 88,  48, 8 },
    {120, 96,  80, 8 },
    {136, 104, 64, 8 }
};
constexpr AttackBox kAttack2_3[] = {
    {48,  16,  8,  8 },
    {40,  32,  16, 8 },
    {152, 32,  8,  8 },
    {56,  40,  8,  8 },
    {144, 40,  24, 8 },
    {136, 48,  32, 8 },
    {144, 56,  40, 16},
    {144, 72,  48, 8 },
    {104, 80,  24, 8 },
    {144, 80,  32, 8 },
    {184, 80,  16, 8 },
    {112, 88,  24, 8 },
    {152, 88,  48, 8 },
    {120, 96,  80, 8 },
    {136, 104, 64, 8 }
};
constexpr AttackBox kAttack3_0[] = {
    {112, 53, 31, 29}
};
constexpr AttackBox kAttack3_1[] = {
    {115, 48, 70, 32}
};
constexpr AttackBox kAttack3_2[] = {
    {115, 49, 60, 32}
};
constexpr AttackBox kAttack3_3[] = {
    {112, 54, 30, 29}
};
struct AttackBoxList {
	const AttackBox* boxes;
	int count;
};
template<int N> constexpr AttackBoxList BoxList(const AttackBox (&boxes)[N]) { return {boxes, N}; }
constexpr AttackBoxList kAttackBoxes[3][4] = {
    {BoxList(kAttack1_0), BoxList(kAttack1_1), BoxList(kAttack1_2), BoxList(kAttack1_3)},
    {BoxList(kAttack2_0), BoxList(kAttack2_1), BoxList(kAttack2_2), BoxList(kAttack2_3)},
    {BoxList(kAttack3_0), BoxList(kAttack3_1), BoxList(kAttack3_2), BoxList(kAttack3_3)}
};
bool IsAttackHitActive(const PlayerState& state) { return state.normalSwordActive && state.swordSwingTimer <= kSwordHitStart && state.swordSwingTimer >= kSwordHitEnd; }
AttackBoxList GetAttackBoxes(const PlayerState& state) {
	const int stage = state.swordComboStage >= 1 && state.swordComboStage <= 3 ? state.swordComboStage : 1;
	int frame = (kSwordSwingFrames - state.swordSwingTimer) * kPlayerAttackFrames / kSwordSwingFrames;
	if (frame < 0)
		frame = 0;
	if (frame >= kPlayerAttackFrames)
		frame = kPlayerAttackFrames - 1;
	return kAttackBoxes[stage - 1][frame];
}
AttackBox ToWorldAttackBox(const PlayerState& state, const AttackBox& b) {
	const float anchor = state.swordComboStage == 3 ? 100.0f : state.swordComboStage == 2 ? 106.0f : 140.0f;
	const float localX = state.player.direction == 1 ? b.x - anchor : anchor - b.x - b.w;
	return {
	    state.player.x + kPlayerHalfWidth + (localX - kAttackHitPadding) * kPlayerDrawScale, state.player.y + kPlayerHeight + (b.y - kPlayerFrameSize - kAttackHitPadding) * kPlayerDrawScale,
	    (b.w + kAttackHitPadding * 2) * kPlayerDrawScale, (b.h + kAttackHitPadding * 2) * kPlayerDrawScale};
}
} // namespace
bool IsSwordHitTarget(const PlayerState& state, float targetX, float targetY, float targetWidth, float targetHeight, float* hitX, float* hitY) {
	if (state.swordHitBoss || !IsAttackHitActive(state))
		return false;
	const auto list = GetAttackBoxes(state);
	for (int i = 0; i < list.count; ++i) {
		const auto b = ToWorldAttackBox(state, list.boxes[i]);
		if (!IsHit(b.x, b.y, b.w, b.h, targetX, targetY, targetWidth, targetHeight))
			continue;
		if (hitX)
			*hitX = (fmaxf(b.x, targetX) + fminf(b.x + b.w, targetX + targetWidth)) * 0.5f;
		if (hitY)
			*hitY = (fmaxf(b.y, targetY) + fminf(b.y + b.h, targetY + targetHeight)) * 0.5f;
		return true;
	}
	return false;
}
void DrawPlayerAttackHitboxes(const PlayerState& state, int shakeX, int shakeY) {
	if (!IsAttackHitActive(state))
		return;
	const auto list = GetAttackBoxes(state);
	for (int i = 0; i < list.count; ++i) {
		const auto b = ToWorldAttackBox(state, list.boxes[i]);
		Novice::DrawBox((int)b.x + shakeX, (int)b.y + shakeY, (int)b.w, (int)b.h, 0.0f, 0x66EFFFFFu, kFillModeWireFrame);
	}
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
	}
	else {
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
			}
			else {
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
	const bool drawn = DrawPose(state.player.x, state.player.y, pose, shakeX, shakeY, color);
	// 3段目画像が未配置でも、待機画像と簡易の蹴り描画で動作確認できる。
	if (drawn && !clashing && state.swordComboStage == 3 && state.swordSwingTimer > 0 && pose.sourceWidth == kPlayerFrameSize) {
		const float reach = state.swordSwingTimer <= 12 && state.swordSwingTimer >= 5 ? 74.0f : 35.0f;
		const int x = (int)(state.player.x + kPlayerHalfWidth) + shakeX;
		const int y = (int)(state.player.y + 35.0f) + shakeY;
		Novice::DrawLine(x, y + 10, x + (int)(state.player.direction * reach), y - 2, color);
	}
	return drawn;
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

// 友達の蹴り衝撃波を全シーンで共通描画（演出のみ）。
void DrawPlayerKickWave(const PlayerState& state, int shakeX, int shakeY) {
	const auto& kickWave = state.kickWave;
	const int kickWaveDirection = state.kickWaveDirection;
	if (kickWave.timer > 0) {
		const int elapsed = kKickWaveFrames - kickWave.timer;
		const float t = (float)elapsed / kKickWaveFrames;
		const float cx = kickWave.x + kickWaveDirection * elapsed * kKickWaveSpeed + shakeX;
		const float cy = kickWave.y + shakeY;
		const float rx = 18.0f + 28.0f * t;
		const float ry = 30.0f + 65.0f * t;
		const int alpha = (int)(230.0f * (1.0f - t));
		Novice::SetBlendMode(kBlendModeAdd);
		for (int layer = 0; layer < 3; ++layer) {
			const float offset = (float)layer * 5.0f;
			const unsigned int color = WithAlpha(layer == 0 ? 0xC5F4FF00u : 0x247BFF00u, layer == 0 ? alpha : alpha / 2);
			for (int i = 0; i < 24; ++i) {
				const float a = -1.35f + 2.7f * i / 24.0f;
				const float b = -1.35f + 2.7f * (i + 1) / 24.0f;
				Novice::DrawLine(
				    (int)(cx + kickWaveDirection * (cosf(a) * rx - offset)), (int)(cy + sinf(a) * ry), (int)(cx + kickWaveDirection * (cosf(b) * rx - offset)), (int)(cy + sinf(b) * ry), color);
			}
		}
		Novice::SetBlendMode(kBlendModeNormal);
	}
}

// 被ダメージ後の無敵時間。
void TickPlayerInvincibility(Player& player) {
	if (player.invincibleTimer > 0)
		--player.invincibleTimer;
}
void FreezePlayer(PlayerState& state) {
	state.player.velocityY = 0.0f;
	CancelPlayerActions(state);
}
// 拘束中は尾の位置へ引き寄せられる。
void UpdateBoundPlayer(Player& player, float groundX) {
	float tx = groundX - kPlayerHalfWidth;
	float ty = kGroundY - kPlayerHeight;
	float dx = tx - player.x;
	float dy = ty - player.y;
	float len = sqrtf(dx * dx + dy * dy);
	if (len > 0.001f) {
		float speed = len < 4.0f ? len : 4.0f;
		player.x += dx / len * speed;
		player.y += dy / len * speed;
	}
	if (player.x < 0.0f)
		player.x = 0.0f;
	if (player.x > kWidth - kPlayerWidth)
		player.x = kWidth - kPlayerWidth;
	if (player.y < 0.0f)
		player.y = 0.0f;
	if (player.y > kGroundY - kPlayerHeight)
		player.y = kGroundY - kPlayerHeight;
	player.velocityY = 0.0f;
	player.onGround = (player.y >= kGroundY - kPlayerHeight);
	if (player.onGround)
		player.jumpCount = 0;
}
// 撃破演出中は入力を受けず、自然に着地する。
void UpdatePlayerAfterVictory(Player& player) {
	player.velocityY += kGravity;
	player.y += player.velocityY;
	if (player.y >= kGroundY - kPlayerHeight) {
		player.y = kGroundY - kPlayerHeight;
		player.velocityY = 0;
		player.onGround = true;
	}
	++player.animTimer;
}
void ResetPlayerAfterVictory(PlayerState& state) {
	CancelPlayerActions(state);
	state.swordHitBoss = false;
	state.dashCooldown = state.counterCooldown = 0;
	state.dashWave = {};
	for (auto& image : state.dashImages)
		image = {};
	state.player.invincibleTimer = 0;
}
// 拘束専用画像：横4コマ、1コマ256×256、足元基準。
bool DrawBoundPlayer(const Player& player, int timer, int shakeX, int shakeY) {
	const int texture = ResourceManager::LoadTexture("./Resources/images/Boss_B_Dragon/ryu_kousoku.png");
	if (texture < 0)
		return false;
	const int size = 256;
	const int frame = (timer / 8) % 4;
	const int x = (int)(player.x + kPlayerHalfWidth - 128.0f) + shakeX;
	const int y = (int)(player.y + kPlayerHeight - size) + shakeY;
	Novice::DrawQuad(x, y, x + size, y, x, y + size, x + size, y + size, frame * size, 0, size, size, texture, 0xFFFFFFFFu);
	return true;
}
