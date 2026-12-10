#include "BossTutorial.h"

#include "../../Controller/Controller.h"
#include "../../Effect/effect.h"
#include "../../Player/player.h"
#include "../../ResourceManager/ResourceManager.h"
#include <algorithm>

// Debug専用の文字描画。Releaseでは引数も評価せず、描画しない。
#if defined(_DEBUG)
#define DEBUG_SCREEN_PRINTF(...) Novice::ScreenPrintf(__VA_ARGS__)
#else
// 変数の参照を残し、未使用変数の警告を防ぐ。
#define DEBUG_SCREEN_PRINTF(...)                                                                                                                                                                       \
	do {                                                                                                                                                                                               \
		if (false) {                                                                                                                                                                                   \
			Novice::ScreenPrintf(__VA_ARGS__);                                                                                                                                                         \
		}                                                                                                                                                                                              \
	} while (false)
#endif

namespace BossTutorial {
namespace {

const int kSpriteFrameCount = 3;
constexpr int kClashFrames = 90;
constexpr float kPracticeX = 1350.0f;
constexpr int kWarningFrames = 60;
constexpr int kActiveFrames = 18;
constexpr int kCycleFrames = 150;
constexpr int kClashRequiredClicks = 8;
constexpr float kClashFallSpeed = 22.0f;
float ClampClash(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
void ClashShake(GameState& state, int frames, float power) {
	state.shakeTimer = state.shakeTotalFrames = frames;
	state.shakeMaxPower = power;
}

int GetAnimationTexture(SandbagAnimation animation) {
	switch (animation) {
	case SandbagAnimation::Break:
		return ResourceManager::LoadTexture("./Resources/images/Tutorial/PunchingBagBreak.png");
	case SandbagAnimation::Damages:
		return ResourceManager::LoadTexture("./Resources/images/Tutorial/PunchingBagDamages.png");
	case SandbagAnimation::Normal:
	default:
		return ResourceManager::LoadTexture("./Resources/images/Tutorial/PunchingBag.png");
	}
}

void StartAnimation(State& tutorial, SandbagAnimation animation) {
	tutorial.animation = animation;
	tutorial.animationFrame = 0;
	tutorial.animationTimer = 0;
}

void UpdateSandbagAnimation(State& tutorial) {
	if (!tutorial.sandbagVisible) {
		return;
	}

	++tutorial.animationTimer;
	if (tutorial.animationTimer < kTutorialAnimationFrameDuration) {
		return;
	}
	tutorial.animationTimer = 0;
	++tutorial.animationFrame;

	if (tutorial.animation == SandbagAnimation::Normal) {
		tutorial.animationFrame %= kSpriteFrameCount;
		return;
	}

	if (tutorial.animationFrame >= kSpriteFrameCount) {
		if (tutorial.animation == SandbagAnimation::Break) {
			StartAnimation(tutorial, SandbagAnimation::Normal);
		} else {
			// HP 0 の破壊アニメーションを最後まで再生してから消す。
			tutorial.sandbagHP = kTutorialSandbagMaxHP;
			StartAnimation(tutorial, SandbagAnimation::Normal);
		}
	}
}

void CheckSandbagHit(State& tutorial, GameState& gameState) {
	if (!tutorial.sandbagVisible || tutorial.animation == SandbagAnimation::Damages) {
		return;
	}

	if (!IsSwordHitTarget(static_cast<const PlayerState&>(gameState), tutorial.sandbagX, tutorial.sandbagY, kTutorialSandbagWidth, kTutorialSandbagHeight)) {
		return;
	}

	// 同じ攻撃判定が複数フレーム続いても、アニメーション中の連続減算を防ぐ。
	if (tutorial.animation == SandbagAnimation::Break) {
		return;
	}

	++tutorial.normalHits;
	if (tutorial.menuStep == 2 && tutorial.menuFadeTimer < 0)
		tutorial.menuFadeTimer = 0;
	tutorial.damageTimer = 40;
	tutorial.sandbagHP -= kTutorialSwordDamage;
	if (tutorial.sandbagHP < 0) {
		tutorial.sandbagHP = 0;
	}

	gameState.swordHitBoss = true;
	gameState.swordHitFlashTimer = 8;

	if (tutorial.sandbagHP == 0) {
		StartAnimation(tutorial, SandbagAnimation::Damages);
	} else {
		StartAnimation(tutorial, SandbagAnimation::Break);
	}
}

} // namespace

void Reset(State& tutorial, GameState& gameState) {
	tutorial = {};
	tutorial.sandbagX = kTutorialSandbagX;
	tutorial.sandbagY = kGroundY - kTutorialSandbagHeight + 90.0f;
	tutorial.sandbagHP = kTutorialSandbagMaxHP;
	tutorial.sandbagVisible = true;
	tutorial.animation = SandbagAnimation::Normal;

	gameState = {};
	ResetPlayer(gameState.player, kTutorialPlayerStartX);
	gameState.shakeTotalFrames = kCounterShakeFrames;
	gameState.shakeMaxPower = kCounterShakePower;
}

void Update(State& tutorial, GameState& gameState, Scene& currentScene, const char keys[], const char preKeys[], bool leftMousePressed, bool rightMousePressed) {
	// 4項目完了後、終了案内と同じ条件でボス選択へ進む。
	if (IsCompleted(tutorial) && ((!preKeys[DIK_RETURN] && keys[DIK_RETURN]) || Controller::IsPressed(Controller::Button::kPadButton12))) {
		currentScene = SCENE_BOSS_SELECT;
		return;
	}
	if (tutorial.damageTimer > 0)
		--tutorial.damageTimer;
	// プレイヤーの基本処理はBossAと同じ通常モードに統一する。
	UpdateEffectTimers(gameState);
	PlayerInput input = ReadPlayerInput(keys, preKeys, leftMousePressed, rightMousePressed, PlayerAttackMode::Normal);
	// チュートリアル限定：右クリックによる攻撃入力も維持する。
	input.attackPressed |= rightMousePressed;
	// Develop3の4段階操作練習。攻撃だけはサンドバッグへの命中で達成する。
	if (tutorial.menuFadeTimer < 0) {
		if (tutorial.menuStep == 0 && input.moveX != 0.0f)
			tutorial.menuFadeTimer = 0;
		else if (tutorial.menuStep == 1 && input.jumpPressed)
			tutorial.menuFadeTimer = 0;
		else if (tutorial.menuStep == 3 && input.dashPressed)
			tutorial.menuFadeTimer = 0;
	}
	if (tutorial.menuFadeTimer >= 0) {
		++tutorial.menuFadeTimer;
		if (tutorial.menuFadeTimer >= 36) {
			++tutorial.menuStep;
			tutorial.menuFadeTimer = -1;
		}
	}
	// 鬼本体は生成せず、サンドバッグで鍔迫り合いを練習する。
	if (tutorial.clashTimer > 0) {
		const float floorY = kGroundY - kPlayerHeight;
		gameState.player.y = ClampClash(gameState.player.y + kClashFallSpeed, 0.0f, floorY);
		gameState.player.onGround = gameState.player.y >= floorY;
		if (gameState.player.onGround)
			gameState.player.jumpCount = 0;
		gameState.player.velocityY = gameState.player.onGround ? 0.0f : kClashFallSpeed;
		if (input.attackPressed && tutorial.clashClicks < kClashRequiredClicks) {
			++tutorial.clashClicks;
			ClashShake(gameState, 4, 5.0f);
		}
		if (tutorial.clashClicks >= kClashRequiredClicks && gameState.player.onGround) {
			PlayPlayerSE(PlayerSE::Clash);
			tutorial.clashCleared = true;
			tutorial.clashTimer = 0;
			ClashShake(gameState, 16, 18.0f);
			tutorial.retryTimer = 90;
			tutorial.attackCycle = 0;
		} else if (tutorial.clashClicks < kClashRequiredClicks && --tutorial.clashTimer <= 0) {
			tutorial.clashClicks = 0;
			tutorial.retryTimer = 45;
			tutorial.attackCycle = 0;
		}
		return;
	}
	if (tutorial.retryTimer > 0)
		--tutorial.retryTimer;
	QueuePlayerInput(gameState, input, PlayerAttackMode::Normal);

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

		// BossAと同じ通常プレイヤー更新。
		UpdatePlayer(gameState, input);

		// 無敵時間もBossAと同じく、ゲームフレーム単位で減らす。
		if (gameState.player.invincibleTimer > 0) {
			--gameState.player.invincibleTimer;
		}

		// 左は通常攻撃専用。右は予告後の攻撃中だけ鍔迫り合い可能。
		CheckSandbagHit(tutorial, gameState);
		const float cx = gameState.player.x + kPlayerHalfWidth;
		const float cy = gameState.player.y + kPlayerHalfHeight;
		const float dx = cx - (kPracticeX + kTutorialSandbagWidth * 0.5f);
		const bool nearby = dx > -300.0f && dx < 300.0f;
		if (tutorial.retryTimer == 0 && nearby) {
			if (++tutorial.attackCycle >= kCycleFrames)
				tutorial.attackCycle = 0;
			const bool active = tutorial.attackCycle >= kWarningFrames && tutorial.attackCycle < kWarningFrames + kActiveFrames;
			const bool facing = dx < 0.0f ? gameState.player.direction == 1 : gameState.player.direction == -1;
			if (active && facing && dx > -190.0f && dx < 190.0f && cy > kGroundY - 230.0f && gameState.normalSwordActive && gameState.swordSwingTimer > 0) {
				tutorial.clashTimer = kClashFrames;
				tutorial.clashClicks = 0;
				CancelPlayerActions(gameState);
				gameState.player.velocityY = 0.0f;
				ClashShake(gameState, 12, 10.0f);
				return;
			}
		} else
			tutorial.attackCycle = 0;

		UpdateSandbagAnimation(tutorial);
	}

