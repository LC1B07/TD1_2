#include "Pause.h"

#include "../Controller/Controller.h"
#include <Novice.h>

namespace Pause {
    namespace {
        constexpr int kFadeFrames = 18;
        constexpr int kOverlayMaxAlpha = 205;
        constexpr int kMenuX = 710;
        constexpr int kMenuY = 330;
        constexpr int kMenuWidth = 500;
        constexpr int kMenuHeight = 76;
        constexpr int kMenuGap = 18;

        const char* kMenuLabels[static_cast<int>(MenuItem::Count)] = {
            "TITLE",
            "BOSS SELECT",
            "RETRY",
            "RESUME",
            "QUIT GAME"
        };

        bool Pressed(const char keys[], const char preKeys[], int key) {
            return keys[key] != 0 && preKeys[key] == 0;
        }

        bool PauseButtonPressed() {
            // PadButton7は一般的なゲームパッドのSTART / MENU位置。
            return Controller::IsPressed(Controller::Button::kPadButton7);
        }

        void DrawMenuItem(int index, bool selected) {
            const int y = kMenuY + index * (kMenuHeight + kMenuGap);
            const unsigned int fill = selected ? 0x344D70E8u : 0x172235D8u;
            const unsigned int edge = selected ? 0xA8D8FFFFu : 0x66758FFFu;

            Novice::DrawBox(kMenuX + 5, y + 7, kMenuWidth, kMenuHeight,
                0.0f, 0x00000090u, kFillModeSolid);
            Novice::DrawBox(kMenuX, y, kMenuWidth, kMenuHeight,
                0.0f, fill, kFillModeSolid);
            Novice::DrawBox(kMenuX, y, kMenuWidth, kMenuHeight,
                0.0f, edge, kFillModeWireFrame);

            if (selected) {
                Novice::DrawBox(kMenuX + 4, y + 4, 8, kMenuHeight - 8,
                    0.0f, 0xA8D8FFFFu, kFillModeSolid);
                Novice::ScreenPrintf(kMenuX + 42, y + 29, ">  %s", kMenuLabels[index]);
            } else {
                Novice::ScreenPrintf(kMenuX + 58, y + 29, "%s", kMenuLabels[index]);
            }
        }
    }

    bool IsEnabled(Scene scene) {
        switch (scene) {
        case SCENE_TUTORIAL:
        case SCENE_BOSS_SELECT:
        case SCENE_BOSS_A:
        case SCENE_BOSS_B:
        case SCENE_CLEAR:
        case SCENE_GAMEOVER:
            return true;
        default:
            return false;
        }
    }

    bool Update(State& state, Scene& currentScene, const char keys[], const char preKeys[]) {
        if (!IsEnabled(currentScene)) {
            state.isPaused = false;
            state.fadeTimer = 0;
            return false;
        }

        const bool pausePressed = Pressed(keys, preKeys, DIK_ESCAPE) || PauseButtonPressed();

        if (!state.isPaused) {
            if (pausePressed) {
                state.isPaused = true;
                state.selection = 0;
                state.fadeTimer = 0;
            }
            return state.isPaused;
        }

        if (state.fadeTimer < kFadeFrames) {
            ++state.fadeTimer;
        }

        // ポーズ中のESC / STARTは再開操作として扱う。
        if (pausePressed) {
            state.isPaused = false;
            state.fadeTimer = 0;
            return false;
        }

        const bool up = Pressed(keys, preKeys, DIK_W) || Pressed(keys, preKeys, DIK_UP) ||
            Controller::IsPressed(Controller::Button::kPadButton0) ||
            Controller::IsLeftStickUpPressed();
        const bool down = Pressed(keys, preKeys, DIK_S) || Pressed(keys, preKeys, DIK_DOWN) ||
            Controller::IsPressed(Controller::Button::kPadButton1) ||
            Controller::IsLeftStickDownPressed();

        if (up) {
            if (state.selection > 0) --state.selection;
        }
        if (down) {
            if (state.selection < static_cast<int>(MenuItem::Count) - 1) ++state.selection;
        }

        const bool confirm = Pressed(keys, preKeys, DIK_RETURN) ||
            Controller::IsPressed(Controller::Button::kPadButton10);

        if (confirm) {
            switch (static_cast<MenuItem>(state.selection)) {
            case MenuItem::Title:
                currentScene = SCENE_TITLE;
                state.isPaused = false;
                break;
            case MenuItem::BossSelect:
            case MenuItem::Retry:
                // 再挑戦は現在の戦闘に戻さず、常にボス選択へ戻す。
                currentScene = SCENE_BOSS_SELECT;
                state.isPaused = false;
                break;
            case MenuItem::Resume:
                state.isPaused = false;
                break;
            case MenuItem::Exit:
                state.shouldExit = true;
                state.isPaused = false;
                break;
            default:
                break;
            }
            state.fadeTimer = 0;
        }

        return state.isPaused;
    }

    void DrawGuide(Scene scene) {
        if (!IsEnabled(scene)) return;

        // このプロジェクトの今回のZIPにはESC.pngが含まれていないため、
        // 先にキーキャップ風のガイドを図形と文字で描画する。
        Novice::DrawBox(24, 22, 112, 48, 0.0f, 0x101827D8u, kFillModeSolid);
        Novice::DrawBox(24, 22, 112, 48, 0.0f, 0xA8D8FFFFu, kFillModeWireFrame);
        Novice::ScreenPrintf(48, 39, "ESC  /  MENU");
    }

    void Draw(const State& state) {
        if (!state.isPaused) return;

        float t = static_cast<float>(state.fadeTimer) / static_cast<float>(kFadeFrames);
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        // EaseOutCubic: 最初は速く暗くなり、終盤でゆっくり止まる。
        const float eased = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
        const int alpha = static_cast<int>(kOverlayMaxAlpha * eased);

        Novice::SetBlendMode(kBlendModeNormal);
        Novice::DrawBox(0, 0, kWidth, kHeight, 0.0f,
            (0x00000000u | static_cast<unsigned int>(alpha)), kFillModeSolid);

        Novice::ScreenPrintf(910, 215, "PAUSE");
        for (int i = 0; i < static_cast<int>(MenuItem::Count); ++i) {
            DrawMenuItem(i, i == state.selection);
        }

        Novice::ScreenPrintf(760, 900, "W / S or UP / DOWN : SELECT");
        Novice::ScreenPrintf(760, 930, "ENTER / A : DECIDE     ESC / MENU : RESUME");
    }

    void Reset(State& state) {
        state.isPaused = false;
        state.selection = 0;
        state.fadeTimer = 0;
        state.shouldExit = false;
    }

    bool ShouldExit(const State& state) {
        return state.shouldExit;
    }
}
