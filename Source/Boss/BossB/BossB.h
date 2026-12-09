#pragma once
#include "../../Game/game.h"
#include <memory>

namespace BossB {
	namespace DragonDetail {
		struct Battle;
	}
	// 龍専用の状態を所有する。鬼・チュートリアルのGameStateと分離。
	struct State {
		State();
		~State();
		std::unique_ptr<DragonDetail::Battle> battle;
	};
	enum class Result { Fighting, Cleared, GameOver };
	Result GetResult(const State& boss);
	void Reset(State& boss);
	void Release(State& boss);
	void Update(State& boss, const char keys[], const char preKeys[], bool leftMousePressed, bool rightMousePressed);
	void Draw(const State& boss);
} // namespace BossB

namespace BossB::HitEffect {
	// 命中演出の状態は戦闘ごとに保持する。
	struct HitPopup { float x, y; int damage, timer; };
	struct State {
		HitPopup hitPopups[16] = {};
		int hitPopupIndex = 0;
	};
	void Add(State& state, float x, float y, int damage, int& hitStopTimer,
		int& shakeTimer, int& shakeTotalFrames, float& shakeMaxPower);
	void Update(State& state);
	void Draw(const State& state, int shakeX, int shakeY);
	void DrawSpriteFlash(int x, int y, int srcX, int width, int height, int texture, float scaleX, float scaleY);
	void DrawQuadFlash(int x, int y, int srcX, int width, int height, int texture);
}
