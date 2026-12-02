
#pragma once

#include "../Game/game.h"

// プレイヤー更新
void UpdatePlayer(GameState& state, const char keys[]);

// 剣の共通攻撃判定（命中後の処理は各ボス側）
bool IsSwordHitTarget(const GameState& state, float targetX, float targetY, float targetWidth, float targetHeight);

// 剣の描画
void DrawSword(const Player& player, int swingTimer, int shakeX, int shakeY);

// 友達の画像を既存の当たり判定・足元に合わせて描画する（失敗時はfalse）。
bool DrawPlayerSprite(const Player& player, int swingTimer, int shakeX, int shakeY, bool clashing = false, unsigned int color = 0xFFFFFFFFu);
bool DrawPlayerAfterimage(const DashAfterimage& image, int shakeX, int shakeY);
