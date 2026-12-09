#include "BossTutorial.h"

#include "../../Player/player.h"
#include "../../Effect/effect.h"
#include "../../ResourceManager/ResourceManager.h"
#include "../../Controller/Controller.h"
#include <algorithm>

namespace BossTutorial {
namespace {

const int kSpriteFrameCount = 3;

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
			tutorial.sandbagVisible = false;
		}
	}
}

void CheckSandbagHit(State& tutorial, GameState& gameState) {
	if (!tutorial.sandbagVisible || tutorial.animation == SandbagAnimation::Damages) {
		return;
	}

	if (!IsSwordHitTarget(static_cast<const PlayerState&>(gameState),
		tutorial.sandbagX, tutorial.sandbagY,
		kTutorialSandbagWidth, kTutorialSandbagHeight)) {
		return;
	}

	// 同じ攻撃判定が複数フレーム続いても、アニメーション中の連続減算を防ぐ。
	if (tutorial.animation == SandbagAnimation::Break) {
		return;
	}

	tutorial.sandbagHP -= kTutorialSwordDamage;
	if (tutorial.sandbagHP < 0) {
		tutorial.sandbagHP = 0;
	}

	gameState.swordHitBoss = true;
	gameState.swordHitFlashTimer = 8;
	if (tutorial.menuStep == 2 && tutorial.menuFadeTimer < 0) tutorial.menuFadeTimer = 0;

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
	// 4つの操作を順番に案内し、すべて完了したらEnter / Xでボス選択へ進む。
	if (tutorial.menuStep >= 4) {
		const bool enter = (preKeys[DIK_RETURN] == 0 && keys[DIK_RETURN] != 0);
		const bool controllerX = Controller::IsPressed(Controller::Button::kPadButton12);
		if (enter || controllerX) currentScene = SCENE_BOSS_SELECT;
		return;
	}

	// プレイヤーの基本処理はBossAと同じ通常モードに統一する。
	UpdateEffectTimers(gameState);
	const PlayerInput input = ReadPlayerInput(
		keys, preKeys, leftMousePressed, rightMousePressed, PlayerAttackMode::Normal);
	QueuePlayerInput(gameState, input, PlayerAttackMode::Normal);

	// 現在表示中の項目だけを達成対象にする。
	if (tutorial.menuFadeTimer < 0) {
		if (tutorial.menuStep == 0 && input.moveX != 0.0f) tutorial.menuFadeTimer = 0;
		else if (tutorial.menuStep == 1 && input.jumpPressed) tutorial.menuFadeTimer = 0;
		else if (tutorial.menuStep == 3 && input.dashPressed) tutorial.menuFadeTimer = 0;
	}

	float gameSpeed = 1.0f;
	if (gameState.hitStopTimer > 0) {
		gameSpeed = 0.0f;
		--gameState.hitStopTimer;
	} else if (gameState.slowTimer > 0) {
		gameSpeed = kCounterSlowScale;
		--gameState.slowTimer;
	}

	gameState.gameFrameAccumulator += gameSpeed;
	if (tutorial.menuFadeTimer >= 0) {
		++tutorial.menuFadeTimer;
		if (tutorial.menuFadeTimer >= 36) {
			++tutorial.menuStep;
			tutorial.menuFadeTimer = -1;
		}
	}

	if (gameState.gameFrameAccumulator >= 1.0f) {
		gameState.gameFrameAccumulator -= 1.0f;

		// BossAと同じ通常プレイヤー更新。
		UpdatePlayer(gameState, input);

		// 無敵時間もBossAと同じく、ゲームフレーム単位で減らす。
		if (gameState.player.invincibleTimer > 0) {
			--gameState.player.invincibleTimer;
		}

		CheckSandbagHit(tutorial, gameState);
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
		Novice::DrawQuad(
			0, (int)kGroundY + shakeY,
			kWidth, (int)kGroundY + shakeY,
			0, kHeight + shakeY,
			kWidth, kHeight + shakeY,
			0, 896, 1920, 184,
			groundHandle, 0xFFFFFFFFu);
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
			Novice::DrawQuad(
				drawX, drawY,
				drawX + frameWidth, drawY,
				drawX, drawY + frameHeight,
				drawX + frameWidth, drawY + frameHeight,
				sourceX, 0, frameWidth, frameHeight,
				texture, 0xFFFFFFFFu);
		}
	}

	DrawPlayerDashEffects(gameState, shakeX, shakeY);
	DrawPlayerKickWave(gameState, shakeX, shakeY);
	if (gameState.player.invincibleTimer == 0 || (gameState.player.invincibleTimer / 5) % 2 == 0) {
		DrawPlayerSprite(gameState, shakeX, shakeY);
	}

	// ESCのすぐ下に、現在の操作項目を1つだけ表示する。
	// 画像名はASCIIに統一し、Windows環境での文字コード差による読み込み失敗を防ぐ。
	static const int menuTextures[4] = {
		ResourceManager::LoadTexture("./Resources/images/Tutorial/TutorialMenu1.png"),
		ResourceManager::LoadTexture("./Resources/images/Tutorial/TutorialMenu2.png"),
		ResourceManager::LoadTexture("./Resources/images/Tutorial/TutorialMenu3.png"),
		ResourceManager::LoadTexture("./Resources/images/Tutorial/TutorialMenu4.png")
	};
	constexpr int menuX = 24;
	constexpr int menuY = 82;
	constexpr int menuWidth = 700;
	constexpr int menuHeight = 50;
	if (tutorial.menuStep < 4) {
		const int texture = menuTextures[tutorial.menuStep];
		if (texture >= 0) {
			float alpha = 1.0f;
			int sourceX = 0;
			if (tutorial.menuFadeTimer >= 0) {
				sourceX = 700; // 右半分がチェックマーク付き。
				const float t = static_cast<float>(tutorial.menuFadeTimer) / 36.0f;
				const float clampedT = (std::max)(0.0f, (std::min)(1.0f, t));
				const float eased = clampedT * clampedT * (3.0f - 2.0f * clampedT); // SmoothStep
				alpha = 1.0f - eased;
			}
			const unsigned int opacity = static_cast<unsigned int>(255.0f * alpha);
			const unsigned int color = 0xFFFFFF00u | opacity;
			// 素材は1400x100。左/右700x100を700x50で表示する。
			Novice::DrawQuad(
				menuX, menuY,
				menuX + menuWidth, menuY,
				menuX, menuY + menuHeight,
				menuX + menuWidth, menuY + menuHeight,
				sourceX, 0, menuWidth, 100,
				texture, color);
		}
	}
	else {
		static const int endTexture = ResourceManager::LoadTexture("./Resources/images/Tutorial/TutorialEnd.png");
		if (endTexture >= 0) {
			Novice::DrawSprite(menuX, menuY, endTexture, 0.5f, 0.5f, 0.0f, 0xFFFFFFFFu);
		}
	}
}

} // namespace BossTutorial
