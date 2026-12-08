
#include "../Scene/scene.h"

#include "../Controller/Controller.h"
#include "../BGM/BGM.h"
#include "../ResourceManager/ResourceManager.h"
#include <cmath>

// メニューボタン描画
void DrawMenuButton(int x, int y, const char* label, bool selected, int labelTexture) {

	// ボタンのサイズ
	const int buttonWidth = 350;
	const int buttonHeight = 80;

	unsigned int fill = selected ? 0x293D59FF : 0x1D2536FF;

	unsigned int edge = selected ? 0x8BCBFFFF : 0x53627CFF;

	// 影
	Novice::DrawBox(x + 5, y + 7, buttonWidth, buttonHeight, 0.0f, WithAlpha(0x00000000u, 100), kFillModeSolid);

	// ボタン本体
	Novice::DrawBox(x, y, buttonWidth, buttonHeight, 0.0f, fill, kFillModeSolid);

	// 選択時のハイライト
	if (selected) {

		Novice::DrawBox(x + 3, y + 3, buttonWidth - 6, 10, 0.0f, WithAlpha(0x8BCBFF00u, 75), kFillModeSolid);
	}

	// 枠線
	Novice::DrawBox(x, y, buttonWidth, buttonHeight, 0.0f, edge, kFillModeWireFrame);

	// 文字
	if (labelTexture >= 0) {
		// 200×100の文字画像をボタン中央に等比縮小して描画する。
		Novice::DrawSprite(x + (buttonWidth - 160) / 2, y, labelTexture, 0.8f, 0.8f, 0.0f, 0xFFFFFFFFu);
	}
	else {
		Novice::ScreenPrintf(x + 95, y + 32, "%s", label);
	}

	// 選択マーク
	if (selected) {
		Novice::ScreenPrintf(x + 25, y + 32, ">");
	}
}

// タイトル更新
void UpdateTitleScene(Scene& currentScene, int& titleSelection, const char keys[], const char preKeys[]) {

	// 左キー（A）
	bool left = false;

	if ((preKeys[DIK_A] == 0 && keys[DIK_A] != 0) || Controller::IsPressed(Controller::Button::kPadButton2) || Controller::IsLeftStickLeftPressed() ||
		Controller::IsPressed(Controller::Button::kPadButton8)) {
		left = true;
	}

	// 右キー（D）
	bool right = false;

	if ((preKeys[DIK_D] == 0 && keys[DIK_D] != 0) || Controller::IsPressed(Controller::Button::kPadButton3) || Controller::IsLeftStickRightPressed() ||
		Controller::IsPressed(Controller::Button::kPadButton9)) {
		right = true;
	}

	bool enter = false;

	if (preKeys[DIK_RETURN] == 0 && keys[DIK_RETURN] != 0 || Controller::IsPressed(Controller::Button::kPadButton10)) {
		enter = true;
	}

	// 左に移動
	if (left) {

		titleSelection--;

		// 一番左から左に移動したら一番右へ
		if (titleSelection < 0) {
			titleSelection = 3;
		}
	}

	// 右に移動
	if (right) {

		titleSelection++;

		// 一番右から右に移動したら一番左へ
		if (titleSelection > 3) {
			titleSelection = 0;
		}
	}

	if (enter) {
		BGM::PlaySE(BGM::SE::CLICK);

		switch (titleSelection) {

		case 0:
			currentScene = SCENE_TUTORIAL;
			break;

		case 1:
			currentScene = SCENE_BOSS_SELECT;
			break;

		case 2:
			currentScene = SCENE_BGM;
			break;

		case 3:
			currentScene = SCENE_CREDITS;
			break;
		}
	}
}

// BGM・クレジット画面更新
void UpdateOtherScene(Scene& currentScene, const char keys[], const char preKeys[]) {
	const bool enter = (preKeys[DIK_RETURN] == 0 && keys[DIK_RETURN] != 0) ||
		Controller::IsPressed(Controller::Button::kPadButton10);

	if (enter) {
		currentScene = SCENE_TITLE;
	}
}