	if (gameState.player.hp <= 0) {
		currentScene = SCENE_GAMEOVER;
	}
}

void Draw(const State& tutorial, const GameState& gameState) {
	const int shakeX = gameState.shakeX;
	const int shakeY = gameState.shakeY;

	// 背景を先に描画し、その上に地面を重ねる。
	static const int backgroundHandle = ResourceManager::LoadTexture("./Resources/images/Tutorial/haikei_Tutorial.png");
	static const int groundHandle = ResourceManager::LoadTexture("./Resources/images/Tutorial/jimen_Tutorial.png");
	if (backgroundHandle >= 0) {
		Novice::DrawSprite(0, 0, backgroundHandle, 1.0f, 1.0f, 0.0f, 0xFFFFFFFF);
	}
	if (groundHandle >= 0) {
		// BossBと同じ方式：画像の地面部分(896～1080px)だけを切り出し、
		// ゲーム内の接地判定 kGroundY に上端を合わせて描画する。
		Novice::DrawQuad(0, (int)kGroundY + shakeY, kWidth, (int)kGroundY + shakeY, 0, kHeight + shakeY, kWidth, kHeight + shakeY, 0, 896, 1920, 184, groundHandle, 0xFFFFFFFFu);
	}

	if (tutorial.sandbagVisible) {
		const int texture = GetAnimationTexture(tutorial.animation);
		if (texture >= 0) {
			// 384x256の横並びシートから、128x256の1コマだけを切り出す。
			// DrawQuadで描画先も128x256に固定し、横方向への引き伸ばしを防ぐ。
			const int frameWidth = (int)kTutorialSandbagWidth;
			const int frameHeight = (int)kTutorialSandbagHeight;
			const int drawX = (int)tutorial.sandbagX + shakeX;
			const int drawY = (int)tutorial.sandbagY + shakeY;
			const int sourceX = tutorial.animationFrame * frameWidth;
			Novice::DrawQuad(drawX, drawY, drawX + frameWidth, drawY, drawX, drawY + frameHeight, drawX + frameWidth, drawY + frameHeight, sourceX, 0, frameWidth, frameHeight, texture, 0xFFFFFFFFu);
		}
	}

	// 右のサンドバッグと攻撃予告・攻撃範囲（鬼の画像は使用しない）。
	const int bx = static_cast<int>(kPracticeX) + shakeX;
	const int by = static_cast<int>(tutorial.sandbagY) + shakeY;
	const bool active = tutorial.attackCycle >= kWarningFrames && tutorial.attackCycle < kWarningFrames + kActiveFrames;
	const bool warning = tutorial.attackCycle > 0 && tutorial.attackCycle < kWarningFrames;
	const int bag = GetAnimationTexture(active ? SandbagAnimation::Break : SandbagAnimation::Normal);
	if (bag >= 0)
		Novice::DrawQuad(bx, by, bx + 128, by, bx, by + 256, bx + 128, by + 256, ((tutorial.attackCycle / 8) % 3) * 128, 0, 128, 256, bag, 0xFFFFFFFFu);
	if (warning || active) {
		const int ax = bx + 64;
		const int ay = static_cast<int>(kGroundY) - 210 + shakeY;
		Novice::DrawBox(ax - 190, ay, 380, 210, 0.0f, active ? 0xFFAA4455u : 0xFFCC3344u, kFillModeSolid);
		Novice::DrawBox(ax - 190, ay, 380, 210, 0.0f, 0xFFD060FFu, kFillModeWireFrame);
	}
	if (tutorial.damageTimer > 0) {
		static const int digits = ResourceManager::LoadTexture("./Resources/images/damage/DamageNumber.png");
		const int x = static_cast<int>(tutorial.sandbagX) + 40 + shakeX;
		const int y = static_cast<int>(tutorial.sandbagY) - 40 - (40 - tutorial.damageTimer) + shakeY;
		if (digits >= 0)
			for (int i = 0; i < 2; ++i) {
				const int dx = x + i * 24;
				Novice::DrawQuad(dx, y, dx + 32, y, dx, y + 32, dx + 32, y + 32, (i == 0 ? 1 : 0) * 32, 0, 32, 32, digits, 0xFFFFFFFFu);
			}
	}
	DrawPlayerDashEffects(gameState, shakeX, shakeY);
	DrawPlayerKickWave(gameState, shakeX, shakeY);
	if (gameState.player.invincibleTimer == 0 || (gameState.player.invincibleTimer / 5) % 2 == 0) {
		DrawPlayerSprite(gameState, shakeX, shakeY, tutorial.clashTimer > 0, 0xFFFFFFFFu, true, kClashFrames - tutorial.clashTimer);
	}

	// 本番と同じ連打・残り時間ゲージ。Releaseでも描画する。
	if (tutorial.clashTimer > 0) {
		const int x = (int)ClampClash((gameState.player.x + kPlayerHalfWidth + kPracticeX + kTutorialSandbagWidth * 0.5f) * 0.5f - 100.0f + shakeX, 8.0f, kWidth - 208.0f);
		const int y = (int)ClampClash(gameState.player.y - 65.0f + shakeY, 8.0f, kHeight - 55.0f);
		Novice::DrawBox(x, y, 200, 16, 0.0f, 0x333333FFu, kFillModeSolid);
		Novice::DrawBox(x, y, 200 * tutorial.clashClicks / kClashRequiredClicks, 16, 0.0f, 0xFFD060FFu, kFillModeSolid);
		Novice::DrawBox(x, y + 22, 200, 6, 0.0f, 0x333333FFu, kFillModeSolid);
		Novice::DrawBox(x, y + 22, 200 * tutorial.clashTimer / kClashFrames, 6, 0.0f, 0x77CFFFFFu, kFillModeSolid);
	}
	const int guideFrame = tutorial.clashTimer > 0 ? 1 : tutorial.clashCleared && tutorial.normalHits > 0 ? 4 : tutorial.clashCleared ? 3 : tutorial.retryTimer > 0 ? 2 : 0;
	static const int clashGuide = ResourceManager::LoadTexture("./Resources/images/Tutorial/ClashGuide.png");
	if (clashGuide >= 0)
		Novice::DrawQuad(660, 90, 1260, 90, 660, 170, 1260, 170, 0, guideFrame * 80, 600, 80, clashGuide, 0xFFFFFFFFu);
	// コントローラー操作説明を画面右上に固定表示する。
	static const int controllerGuide = ResourceManager::LoadTexture("./Resources/images/Tutorial/kontoro-ra-.png");
	if (controllerGuide >= 0) {
		Novice::DrawSprite(kWidth - 500 - 30, 20, controllerGuide, 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
	}

	// Develop3の4項目メニュー。各画像は左半分が未達成、右半分が達成済み。
	static const int menuTextures[4] = {
	    ResourceManager::LoadTexture("./Resources/images/Tutorial/TutorialMenu1.png"), ResourceManager::LoadTexture("./Resources/images/Tutorial/TutorialMenu2.png"),
	    ResourceManager::LoadTexture("./Resources/images/Tutorial/TutorialMenu3.png"), ResourceManager::LoadTexture("./Resources/images/Tutorial/TutorialMenu4.png")};
	constexpr int menuX = 24, menuY = 82, menuW = 525, menuH = 75, rowGap = 84;
	for (int i = 0; i < 4; ++i) {
		const bool completed = i < tutorial.menuStep;
		const bool fading = (i == tutorial.menuStep && tutorial.menuFadeTimer >= 0);
		const int sourceX = completed ? 700 : 0;
		int alpha = 255;
		if (fading) {
			const float t = (std::min)(1.0f, static_cast<float>(tutorial.menuFadeTimer) / 36.0f);
			const float eased = t * t * (3.0f - 2.0f * t);
			alpha = static_cast<int>(255.0f * (1.0f - eased));
		}
		if (menuTextures[i] >= 0) {
			const int y = menuY + i * rowGap;
			Novice::DrawQuad(menuX, y, menuX + menuW, y, menuX, y + menuH, menuX + menuW, y + menuH, sourceX, 0, 700, 100, menuTextures[i], WithAlpha(0xFFFFFFFFu, alpha));
		}
	}
	if (IsCompleted(tutorial)) {
		static const int endTexture = ResourceManager::LoadTexture("./Resources/images/Tutorial/TutorialEnd.png");
		if (endTexture >= 0)
			Novice::DrawSprite(menuX, menuY + 4 * rowGap, endTexture, 0.75f, 0.75f, 0.0f, 0xFFFFFFFFu);
	}
	if (!tutorial.sandbagVisible) {
	}
}

} // namespace BossTutorial
