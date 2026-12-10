
#include <Novice.h>
#include <Windows.h>
#include <cmath>
#include <cstring>

#pragma region.h 読み込み
#include "Source/BGM/BGM.h"
#include "Source/Boss/BossA/BossA.h" // 鬼
#include "Source/Boss/BossB/BossB.h" // 竜
#include "Source/Boss/BossTutorial/BossTutorial.h"
#include "Source/Bullet/bullet.h"
#include "Source/Controller/Controller.h"
#include "Source/Effect/effect.h"
#include "Source/FullScreen/fullScreen.h"
#include "Source/Game/game.h"
#include "Source/Pause/Pause.h"
#include "Source/Player/player.h"
#include "Source/ResourceManager/ResourceManager.h"
#include "Source/Scene/scene.h"
#include "Source/TimeAttack/TimeAttack.h"
#include <cstdlib>
#include <ctime>

#pragma endregion
// 開発補助用　GUI
#ifdef USE_IMGUI // #ifdef USE_IMGUI と #endif　で囲う
#include <imgui.h>
#endif

const char kWindowTitle[] = "1263_鬼龍討伐-狐の仮面の少女の物語-";

// ボス撃破後にチェック画像を45フレーム表示する。
static void DrawBossDefeatMenu(const char* texturePath, int timer) {
	const int texture = ResourceManager::LoadTexture(texturePath);
	if (texture < 0 || timer < 0 || timer >= 45)
		return;
	float alpha = 1.0f;
	if (timer >= 20) {
		const float t = static_cast<float>(timer - 20) / 25.0f;
		const float eased = t * t * (3.0f - 2.0f * t);
		alpha = 1.0f - eased;
	}
	const unsigned int color = 0xFFFFFF00u | static_cast<unsigned int>(255.0f * alpha);
	Novice::DrawQuad(24, 82, 724, 82, 24, 132, 724, 132, 700, 0, 700, 100, texture, color);
}

// Windowsアプリのエントリーポイント
int WINAPI WinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPSTR, _In_ int) {

	// 初期化
	Novice::Initialize(kWindowTitle, kWidth, kHeight);
	ResourceManager::Preload();
	TimeAttack::Load(); // 最速記録を読み込む
	BGM::Initialize();
	srand(static_cast<unsigned int>(time(nullptr)));

#if defined(USE_IMGUI) && defined(_DEBUG)
	// DebugビルドだけImGuiデバッグ機能を有効にする
	ImGui::GetIO().IniFilename = nullptr;
	bool showDebug = false; // F3でデバッグ表示切り替え
#endif

	// コントローラー初期化
	Controller::Initialize();

#ifdef USE_IMGUI
#pragma region ImGuiのスタイル設定
	ImGuiStyle& style = ImGui::GetStyle();

	// ウィンドウ
	style.WindowRounding = 10.0f;
	style.WindowBorderSize = 1.5f;
	style.WindowPadding = ImVec2(15.0f, 15.0f);

	// ウィンドウタイトル
	style.FrameRounding = 6.0f;
	style.FrameBorderSize = 1.0f;

	// ボタン・入力欄
	style.GrabRounding = 6.0f;
	style.ScrollbarRounding = 8.0f;

	// 余白
	style.ItemSpacing = ImVec2(10.0f, 10.0f);
	style.FramePadding = ImVec2(10.0f, 6.0f);

	// スクロールバー
	style.ScrollbarSize = 15.0f;

	ImVec4* colors = style.Colors;

	// 背景
	colors[ImGuiCol_WindowBg] = ImVec4(0.07f, 0.09f, 0.14f, 1.00f);

	// 枠線
	colors[ImGuiCol_Border] = ImVec4(0.25f, 0.35f, 0.50f, 1.00f);

	// 文字
	colors[ImGuiCol_Text] = ImVec4(0.90f, 0.94f, 1.00f, 1.00f);

	// 無効な文字
	colors[ImGuiCol_TextDisabled] = ImVec4(0.45f, 0.50f, 0.60f, 1.00f);

	// タイトルバー
	colors[ImGuiCol_TitleBg] = ImVec4(0.08f, 0.12f, 0.20f, 1.00f);
	colors[ImGuiCol_TitleBgActive] = ImVec4(0.12f, 0.22f, 0.36f, 1.00f);

	// ボタン
	colors[ImGuiCol_Button] = ImVec4(0.15f, 0.30f, 0.48f, 1.00f);
	colors[ImGuiCol_ButtonHovered] = ImVec4(0.20f, 0.45f, 0.70f, 1.00f);
	colors[ImGuiCol_ButtonActive] = ImVec4(0.10f, 0.25f, 0.40f, 1.00f);

	// Combo・入力欄
	colors[ImGuiCol_FrameBg] = ImVec4(0.12f, 0.17f, 0.25f, 1.00f);
	colors[ImGuiCol_FrameBgHovered] = ImVec4(0.18f, 0.28f, 0.42f, 1.00f);
	colors[ImGuiCol_FrameBgActive] = ImVec4(0.20f, 0.35f, 0.52f, 1.00f);

	// スライダー
	colors[ImGuiCol_SliderGrab] = ImVec4(0.30f, 0.65f, 0.95f, 1.00f);
	colors[ImGuiCol_SliderGrabActive] = ImVec4(0.45f, 0.75f, 1.00f, 1.00f);

	// チェックボックス
	colors[ImGuiCol_CheckMark] = ImVec4(0.35f, 0.75f, 1.00f, 1.00f);

	// スクロールバー
	colors[ImGuiCol_ScrollbarBg] = ImVec4(0.05f, 0.07f, 0.11f, 1.00f);
	colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.25f, 0.35f, 0.48f, 1.00f);
	colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.35f, 0.50f, 0.68f, 1.00f);
