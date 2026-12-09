
#pragma once

#include "../Game/game.h"

// タイトル更新
void UpdateTitleScene(Scene& currentScene, int& titleSelection, const char keys[], const char preKeys[]);

// BGM・SE音量設定画面
void UpdateAudioSettingsScene(Scene& currentScene, int& selection, const char keys[], const char preKeys[]);
void DrawAudioSettingsScene(int selection);

// その他のシーン更新
void UpdateOtherScene(Scene& currentScene, const char keys[], const char preKeys[]);

// タイトル専用の背景・走行アニメーション描画
void DrawTitleBackground();

// タイトル描画
void DrawTitleScene(int titleSelection);

// ゲームオーバー描画
void DrawGameOverScene(int selection = 0);

// クリア描画
void DrawClearScene(int selection = 0);

// クレジット描画
void DrawCreditsScene();

// メニューボタン描画
void DrawMenuButton(int x, int y, const char* label, bool selected, int labelTexture = -1);

// ボスA / ボスBの選択画面
void UpdateBossSelectScene(Scene& currentScene, int& selection, const char keys[], const char preKeys[]);

void DrawBossSelectScene(int selection);

// リザルトの選択・決定処理
void UpdateResultScene(Scene& currentScene, int& selection, Scene retryScene, const char keys[], const char preKeys[]);

// リザルト画面のフェードイン描画
void DrawResultFade(int timer, int duration);
