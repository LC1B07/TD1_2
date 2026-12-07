
#pragma once

#include "../Game/game.h"

// 演出タイマー更新
void UpdateEffectTimers(GameState& state);

// カウンターエフェクト描画
void DrawCounterEffect(
    const CounterEffect& e,
    int shakeX,
    int shakeY
);

// 攻撃予告の集中線（黄色: パリィ可能、赤: 回避）。
void DrawAttackFocus(float cx, float cy, float radius, bool parryable, int frame);