// タイトル専用の背景。戦闘中のプレイヤー状態には触れない。
void DrawTitleBackground() {
	static const int textures[] = {
		ResourceManager::LoadTexture("./Resources/images/Title/Background.png"),
		ResourceManager::LoadTexture("./Resources/images/Title/Background2.png"),
		ResourceManager::LoadTexture("./Resources/images/Title/Background5.png"),
		ResourceManager::LoadTexture("./Resources/images/Title/Background4.png"),
		ResourceManager::LoadTexture("./Resources/images/Title/Background3.png"),
		ResourceManager::LoadTexture("./Resources/images/Title/Background6.png"),
	};
	static const int runTexture = ResourceManager::LoadTexture("./Resources/images/Player/Player_runR.png");
	// 龍の登場画像をタイトルでも共用する。
	static const int dragonTexture = ResourceManager::LoadTexture("./Resources/images/Boss_B_Dragon/ryu_toujou.png");
	static float scroll[6] = {};
	static unsigned int runTimer = 0;
	const int backgroundOffsetY = -180; // 背景とプレイヤーを上へ移動
	const float speeds[6] = { 0.0f, 0.0f, 0.3f, 1.2f, 3.0f, 5.0f };
	Novice::SetBlendMode(kBlendModeNormal);
	for (int i = 0; i < 6; ++i) {
		// 空と月の手前、山の奥を龍が左から右へ横切る。
		if (i == 2 && dragonTexture >= 0) {
			const unsigned int cycle = runTimer % 480u;
			const int dragonWidth = 700;
			const int dragonHeight = 300;
			const int dragonSpeed = 12;
			if (cycle >= 90u && cycle < 310u) {
				const int elapsed = static_cast<int>(cycle - 90u);
				const int dx = -dragonWidth + elapsed * dragonSpeed;
				const int dy = 15;
				const int frame = (elapsed / 8) % 4;
				Novice::DrawQuad(dx, dy, dx + dragonWidth, dy,
					dx, dy + dragonHeight, dx + dragonWidth, dy + dragonHeight,
					frame * 700, 0, 700, 300, dragonTexture, 0xFFFFFFFFu);
			}
		}
		if (textures[i] < 0) continue;
		const int x = -static_cast<int>(scroll[i]);
		Novice::DrawSprite(x, backgroundOffsetY, textures[i], 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
		if (speeds[i] > 0.0f) {
			// 2枚並べて画面端から途切れないようにする。
			Novice::DrawSprite(x + 1920, backgroundOffsetY, textures[i], 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
			scroll[i] = std::fmod(scroll[i] + speeds[i], 1920.0f);
		}
	}
	// 上へ移動した地面の下端から画面下端まで、地面の色で埋める。
	Novice::DrawBox(0, 1080 + backgroundOffsetY, 1920, -backgroundOffsetY, 0.0f, 0x020516FFu, kFillModeSolid);
	// プレイヤーの足元も地面と同じ量だけ移動する。
	if (runTexture >= 0) {
		const int frame = static_cast<int>((runTimer / 6u) % 3u);
		const int size = 140;
		const int x = 925 - size / 2, y = 928 - size + backgroundOffsetY;
		Novice::DrawQuad(x, y, x + size, y, x, y + size, x + size, y + size,
			frame * 128, 0, 128, 128, runTexture, 0xFFFFFFFFu);
	}
	++runTimer;
}

// タイトル描画
void DrawTitleScene(int titleSelection) {

	DrawTitleBackground();

	// タイトルロゴを3枚の画像で描画する。
	static const int logo = ResourceManager::LoadTexture("./Resources/images/Title/Kiryuutoubatu.png");
	static const int slash = ResourceManager::LoadTexture("./Resources/images/Title/Kiryuutoubatu2.png");
	static const int subtitle = ResourceManager::LoadTexture("./Resources/images/Title/Kiryuutoubatu3.png");
	static int logoTimer = 0;
	if (logoTimer < 120) ++logoTimer;
	const int logoX = 460;
	const int logoY = 100;
	const int logoAlpha = logoTimer < 45 ? logoTimer * 255 / 45 : 255;
	const int slashAlpha = logoTimer < 45 ? 0 : (logoTimer < 65 ? (logoTimer - 45) * 255 / 20 : 255);
	const int subAlpha = logoTimer < 65 ? 0 : (logoTimer < 100 ? (logoTimer - 65) * 255 / 35 : 255);
	Novice::SetBlendMode(kBlendModeNormal);
	if (logo >= 0) Novice::DrawSprite(logoX, logoY, logo, 1.0f, 1.0f, 0.0f, WithAlpha(0xFFFFFF00u, logoAlpha));
	if (slash >= 0) {
		Novice::DrawSprite(logoX, logoY, slash, 1.0f, 1.0f, 0.0f, WithAlpha(0xFFFFFF00u, slashAlpha));
		if (logoTimer >= 65 && logoTimer < 85) {
			Novice::SetBlendMode(kBlendModeAdd);
			Novice::DrawSprite(logoX, logoY, slash, 1.0f, 1.0f, 0.0f, WithAlpha(0xFFFFFF00u, (85 - logoTimer) * 255 / 20));
			Novice::SetBlendMode(kBlendModeNormal);
		}
	}
	if (subtitle >= 0) Novice::DrawSprite(logoX, logoY, subtitle, 1.0f, 1.0f, 0.0f, WithAlpha(0xFFFFFF00u, subAlpha));
	static const int tutorialTexture = ResourceManager::LoadTexture("./Resources/images/Title/Tutorial.png");
	static const int playTexture = ResourceManager::LoadTexture("./Resources/images/Title/Play.png");
	static const int audioTexture = ResourceManager::LoadTexture("./Resources/images/Title/Audio.png");
	static const int creditTexture = ResourceManager::LoadTexture("./Resources/images/Title/Credit.png");
	static const int choiceTexture = ResourceManager::LoadTexture("./Resources/images/Title/Choice.png");

	DrawMenuButton(100, 780, "TUTORIAL", titleSelection == 0, tutorialTexture);

	DrawMenuButton(530, 780, "PLAY", titleSelection == 1, playTexture);

	DrawMenuButton(960, 780, "BGM", titleSelection == 2, audioTexture);

	DrawMenuButton(1460, 780, "CREDIT", titleSelection == 3, creditTexture);

	// 操作説明画像（300×100）を画面下部の中央に描画する。
	if (choiceTexture >= 0) {
		Novice::DrawSprite(810, 970, choiceTexture, 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
	}
	else {
		Novice::ScreenPrintf(380, 980, "A / D : SELECT    ENTER : GO");
	}
}

// ゲームオーバー描画
void DrawGameOverScene() {
	Novice::ScreenPrintf(540, 330, "GAME OVER");
	Novice::ScreenPrintf(490, 390, "Press ENTER to change scene");
}

// クリア描画
void DrawClearScene() {
	Novice::ScreenPrintf(540, 330, "GAME CLEAR");
	Novice::ScreenPrintf(490, 390, "Press ENTER to change scene");
}

// クレジット描画
void DrawCreditsScene() {

	Novice::ScreenPrintf(590, 220, "CREDITS");

	Novice::ScreenPrintf(490, 350, "Created by: (your name)");

	Novice::ScreenPrintf(480, 470, "ENTER を 押して タイトル に 戻る");
}

// ボス選択（A / D または十字キー、Enter で決定）
void UpdateBossSelectScene(Scene& currentScene, int& selection, const char keys[], const char preKeys[]) {
	const bool left = (keys[DIK_A] && !preKeys[DIK_A]) || Controller::IsPressed(Controller::Button::kPadButton2);
	const bool right = (keys[DIK_D] && !preKeys[DIK_D]) || Controller::IsPressed(Controller::Button::kPadButton3);

	if (left || right) {
		selection = 1 - selection;
	}

	if ((keys[DIK_RETURN] && !preKeys[DIK_RETURN]) || Controller::IsPressed(Controller::Button::kPadButton10)) {
		currentScene = selection == 0 ? SCENE_BOSS_A : SCENE_BOSS_B;
	}

	if (keys[DIK_BACK] && !preKeys[DIK_BACK]) {
		currentScene = SCENE_TITLE;
	}
}

void DrawBossSelectScene(int selection) {
	Novice::ScreenPrintf(830, 240, "SELECT BOSS");
	DrawMenuButton(480, 480, "BOSS A - ONI", selection == 0);
	DrawMenuButton(1060, 480, "BOSS B - DRAGON", selection == 1);
	Novice::ScreenPrintf(720, 680, "A / D : SELECT  ENTER : DECIDE  BACKSPACE : TITLE");
}
