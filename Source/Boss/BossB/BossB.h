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
