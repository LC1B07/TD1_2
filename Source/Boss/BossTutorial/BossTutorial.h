#pragma once

#include "../../Game/game.h"

namespace BossTutorial {

	const float kTutorialPlayerStartX = 100.0f;
	const float kTutorialSandbagX = 500.0f;
	const float kTutorialSandbagWidth = 128.0f;
	const float kTutorialSandbagHeight = 256.0f;
	const int kTutorialSandbagMaxHP = 300;
	const int kTutorialSwordDamage = 10;
	const int kTutorialAnimationFrameDuration = 8;

	enum class SandbagAnimation {
		Normal,
		Break,
		Damages
	};

struct State {
	float sandbagX = kTutorialSandbagX;
	float sandbagY = 0.0f;
	int sandbagHP = kTutorialSandbagMaxHP;
	bool sandbagVisible = true;
	SandbagAnimation animation = SandbagAnimation::Normal;
	int animationFrame = 0;
	int animationTimer = 0;
	int shakeX = 0;
	int shakeY = 0;
	// 右側の練習用攻撃・鍔迫り合い制御で使用する状態
	int normalHits = 0;
	int damageTimer = 0;
	int retryTimer = 0;
	int attackCycle = 0;
	int clashTimer = 0;
	int clashClicks = 0;
	int menuStep = 0; // 0:移動、1:ジャンプ、2:攻撃、3:ダッシュ、4:完了
	int menuFadeTimer = -1; // -1:通常表示、0以上:チェック表示のフェードアウト
};

	void Reset(State& tutorial, GameState& gameState);
	void Update(State& tutorial, GameState& gameState, Scene& currentScene, const char keys[], const char preKeys[], bool leftMousePressed, bool rightMousePressed);
	void Draw(const State& tutorial, const GameState& gameState);

} // namespace BossTutorial
