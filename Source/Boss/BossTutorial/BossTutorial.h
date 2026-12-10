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

enum class SandbagAnimation { Normal, Break, Damages };

struct State {
	float sandbagX = kTutorialSandbagX;
	float sandbagY = 0.0f;
	int sandbagHP = kTutorialSandbagMaxHP;
	bool sandbagVisible = true;
	SandbagAnimation animation = SandbagAnimation::Normal;
	int animationFrame = 0;
	int animationTimer = 0;
	bool clashCleared = false;
	int attackCycle = 0;
	int normalHits = 0;
	int damageTimer = 0;
	int clashTimer = 0;
	int clashClicks = 0;
	int retryTimer = 0;
	int shakeX = 0;
	int shakeY = 0;
};

// 完了判定はガイド描画・シーン遷移で共通化する。
inline bool IsCompleted(const State& tutorial) { return tutorial.normalHits > 0 && tutorial.clashCleared; }

void Reset(State& tutorial, GameState& gameState);
void Update(State& tutorial, GameState& gameState, Scene& currentScene, const char keys[], const char preKeys[], bool leftMousePressed, bool rightMousePressed);
void Draw(const State& tutorial, const GameState& gameState);

} // namespace BossTutorial