#pragma endregion
#endif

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
	int audioSettingSelection = 0;
	int bossSelection = 0;
	const int resultFadeFrames = 60;
	int resultFadeTimer = 0;
	int oniClearMenuTimer = -1;
	int dragonClearMenuTimer = -1;
	int resultSelection = 0; // リザルトの選択位置
	Pause::State pauseState = {};
	Scene retryScene = SCENE_BOSS_SELECT; // 直前の戦闘シーン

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

#if defined(USE_IMGUI) && defined(_DEBUG)
#pragma region ImGuiのフレーム開始
		if (keys[DIK_F3] && !preKeys[DIK_F3])
			showDebug = !showDebug;
		if (showDebug) {
			// ウィンドウの初期サイズを設定
			// ImGuiCond_Once == 起動後の初回だけ適用（移動・サイズ変更は可能）
			ImGui::SetNextWindowPos(ImVec2(1450.0f, 60.0f), ImGuiCond_Once);
			ImGui::SetNextWindowSize(ImVec2(400.0f, 200.0f), ImGuiCond_Once);
			ImGui::SetNextWindowCollapsed(false, ImGuiCond_Once);

			// ImGui::Begin("Debug"); と ImGui::End();　で挟むことで、ImGuiのウィンドウを作成することができる
			ImGui::Begin("Debug");

			// 文字を大きくする
			ImGui::SetWindowFontScale(1.5f);

			ImGui::Combo(
			    "currentScene", reinterpret_cast<int*>(&currentScene),
			    "SCENE_TITLE\0SCENE_BGM\0SCENE_CREDITS\0SCENE_TUTORIAL\0SCENE_BOSS_SELECT\0SCENE_BOSS_A\0SCENE_BOSS_B\0SCENE_CLEAR\0SCENE_GAMEOVER\0");

			// 文字を大きくする
			ImGui::SetWindowFontScale(2.0f);

			// シーン番号を表示
			ImGui::Text("SCENE : %d", currentScene);

			// コントローラー接続状態
			ImGui::Text("Pad Connected : %d", Controller::IsConnected());

			// 矢印キーの状態
			ImGui::Text("Pad Button0 : %d", Controller::IsDown(Controller::Button::kPadButton0)); // 上ボタン
			ImGui::Text("Pad Button3 : %d", Controller::IsDown(Controller::Button::kPadButton3)); // 右ボタン
			ImGui::Text("Pad Button1 : %d", Controller::IsDown(Controller::Button::kPadButton1)); // 下ボタン
			ImGui::Text("Pad Button2 : %d", Controller::IsDown(Controller::Button::kPadButton2)); // 左ボタン

			// ボタンの状態
			ImGui::Text("Pad Button10 : %d", Controller::IsDown(Controller::Button::kPadButton10)); // Aボタン
			ImGui::Text("Pad Button11 : %d", Controller::IsDown(Controller::Button::kPadButton11)); // Bボタン
			ImGui::Text("Pad Button12 : %d", Controller::IsDown(Controller::Button::kPadButton12)); // Xボタン
			ImGui::Text("Pad Button13 : %d", Controller::IsDown(Controller::Button::kPadButton13)); // Yボタン

			// L1 ボタンの状態
			ImGui::Text("Pad Button8 : %d", Controller::IsDown(Controller::Button::kPadButton8)); // L1ボタン

			// R1 ボタンの状態
			ImGui::Text("Pad Button9 : %d", Controller::IsDown(Controller::Button::kPadButton9)); // R1ボタン

			// L2 ボタンの状態
			ImGui::Text("Pad Button14 : %d", Controller::IsDown(Controller::Button::kPadButton14)); // L2ボタン

			// R2 ボタンの状態
			ImGui::Text("Pad Button15 : %d", Controller::IsDown(Controller::Button::kPadButton15)); // R2ボタン

			// 左スティック
			ImGui::Text("Left Stick X : %.2f", Controller::GetLeftStickX());
			ImGui::Text("Left Stick Y : %.2f", Controller::GetLeftStickY());

			// 右スティック
			ImGui::Text("Right Stick X : %.2f", Controller::GetRightStickX());
			ImGui::Text("Right Stick Y : %.2f", Controller::GetRightStickY());

			ImGui::End();
		}
