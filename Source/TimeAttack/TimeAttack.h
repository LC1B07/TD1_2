#pragma once
#include <chrono>
#include <fstream>
#include <Novice.h>
#include "../ResourceManager/ResourceManager.h"
// ヘッダーのみで実装し、Visual Studioへのcpp登録を不要にする。
namespace TimeAttack {
	using Clock = std::chrono::steady_clock;
	struct Data { long long best[2] = { -1,-1 }; long long elapsed = 0; int boss = -1; bool running = false, record = false, finished = false; Clock::time_point start; };
	inline Data& Get() { static Data d; return d; }
	inline void Load() { std::ifstream f("TimeAttack.dat"); for (auto& b : Get().best) { long long v; if (f >> v && v >= 0) b = v; } }
	inline void Reset(int boss) { auto& d = Get(); d.boss = boss; d.elapsed = 0; d.running = false; d.record = false; d.finished = false; }
	inline void Start() { auto& d = Get(); if (!d.running && !d.finished && d.boss >= 0) { d.start = Clock::now(); d.running = true; } }
	inline long long Now() { auto& d = Get(); return d.running ? std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - d.start).count() : d.elapsed; }
	inline void Stop(bool win) { auto& d = Get(); if (!d.running) return; d.elapsed = Now(); d.running = false; d.finished = true; if (win && d.boss >= 0 && (d.best[d.boss] < 0 || d.elapsed < d.best[d.boss])) { d.best[d.boss] = d.elapsed; d.record = true; std::ofstream f("TimeAttack.dat"); f << d.best[0] << ' ' << d.best[1]; } }
	// 数字画像と矩形で MM:SS.cc を描画する。
	inline void DrawTime(long long ms, int cx, int y, int size, unsigned int color = 0xFFFFFFFFu) {
		static const int tex = ResourceManager::LoadTexture("./Resources/images/Damage/DamageNumber.png");
		int step = size * 3 / 4, x = cx - (step * 8) / 2; long long cs = ms / 10; int m = static_cast<int>((cs / 6000) % 100), s = static_cast<int>((cs / 100) % 60), c = static_cast<int>(cs % 100); int a[] = { m / 10,m % 10,-2,s / 10,s % 10,-3,c / 10,c % 10 };
		Novice::SetBlendMode(kBlendModeNormal);
		for (int i = 0;i < 8;++i, x += step) { int n = a[i]; if (ms < 0) { if (n >= 0) Novice::DrawBox(x + size / 4, y + size / 2, size / 2, 3, 0, color, kFillModeSolid); continue; } if (n >= 0 && tex >= 0) Novice::DrawQuad(x, y, x + size, y, x, y + size, x + size, y + size, n * 32, 0, 32, 32, tex, color); else if (n < 0) { Novice::DrawBox(x + size / 2, y + size * 3 / 4, 4, 4, 0, color, kFillModeSolid); if (n == -2) Novice::DrawBox(x + size / 2, y + size / 3, 4, 4, 0, color, kFillModeSolid); } }
	}
	inline void HUD() { auto& d = Get(); Novice::DrawBox(1560, 12, 340, 100, 0, 0x00000099u, kFillModeSolid); DrawTime(Now(), 1730, 15, 48); if (d.boss >= 0) DrawTime(d.best[d.boss], 1730, 66, 32, 0xE5C17BFFu); }
}
