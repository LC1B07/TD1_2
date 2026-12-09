#include "Pause.h"

#include "../Controller/Controller.h"
#include "../ResourceManager/ResourceManager.h"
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


        bool Pressed(const char keys[], const char preKeys[], int key) {
            return keys[key] != 0 && preKeys[key] == 0;
        }

        bool PauseButtonPressed() {
            // PadButton7は一般的なゲームパッドのSTART / MENU位置。
            return Controller::IsPressed(Controller::Button::kPadButton7);
        }

        int GetMenuTexture(int index) {
            // 既存の日本語メニュー画像を使用する。
            switch (static_cast<MenuItem>(index)) {
            case MenuItem::Title:
                return ResourceManager::LoadTexture("./Resources/images/Esc/Titlemodori.png");
            case MenuItem::BossSelect:
                return ResourceManager::LoadTexture("./Resources/images/Esc/Bosssentaku.png");
            case MenuItem::Retry:
                return ResourceManager::LoadTexture("./Resources/images/Result/saicyousen.png");
            case MenuItem::Resume:
                return ResourceManager::LoadTexture("./Resources/images/Esc/tojiru.png");
            case MenuItem::Exit:
                return ResourceManager::LoadTexture("./Resources/images/Esc/GameEnd.png");
            default:
                return -1;
            }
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
            }

            const int texture = GetMenuTexture(index);
            if (texture >= 0) {
                // 元画像は横長(200x100または400x100)。縦横比を維持して高さ70pxに収める。
                const float scale = 0.70f;
                const int imageWidth = (index == static_cast<int>(MenuItem::Exit)) ? 280 : 140;
                const int imageX = kMenuX + (kMenuWidth - imageWidth) / 2 + (selected ? 8 : 0);
                Novice::DrawSprite(imageX, y + 3, texture, scale, scale, 0.0f,
                    selected ? 0xFFFFFFFFu : 0xD0D0D0FFu);
            } else {
                // 「閉じる」専用画像は素材にないため、この項目のみ文字で表示する。
                Novice::ScreenPrintf(kMenuX + 215 + (selected ? 8 : 0), y + 29, "RESUME");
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

        const int escTexture = ResourceManager::LoadTexture("./Resources/images/Esc/ESC.png");
        if (escTexture >= 0) {
            // ESC.pngは300x100。縦横比を維持して左上に表示する。
            // 元の0.42fから縦横4倍（1.68f）に拡大する。
            Novice::DrawSprite(24, 18, escTexture, 1.68f, 1.68f, 0.0f, 0xFFFFFFFFu);
        }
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

        // PAUSE見出しはResources/images/Esc/Pause.pngを使用する。
        static const int pauseTexture = ResourceManager::LoadTexture("./Resources/images/Esc/Pause.png");
        if (pauseTexture >= 0) {
            Novice::DrawSprite(860, 190, pauseTexture, 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
        }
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