#pragma endregion
#endif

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
				// 設定画面ではタイトルBGMを流したまま音量を調整する。
				break;
			case SCENE_CREDITS:
			case SCENE_BOSS_SELECT:
			default:
				BGM::Stop();
				break;
			}

			switch (currentScene) {
			case SCENE_TUTORIAL:
				retryScene = SCENE_TUTORIAL;
				TimeAttack::Reset(-1);
				BossTutorial::Reset(tutorialState, state);
				break;
			case SCENE_BOSS_A:
				retryScene = SCENE_BOSS_A;
				oniClearMenuTimer = -1;
				BossA::Reset(oniState);
				TimeAttack::Reset(0);
				break;
			case SCENE_BOSS_B:
				retryScene = SCENE_BOSS_B;
				dragonClearMenuTimer = -1;
				BossB::Reset(dragonState);
				TimeAttack::Reset(1);
				break;
			case SCENE_BOSS_SELECT:
				bossSelection = 0;
				break;
			case SCENE_CLEAR:
			case SCENE_GAMEOVER:
				resultSelection = 0; // 入場時に先頭を選択
				resultFadeTimer = 0; // 毎回フェードインを再生
				break;
			default:
				break;
			}
			// デバッグ等で戦闘から退出した場合も計測を停止する。
			// 新しい戦闘への遷移時は上のResetで初期化済み。
			if ((lastScene == SCENE_BOSS_A || lastScene == SCENE_BOSS_B) && currentScene != SCENE_BOSS_A && currentScene != SCENE_BOSS_B) {
				TimeAttack::Stop(false);
			}

			// 龍戦から退出したら状態を破棄し、継続中の効果音を停止する。
			if (lastScene == SCENE_BOSS_B) {
				BossB::Release(dragonState);
			}
			lastScene = currentScene;
		}

		// ポーズ入力はシーン固有のUpdateより先に処理する。
		const Scene sceneBeforePauseInput = currentScene;
		const bool isPaused = Pause::Update(pauseState, currentScene, keys, preKeys);
		const bool sceneChangedByPause = (sceneBeforePauseInput != currentScene);

		if (isPaused || sceneChangedByPause) {
			// ポーズ中はUpdateを呼ばず、現在のシーンだけを再描画する。
			switch (currentScene) {
			case SCENE_TUTORIAL:
				BossTutorial::Draw(tutorialState, state);
				break;
			case SCENE_BOSS_SELECT:
				DrawBossSelectScene(bossSelection);
				break;
			case SCENE_BOSS_A:
				BossA::Draw(oniState);
				break;
			case SCENE_BOSS_B:
				BossB::Draw(dragonState);
				break;
			case SCENE_CLEAR:
				DrawClearScene(resultSelection);
				DrawResultFade(resultFadeTimer, resultFadeFrames);
				break;
			case SCENE_GAMEOVER:
				DrawGameOverScene(resultSelection);
				DrawResultFade(resultFadeTimer, resultFadeFrames);
				break;
			default:
				break;
			}
		} else {
			switch (currentScene) {

			case SCENE_TITLE:

				UpdateTitleScene(currentScene, titleSelection, keys, preKeys);

				DrawTitleScene(titleSelection);

				break;

			case SCENE_BGM:

				UpdateAudioSettingsScene(currentScene, audioSettingSelection, keys, preKeys);
				DrawAudioSettingsScene(audioSettingSelection);

				break;

			case SCENE_CREDITS:

				UpdateOtherScene(currentScene, keys, preKeys);

				DrawCreditsScene();

				break;

			case SCENE_TUTORIAL: {

				// 決定入力はメイン側で管理する（Enter / パッドX）。
				const bool confirm = (keys[DIK_RETURN] && !preKeys[DIK_RETURN]) || Controller::IsPressed(Controller::Button::kPadButton12);

				// 完了済みなら、戦闘更新より先に決定を処理する。
				if (BossTutorial::IsCompleted(tutorialState) && confirm) {
					currentScene = SCENE_BOSS_SELECT;
				} else {
					BossTutorial::Update(tutorialState, state, currentScene, keys, preKeys, leftPressed, rightPressed);
					// 完了と決定が同じフレームでも入力を取りこぼさない。
					if (currentScene == SCENE_TUTORIAL && BossTutorial::IsCompleted(tutorialState) && confirm) {
						currentScene = SCENE_BOSS_SELECT;
					}
				}
				// 遷移先の初期化は次フレームの共通処理に任せる。
				BossTutorial::Draw(tutorialState, state);
				break;
			}

			case SCENE_BOSS_SELECT:
				UpdateBossSelectScene(currentScene, bossSelection, keys, preKeys);
				DrawBossSelectScene(bossSelection);
				break;

			case SCENE_BOSS_A:
				TimeAttack::Start();
				if (oniClearMenuTimer < 0) {
					BossA::Update(oniState, currentScene, keys, preKeys, leftPressed, rightPressed);
					if (currentScene == SCENE_CLEAR && oniState.boss.hp <= 0) {
						currentScene = SCENE_BOSS_A;
						TimeAttack::Stop(true);
						oniClearMenuTimer = 0;
					}
				}
				if (oniClearMenuTimer >= 0) {
					BossA::Draw(oniState);
					DrawBossDefeatMenu("./Resources/images/Boss_A_Oni/OniMenu.png", oniClearMenuTimer);
					if (++oniClearMenuTimer >= 45)
						currentScene = SCENE_CLEAR;
				} else if (currentScene == SCENE_BOSS_A) {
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
					TimeAttack::HUD();
				}
				break;

			case SCENE_BOSS_B:
				BossB::Update(dragonState, keys, preKeys, leftPressed, rightPressed);
				// 龍戦の結果を受け取り、シーン切り替えはメイン側で行う。
				switch (BossB::GetResult(dragonState)) {
				case BossB::Result::Fighting:
					BossB::Draw(dragonState);
					TimeAttack::HUD();
					break;
				case BossB::Result::Cleared:
					if (dragonClearMenuTimer < 0) {
						TimeAttack::Stop(true);
						dragonClearMenuTimer = 0;
					}
					BossB::Draw(dragonState);
					DrawBossDefeatMenu("./Resources/images/Boss_B_Dragon/DragonMenu.png", dragonClearMenuTimer);
					if (++dragonClearMenuTimer >= 45)
						currentScene = SCENE_CLEAR;
					break;
				case BossB::Result::GameOver:
					TimeAttack::Stop(false);
					currentScene = SCENE_GAMEOVER;
					break;
				}
				break;

			case SCENE_CLEAR:
				if (resultFadeTimer >= resultFadeFrames) {
					UpdateResultScene(currentScene, resultSelection, retryScene, keys, preKeys);
				}
				DrawClearScene(resultSelection);
				DrawResultFade(resultFadeTimer, resultFadeFrames);
				if (resultFadeTimer < resultFadeFrames)
					++resultFadeTimer;
				break;

			case SCENE_GAMEOVER:
				if (resultFadeTimer >= resultFadeFrames) {
					UpdateResultScene(currentScene, resultSelection, retryScene, keys, preKeys);
				}
				DrawGameOverScene(resultSelection);
				DrawResultFade(resultFadeTimer, resultFadeFrames);
				if (resultFadeTimer < resultFadeFrames)
					++resultFadeTimer;
				break;

			default:
				break;
			}
		}

		// ポーズ対象シーンには常に操作ガイドを表示し、ポーズ中はメニューを重ねる。
		Pause::DrawGuide(currentScene);
		Pause::Draw(pauseState);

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

		// ポーズメニューの「ゲームを終了する」が選択された場合のみ終了。
		if (Pause::ShouldExit(pauseState)) {
			break;
		}
	}

	// 終了処理
	BossB::Release(dragonState);
	ResourceManager::Clear();
	Novice::Finalize();

	return 0;
}
