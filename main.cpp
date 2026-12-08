
#include <Novice.h>
#include <Windows.h>
#include <cstring>
#include <cmath>

#pragma region .h 読み込み
#include "Source/Boss/BossA/BossA.h" // 鬼
#include "Source/Boss/BossB/BossB.h" // 竜
#include "Source/Boss/BossTutorial/BossTutorial.h"
#include "Source/BGM/BGM.h"
#include "Source/Bullet/bullet.h"
#include "Source/Controller/Controller.h"
#include "Source/Effect/effect.h"
#include "Source/FullScreen/fullScreen.h"
#include "Source/Game/game.h"
#include "Source/Player/player.h"
#include "Source/ResourceManager/ResourceManager.h"
#include "Source/Scene/scene.h"
#include <cstdlib>
#include <ctime>

#pragma endregion
const char kWindowTitle[] = "TD1_2";

// Windowsアプリのエントリーポイント
int WINAPI WinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPSTR, _In_ int) {

	// 初期化
	Novice::Initialize(kWindowTitle, kWidth, kHeight);
	ResourceManager::Preload();
	BGM::Initialize();
	srand(static_cast<unsigned int>(time(nullptr)));

	// コントローラー初期化
	Controller::Initialize();

	// ウィンドウ情報
	HWND gameWindow = GetActiveWindow();

	RECT windowRect = {};
	LONG_PTR windowStyle = 0;

	bool isFullScreen = false;

	// キー入力
	char keys[256] = {};
	char preKeys[256] = {};

	// シーン
	Scene currentScene = SCENE_TITLE;
	Scene lastScene = SCENE_TITLE;
	BGM::Play(BGM::Type::TITLE);

	int titleSelection = 0;
	int bossSelection = 0;

	// シーンごとに状態を分離。既存stateはチュートリアル専用。
	GameState state = {};
	BossTutorial::State tutorialState = {};
	GameState oniState = {};
	BossB::State dragonState = {};
	bool previousLeftDown = false;
	bool previousRightDown = false;
	BossA::Reset(oniState);


	// ゲームループ
	while (Novice::ProcessMessage() == 0) {

		Novice::BeginFrame();

		// キー入力
		memcpy(preKeys, keys, 256);

		Novice::GetHitKeyStateAll(keys);

		// ボスAのマウス入力（クリックした瞬間だけ受付）
		const bool focused = GetForegroundWindow() == gameWindow;
		const bool leftDown = focused && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
		const bool rightDown = focused && (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
		const bool leftPressed = leftDown && !previousLeftDown;
		const bool rightPressed = rightDown && !previousRightDown;
		previousLeftDown = leftDown;
		previousRightDown = rightDown;

		// F11でフルスクリーン切り替え
		if (keys[DIK_F11] != 0 && preKeys[DIK_F11] == 0) {

			ToggleFullScreen(gameWindow, windowRect, windowStyle, isFullScreen);
		}

		// --------------------------------
		// 更新処理
		// --------------------------------

		DrawBackground();

		Controller::Update();

		// 入場時だけ初期化。チュートリアルと鬼・竜の状態は互いに触れない。
		if (currentScene != lastScene) {
			// シーン変更時のBGM切り替えはmain.cppに集約する。
			switch (currentScene) {
			case SCENE_TITLE:
				BGM::Play(BGM::Type::TITLE);
				break;
			case SCENE_TUTORIAL:
				BGM::Play(BGM::Type::TUTORIAL);
				break;
			case SCENE_BOSS_A:
				BGM::Play(BGM::Type::BOSS_A);
				break;
			case SCENE_BOSS_B:
				BGM::Play(BGM::Type::BOSS_B);
				break;
			case SCENE_CLEAR:
				BGM::Play(BGM::Type::CLEAR);
				break;
			case SCENE_GAMEOVER:
				BGM::Play(BGM::Type::GAMEOVER);
				break;
			case SCENE_BGM:
			case SCENE_CREDITS:
			case SCENE_BOSS_SELECT:
			default:
				BGM::Stop();
				break;
			}

			switch (currentScene) {
			case SCENE_TUTORIAL:
				BossTutorial::Reset(tutorialState, state);
				break;
			case SCENE_BOSS_A:
				BossA::Reset(oniState);
				break;
			case SCENE_BOSS_B:
				BossB::Reset(dragonState);
				break;
			case SCENE_BOSS_SELECT:
				bossSelection = 0;
				break;
			default:
				break;
			}
			// 龍戦から退出したら状態を破棄し、継続中の効果音を停止する。
			if (lastScene == SCENE_BOSS_B) {
				BossB::Release(dragonState);
			}
			lastScene = currentScene;
		}

		switch (currentScene) {

		case SCENE_TITLE:

			UpdateTitleScene(currentScene, titleSelection, keys, preKeys);

			DrawTitleScene(titleSelection);

			break;

		case SCENE_BGM:

			UpdateOtherScene(currentScene, keys, preKeys);
			Novice::ScreenPrintf(10, 10, "BGM SETTINGS");
			Novice::ScreenPrintf(10, 50, "Press ENTER to return to TITLE");

			break;

		case SCENE_CREDITS:

			UpdateOtherScene(currentScene, keys, preKeys);

			DrawCreditsScene();

			break;

		case SCENE_TUTORIAL:

			BossTutorial::Update(tutorialState, state, currentScene, keys, preKeys);

			BossTutorial::Draw(tutorialState, state);

			break;

		case SCENE_BOSS_SELECT:
			UpdateBossSelectScene(currentScene, bossSelection, keys, preKeys);
			DrawBossSelectScene(bossSelection);
			break;

		case SCENE_BOSS_A:
			BossA::Update(oniState, currentScene, keys, preKeys, leftPressed, rightPressed);
			// 鬼ボスは描画前に当該フレームの画面揺れを計算する。
			if (currentScene == SCENE_BOSS_A) {
				oniState.shakeX = 0;
				oniState.shakeY = 0;
				if (oniState.shakeTimer > 0 && oniState.shakeTotalFrames > 0) {
					const float t = (float)oniState.shakeTimer / (float)oniState.shakeTotalFrames;
					const float power = oniState.shakeMaxPower * t;
					const int step = oniState.shakeTotalFrames - oniState.shakeTimer;
					oniState.shakeX = (int)(sinf(step * 2.4f + 0.7f) * power);
					oniState.shakeY = (int)(cosf(step * 3.1f + 0.4f) * power);
				}
				BossA::Draw(oniState);
			}
			break;

		case SCENE_BOSS_B:
			BossB::Update(dragonState, keys, preKeys, leftPressed, rightPressed);
			// 龍戦の結果を受け取り、シーン切り替えはメイン側で行う。
			switch (BossB::GetResult(dragonState)) {
			case BossB::Result::Fighting:
				BossB::Draw(dragonState);
				break;
			case BossB::Result::Cleared:
				currentScene = SCENE_CLEAR;
				break;
			case BossB::Result::GameOver:
				currentScene = SCENE_GAMEOVER;
				break;
			}
			break;

		case SCENE_CLEAR:
			DrawClearScene();
			if (keys[DIK_RETURN] && !preKeys[DIK_RETURN]) {
				currentScene = SCENE_TITLE;
			}
			break;

		case SCENE_GAMEOVER:
			DrawGameOverScene();
			if (keys[DIK_RETURN] && !preKeys[DIK_RETURN]) {
				currentScene = SCENE_TITLE;
			}
			break;

		default:
			break;
		}

		// --------------------------------
		// 画面揺れ
		// --------------------------------

		state.shakeX = 0;
		state.shakeY = 0;

		if (currentScene == SCENE_TUTORIAL && state.shakeTimer > 0) {

			float t = (float)state.shakeTimer / (float)state.shakeTotalFrames;

			float power = state.shakeMaxPower * t;

			int step = state.shakeTotalFrames - state.shakeTimer;

			state.shakeX = (int)(sinf(step * 2.4f + 0.7f) * power);

			state.shakeY = (int)(cosf(step * 3.1f + 0.4f) * power);
		}

		Novice::EndFrame();

		// ESCキー
		if (preKeys[DIK_ESCAPE] == 0 && keys[DIK_ESCAPE] != 0) {
			break;
		}
	}

	// 終了処理
	BossB::Release(dragonState);
	ResourceManager::Clear();
	Novice::Finalize();

	return 0;
}
