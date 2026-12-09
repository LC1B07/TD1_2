#pragma once

#include "../Game/game.h"

// 全シーン共通ポーズ機能。
namespace Pause {

    enum class MenuItem {
        Title = 0,
        BossSelect,
        Retry,
        Resume,
        Exit,
        Count
    };

    struct State {
        bool isPaused = false;
        int selection = 0;
        int fadeTimer = 0;
        bool shouldExit = false;
    };

    // ポーズを使用するシーンかどうか。
    bool IsEnabled(Scene scene);

    // 入力とポーズ状態を更新。trueならポーズ中。
    bool Update(State& state, Scene& currentScene, const char keys[], const char preKeys[]);

    // ポーズ対象シーンの左上に操作ガイドを描画。
    void DrawGuide(Scene scene);

    // 現在の画面に暗転とポーズメニューを重ねて描画。
    void Draw(const State& state);

    // シーン遷移時などにポーズ状態を初期化。
    void Reset(State& state);

    bool ShouldExit(const State& state);
}
