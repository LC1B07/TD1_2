
#include "../Scene/scene.h"
#include "../TimeAttack/TimeAttack.h"

#include "../BGM/BGM.h"
#include "../Controller/Controller.h"
#include "../ResourceManager/ResourceManager.h"
#include <cmath>

// Debug専用の文字描画。Releaseでは引数も評価せず、描画しない。
#if defined(_DEBUG)
#define DEBUG_SCREEN_PRINTF(...) Novice::ScreenPrintf(__VA_ARGS__)
#else
// 変数の参照を残し、未使用変数の警告を防ぐ。
#define DEBUG_SCREEN_PRINTF(...)                                                                                                                                                                       \
	do {                                                                                                                                                                                               \
		if (false) {                                                                                                                                                                                   \
			Novice::ScreenPrintf(__VA_ARGS__);                                                                                                                                                         \
		}                                                                                                                                                                                              \
	} while (false)
#endif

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
	} else {
		DEBUG_SCREEN_PRINTF(x + 95, y + 32, "%s", label);
	}

	// 選択マーク
	if (selected) {
		DEBUG_SCREEN_PRINTF(x + 25, y + 32, ">");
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
	const bool enter = (preKeys[DIK_RETURN] == 0 && keys[DIK_RETURN] != 0) || Controller::IsPressed(Controller::Button::kPadButton10);

	if (enter) {
		currentScene = SCENE_TITLE;
	}
}

// BGM/SE設定画面。上下で項目選択、左右で音量調整、決定で戻る。
void UpdateAudioSettingsScene(Scene& currentScene, int& selection, const char keys[], const char preKeys[]) {
	const bool up = (keys[DIK_W] && !preKeys[DIK_W]) || Controller::IsPressed(Controller::Button::kPadButton0);
	const bool down = (keys[DIK_S] && !preKeys[DIK_S]) || Controller::IsPressed(Controller::Button::kPadButton1);
	const bool left = (keys[DIK_A] && !preKeys[DIK_A]) || Controller::IsPressed(Controller::Button::kPadButton2) || Controller::IsLeftStickLeftPressed();
	const bool right = (keys[DIK_D] && !preKeys[DIK_D]) || Controller::IsPressed(Controller::Button::kPadButton3) || Controller::IsLeftStickRightPressed();
	const bool back = (keys[DIK_RETURN] && !preKeys[DIK_RETURN]) || Controller::IsPressed(Controller::Button::kPadButton10) || Controller::IsPressed(Controller::Button::kPadButton12);

	if (up)
		selection = 0;
	if (down)
		selection = 1;
	if (left || right) {
		const float delta = right ? 0.05f : -0.05f;
		if (selection == 0) {
			BGM::SetBGMVolume(BGM::GetBGMVolume() + delta);
		} else {
			BGM::SetSEVolume(BGM::GetSEVolume() + delta);
			// SE音量は変更した瞬間にクリック音で確認できる。
			BGM::PlaySE(BGM::SE::CLICK);
		}
	}
	if (back) {
		BGM::PlaySE(BGM::SE::CLICK);
		currentScene = SCENE_TITLE;
	}
}

static void DrawVolumeBar(int x, int y, float volume, bool selected) {
	const int width = 500;
	Novice::DrawBox(x, y, width, 30, 0.0f, 0x182235FFu, kFillModeSolid);
	Novice::DrawBox(x, y, static_cast<int>(width * volume), 30, 0.0f, selected ? 0x69BFFFFFu : 0x5596C8FFu, kFillModeSolid);
	Novice::DrawBox(x, y, width, 30, 0.0f, selected ? 0xB8E5FFFFu : 0x64748BFFu, kFillModeWireFrame);
}

// Resources/images/BGM/DamageNumber.png (320x32) の数字スプライトを使って音量を表示する。
static void DrawVolumeNumber(int x, int y, int value) {
	const int numberTexture = ResourceManager::LoadTexture("./Resources/images/BGM/DamageNumber.png");
	if (numberTexture < 0)
		return;

	if (value < 0)
		value = 0;
	if (value > 100)
		value = 100;

	const int digitWidth = 32;
	const int digitHeight = 32;
	const int drawWidth = 24;
	const int drawHeight = 24;
	const int digits = (value >= 100) ? 3 : (value >= 10 ? 2 : 1);
	int divisor = (digits == 3) ? 100 : (digits == 2 ? 10 : 1);
	const int startX = x + (3 - digits) * drawWidth; // 3桁分の右端をそろえる。

	for (int i = 0; i < digits; ++i) {
		const int digit = (value / divisor) % 10;
		const int drawX = startX + i * drawWidth;
		Novice::DrawQuad(drawX, y, drawX + drawWidth, y, drawX, y + drawHeight, drawX + drawWidth, y + drawHeight, digit * digitWidth, 0, digitWidth, digitHeight, numberTexture, 0xFFFFFFFFu);
		divisor /= 10;
	}
}

// 文字画像を指定領域の中央に、縦横比を維持して描画する。
static void DrawBGMTextImage(int texture, int width, int height, int x, int y, float maxWidth, float maxHeight) {
	if (texture < 0)
		return;
	const float sx = maxWidth / static_cast<float>(width);
	const float sy = maxHeight / static_cast<float>(height);
	const float scale = sx < sy ? sx : sy;
	Novice::DrawSprite(x + static_cast<int>((maxWidth - width * scale) * 0.5f), y + static_cast<int>((maxHeight - height * scale) * 0.5f), texture, scale, scale, 0.0f, 0xFFFFFFFFu);
}

void DrawAudioSettingsScene(int selection) {
	DrawTitleBackground();
	Novice::SetBlendMode(kBlendModeNormal);
	// BGM画面用の文字画像を読み込む。
	static const int titleTexture = ResourceManager::LoadTexture("./Resources/images/BGM/BGM1.png");
	static const int bgmLabelTexture = ResourceManager::LoadTexture("./Resources/images/BGM/BGM2.png");
	static const int seLabelTexture = ResourceManager::LoadTexture("./Resources/images/BGM/BGM3.png");
	static const int keyboardSwitchTexture = ResourceManager::LoadTexture("./Resources/images/BGM/BGM4.png");
	static const int keyboardVolumeTexture = ResourceManager::LoadTexture("./Resources/images/BGM/BGM5.png");
	static const int controllerSwitchTexture = ResourceManager::LoadTexture("./Resources/images/BGM/BGM6.png");
	static const int controllerVolumeTexture = ResourceManager::LoadTexture("./Resources/images/BGM/BGM7.png");
	static const int returnInputTexture = ResourceManager::LoadTexture("./Resources/images/BGM/BGM8.png");
	static const int returnTextTexture = ResourceManager::LoadTexture("./Resources/images/BGM/BGM9.png");

    // 画面中央の設定パネル。文字素材を拡大したため、余白も広めに確保する。
    constexpr int panelX = 420;
    constexpr int panelY = 235;
    constexpr int panelWidth = 1080;
    constexpr int panelHeight = 660;
    Novice::DrawBox(panelX, panelY, panelWidth, panelHeight, 0.0f, 0x101827E8u, kFillModeSolid);
    Novice::DrawBox(panelX, panelY, panelWidth, panelHeight, 0.0f, 0x8BCBFFFFu, kFillModeWireFrame);

    // BGM画面の文字説明はBGM1～BGM9の画像素材を使用する。
    static const int bgmImages[] = {
        ResourceManager::LoadTexture("./Resources/images/BGM/BGM1.png"),
        ResourceManager::LoadTexture("./Resources/images/BGM/BGM2.png"),
        ResourceManager::LoadTexture("./Resources/images/BGM/BGM3.png"),
        ResourceManager::LoadTexture("./Resources/images/BGM/BGM4.png"),
        ResourceManager::LoadTexture("./Resources/images/BGM/BGM5.png"),
        ResourceManager::LoadTexture("./Resources/images/BGM/BGM6.png"),
        ResourceManager::LoadTexture("./Resources/images/BGM/BGM7.png"),
        ResourceManager::LoadTexture("./Resources/images/BGM/BGM8.png"),
        ResourceManager::LoadTexture("./Resources/images/BGM/BGM9.png")
    };

    // 見出しを大きく表示。
    if (bgmImages[0] >= 0) {
        Novice::DrawSprite(840, 250, bgmImages[0], 1.2f, 1.2f, 0.0f, 0xFFFFFFFFu);
    }

    // BGM音量
    if (selection == 0) Novice::ScreenPrintf(485, 445, ">");
    if (bgmImages[1] >= 0) Novice::DrawSprite(520, 405, bgmImages[1], 0.85f, 0.85f, 0.0f, 0xFFFFFFFFu);
    DrawVolumeBar(870, 430, BGM::GetBGMVolume(), selection == 0);
    DrawVolumeNumber(1390, 432, static_cast<int>(BGM::GetBGMVolume() * 100.0f + 0.5f));

    // SE音量
    if (selection == 1) Novice::ScreenPrintf(485, 585, ">");
    if (bgmImages[2] >= 0) Novice::DrawSprite(520, 545, bgmImages[2], 0.85f, 0.85f, 0.0f, 0xFFFFFFFFu);
    DrawVolumeBar(870, 570, BGM::GetSEVolume(), selection == 1);
    DrawVolumeNumber(1390, 572, static_cast<int>(BGM::GetSEVolume() * 100.0f + 0.5f));

    // 操作説明も従来より大きくし、3行に分けて読みやすく配置する。
    if (bgmImages[3] >= 0) Novice::DrawSprite(485, 685, bgmImages[3], 0.65f, 0.65f, 0.0f, 0xFFFFFFFFu);
    if (bgmImages[4] >= 0) Novice::DrawSprite(1040, 685, bgmImages[4], 0.65f, 0.65f, 0.0f, 0xFFFFFFFFu);
    if (bgmImages[5] >= 0) Novice::DrawSprite(485, 755, bgmImages[5], 0.55f, 0.55f, 0.0f, 0xFFFFFFFFu);
    if (bgmImages[6] >= 0) Novice::DrawSprite(1040, 755, bgmImages[6], 0.55f, 0.55f, 0.0f, 0xFFFFFFFFu);
    if (bgmImages[7] >= 0) Novice::DrawSprite(485, 820, bgmImages[7], 0.55f, 0.55f, 0.0f, 0xFFFFFFFFu);
    if (bgmImages[8] >= 0) Novice::DrawSprite(1040, 820, bgmImages[8], 0.55f, 0.55f, 0.0f, 0xFFFFFFFFu);
}

// タイトル専用の背景。戦闘中のプレイヤー状態には触れない。
static void DrawTitleBackgroundImpl(bool titleClash) {
	static const int textures[] = {
	    ResourceManager::LoadTexture("./Resources/images/Title/Background.png"),  ResourceManager::LoadTexture("./Resources/images/Title/Background2.png"),
	    ResourceManager::LoadTexture("./Resources/images/Title/Background5.png"), ResourceManager::LoadTexture("./Resources/images/Title/Background4.png"),
	    ResourceManager::LoadTexture("./Resources/images/Title/Background3.png"), ResourceManager::LoadTexture("./Resources/images/Title/Background6.png"),
	};
	static const int runTexture = ResourceManager::LoadTexture("./Resources/images/Player/Player_runR.png");
	// 龍の登場画像をタイトルでも共用する。
	static const int dragonTexture = ResourceManager::LoadTexture("./Resources/images/Boss_B_Dragon/ryu_toujou.png");
	static float scroll[6] = {};
	static unsigned int runTimer = 0;
	static unsigned int encounterTimer = 0;
	const unsigned int encounter = encounterTimer % 720u;
	const bool clashing = titleClash && encounter >= 372u && encounter < 480u;
	if (titleClash)
		++encounterTimer;
	static const int oniRush = ResourceManager::LoadTexture("./Resources/images/Boss_A_Oni/Oni_Rush.png");
	static const int oniClash = ResourceManager::LoadTexture("./Resources/images/Boss_A_Oni/Oni_Clash.png");
	static const int playerClash = ResourceManager::LoadTexture("./Resources/images/Player/player_tubazeri.png");
	const int backgroundOffsetY = -180; // 背景とプレイヤーを上へ移動
	const float speeds[6] = {0.0f, 0.0f, 0.3f, 1.2f, 3.0f, 5.0f};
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
				Novice::DrawQuad(dx, dy, dx + dragonWidth, dy, dx, dy + dragonHeight, dx + dragonWidth, dy + dragonHeight, frame * 700, 0, 700, 300, dragonTexture, 0xFFFFFFFFu);
			}
		}
		if (textures[i] < 0)
			continue;
		const int x = -static_cast<int>(scroll[i]);
		Novice::DrawSprite(x, backgroundOffsetY, textures[i], 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
		if (speeds[i] > 0.0f) {
			// 2枚並べて画面端から途切れないようにする。
			Novice::DrawSprite(x + 1920, backgroundOffsetY, textures[i], 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
			if (!clashing)
				scroll[i] = std::fmod(scroll[i] + speeds[i], 1920.0f);
		}
	}
	// 上へ移動した地面の下端から画面下端まで、地面の色で埋める。
	Novice::DrawBox(0, 1080 + backgroundOffsetY, 1920, -backgroundOffsetY, 0.0f, 0x020516FFu, kFillModeSolid);
	// プレイヤーの足元も地面と同じ量だけ移動する。
	if (runTexture >= 0 && (!clashing || playerClash < 0)) {
		const int frame = static_cast<int>((runTimer / 6u) % 3u);
		const int size = 140;
		const int footPixels[3] = {122, 126, 125};
		const int x = 925 - size / 2, y = 928 + backgroundOffsetY - footPixels[frame] * size / 128;
		Novice::DrawQuad(x, y, x + size, y, x, y + size, x + size, y + size, frame * 128, 0, 128, 128, runTexture, 0xFFFFFFFFu);
	}
	// タイトル専用の演出。戦闘状態や入力には影響させない。
	if (titleClash && encounter >= 300u && encounter < 540u) {
		constexpr int feet = 748;
		constexpr int contactOniX = 1090;
		int center = contactOniX;
		if (encounter < 372u)
			center += static_cast<int>((372u - encounter) * 15u);
		const bool knockback = encounter >= 480u;
		const float flyTime = knockback ? static_cast<float>(encounter - 480u) : 0.0f;
		if (knockback)
			center += static_cast<int>(flyTime * 26.0f);
		const int shake = clashing ? ((encounter / 2u) % 2u ? 3 : -3) : 0;
		if (clashing && playerClash >= 0) {
			// 256×128の鍔迫り合い画像は1枚として使用する。
			const int x = 785 - shake;
			Novice::DrawQuad(x, feet - 140, x + 280, feet - 140, x, feet, x + 280, feet, 0, 0, 256, 128, playerClash, 0xFFFFFFFFu);
		}
		if ((clashing || knockback) && oniClash >= 0) {
			const int frame = knockback ? 1 : static_cast<int>(((encounter - 372u) / 8u) % 2u);
			constexpr int frameSize = 768;
			constexpr int size = 768; // 他の鬼素材と同じ等倍描画
			constexpr int anchorX = 384;
			constexpr int anchorY = 640;
			const int right = center + anchorX + shake;
			// 吹き飛び中は放物線を描いて右上へ移動する。
			const int lift = knockback ? static_cast<int>(std::fmax(0.0f, 15.0f * flyTime - 0.24f * flyTime * flyTime)) : 0;
			const int top = feet - anchorY - lift;
			Novice::DrawQuad(right, top, right - size, top, right, top + size, right - size, top + size, frame * frameSize, 0, frameSize, frameSize, oniClash, 0xFFFFFFFFu);
		} else if (oniRush >= 0) {
			const int frame = static_cast<int>((encounter / 5u) % 4u);
			const int size = 768; // 鬼の走り画像を等倍で描画
			const int left = center - size / 2;
			const int right = left + size;
			const int footPixels[4] = {641, 641, 640, 641}; // ほぼ透明な画素を除いた実際の足元
			const int top = feet - footPixels[frame] * size / 768;
			const bool retreat = encounter >= 480u;
			const int x0 = retreat ? left : right;
			const int x1 = retreat ? right : left;
			Novice::DrawQuad(x0, top, x1, top, x0, top + size, x1, top + size, frame * 768, 0, 768, 768, oniRush, 0xFFFFFFFFu);
		}
		if ((clashing && encounter % 8u < 3u) || (knockback && flyTime < 6.0f)) {
			// 少数の線だけで接触時の火花を表現する。
			for (int i = 0; i < 6; ++i) {
				const float angle = i * 1.0471976f + static_cast<float>(encounter) * 0.1f;
				const int dx = static_cast<int>(std::cos(angle) * (knockback ? 48.0f : 22.0f));
				const int dy = static_cast<int>(std::sin(angle) * (knockback ? 48.0f : 22.0f));
				Novice::DrawLine(1010, 665, 1010 + dx, 665 + dy, 0xFFE6A0FFu);
			}
		}
	}
	++runTimer;
}

void DrawTitleBackground() { DrawTitleBackgroundImpl(false); }

// タイトル描画
void DrawTitleScene(int titleSelection) {

	DrawTitleBackgroundImpl(true);

	// タイトルロゴを3枚の画像で描画する。
	static const int logo = ResourceManager::LoadTexture("./Resources/images/Title/Kiryuutoubatu.png");
	static const int slash = ResourceManager::LoadTexture("./Resources/images/Title/Kiryuutoubatu2.png");
	static const int subtitle = ResourceManager::LoadTexture("./Resources/images/Title/Kiryuutoubatu3.png");
	static int logoTimer = 0;
	if (logoTimer < 120)
		++logoTimer;
	const int logoX = 460;
	const int logoY = 100;
	const int logoAlpha = logoTimer < 45 ? logoTimer * 255 / 45 : 255;
	const int slashAlpha = logoTimer < 45 ? 0 : (logoTimer < 65 ? (logoTimer - 45) * 255 / 20 : 255);
	const int subAlpha = logoTimer < 65 ? 0 : (logoTimer < 100 ? (logoTimer - 65) * 255 / 35 : 255);
	Novice::SetBlendMode(kBlendModeNormal);
	if (logo >= 0)
		Novice::DrawSprite(logoX, logoY, logo, 1.0f, 1.0f, 0.0f, WithAlpha(0xFFFFFF00u, logoAlpha));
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
	} else {
		DEBUG_SCREEN_PRINTF(380, 980, "A / D : SELECT    ENTER : GO");
	}
}

// リザルト専用の背景。上部の色から下部の黒へ滑らかに変化させる。
static void DrawResultBackground(bool clear) {
	Novice::SetBlendMode(kBlendModeNormal);
	static const int clearBg = ResourceManager::LoadTexture("./Resources/images/Clear/ResultGradient.png");
	static const int failBg = ResourceManager::LoadTexture("./Resources/images/GameOver/ResultGradient.png");
	const int texture = clear ? clearBg : failBg;
	if (texture >= 0) {
		Novice::DrawSprite(0, 0, texture, 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
		return;
	}
	// 読み込み失敗時は従来の描画を使用する。
	for (int y = 0; y < 1080; y += 4) {
		const float t = 1.0f - static_cast<float>(y) / 1080.0f;
		const float light = t * t;
		const unsigned int r = static_cast<unsigned int>(9.0f + (clear ? 137.0f : 96.0f) * light);
		const unsigned int g = static_cast<unsigned int>(9.0f + (clear ? 103.0f : 16.0f) * light);
		const unsigned int b = static_cast<unsigned int>(9.0f + (clear ? 50.0f : 22.0f) * light);
		Novice::DrawBox(0, y, 1920, 4, 0.0f, (r << 24) | (g << 16) | (b << 8) | 255u, kFillModeSolid);
	}
}

// 選択中の項目だけ明るくする。文字画像は200×100。
static void DrawResultButton(int x, bool selected, bool clear, int texture, const char* fallback) {
	const unsigned int edge = clear ? 0xE5C17BFFu : 0xE15C55FFu;
	Novice::DrawBox(x, 770, 420, 110, 0.0f, selected ? (clear ? 0x49371FFFu : 0x45191FFFu) : 0x101010FFu, kFillModeSolid);
	Novice::DrawBox(x, 770, 420, 110, 0.0f, selected ? edge : 0x555555FFu, kFillModeWireFrame);
	if (texture >= 0)
		Novice::DrawSprite(x + 110, 775, texture, 1.0f, 1.0f, 0.0f, selected ? 0xFFFFFFFFu : 0xBBBBBBFFu);
	else
		DEBUG_SCREEN_PRINTF(x + 130, 815, "%s", fallback);
}

void UpdateResultScene(Scene& currentScene, int& selection, Scene retryScene, const char keys[], const char preKeys[]) {

	const int count = 3;
	if (selection < 0 || selection >= count)
		selection = 0;
	const bool left = (keys[DIK_A] && !preKeys[DIK_A]) || Controller::IsPressed(Controller::Button::kPadButton2) || Controller::IsLeftStickLeftPressed();
	const bool right = (keys[DIK_D] && !preKeys[DIK_D]) || Controller::IsPressed(Controller::Button::kPadButton3) || Controller::IsLeftStickRightPressed();
	if (left)
		selection = (selection + count - 1) % count;
	if (right)
		selection = (selection + 1) % count;
	if ((keys[DIK_RETURN] && !preKeys[DIK_RETURN]) || Controller::IsPressed(Controller::Button::kPadButton10)) {
		BGM::PlaySE(BGM::SE::CLICK);
		if (selection == 0)
			currentScene = retryScene;
		else if (selection == count - 1)
			currentScene = SCENE_TITLE;
		else
			currentScene = SCENE_BOSS_SELECT;
	}
}

static void DrawResultScene(bool clear, int selection) {
	static const int success = ResourceManager::LoadTexture("./Resources/images/Clear/Seikou.png");
	static const int failure = ResourceManager::LoadTexture("./Resources/images/GameOver/sipai.png");
	static const int retry = ResourceManager::LoadTexture("./Resources/images/Result/saicyousen.png");
	static const int boss = ResourceManager::LoadTexture("./Resources/images/Result/Bosssentaku.png");
	static const int title = ResourceManager::LoadTexture("./Resources/images/Result/Titlemodori.png");
	static const int choice = ResourceManager::LoadTexture("./Resources/images/Title/Choice.png");
	DrawResultBackground(clear);
	const int logo = clear ? success : failure;
	// 500×500のロゴを1.5倍で中央に描画する。
	if (logo >= 0)
		Novice::DrawSprite(585, 0, logo, 1.5f, 1.5f, 0.0f, 0xFFFFFFFFu);
	else
		DEBUG_SCREEN_PRINTF(860, 330, clear ? "GAME CLEAR" : "GAME OVER");
	if (clear) {
		DrawResultButton(270, selection == 0, true, retry, "RETRY");
		DrawResultButton(750, selection == 1, true, boss, "BOSS SELECT");
		DrawResultButton(1230, selection == 2, true, title, "TITLE");
		if (TimeAttack::Get().boss >= 0 && TimeAttack::Get().finished) {
			TimeAttack::DrawTime(TimeAttack::Now(), 960, 610, 72, TimeAttack::Get().record ? 0xFFD060FFu : 0xFFFFFFFFu);
			TimeAttack::DrawTime(TimeAttack::Get().best[TimeAttack::Get().boss], 960, 690, 40, 0xE5C17BFFu);
		}
	} else {
		DrawResultButton(270, selection == 0, false, retry, "RETRY");
		DrawResultButton(750, selection == 1, false, boss, "BOSS SELECT");
		DrawResultButton(1230, selection == 2, false, title, "TITLE");
	}
	if (choice >= 0)
		Novice::DrawSprite(810, 970, choice, 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
}

// ゲームオーバー描画
void DrawGameOverScene(int selection) { DrawResultScene(false, selection); }

// クリア描画
void DrawClearScene(int selection) { DrawResultScene(true, selection); }

// リザルト全体に黒い矩形を重ね、透明度を徐々に下げる。
void DrawResultFade(int timer, int duration) {
	if (duration <= 0 || timer >= duration)
		return;
	const int alpha = timer <= 0 ? 255 : 255 - timer * 255 / duration;
	Novice::SetBlendMode(kBlendModeNormal);
	Novice::DrawBox(0, 0, kWidth, kHeight, 0.0f, WithAlpha(0x00000000u, alpha), kFillModeSolid);
}

// クレジット描画
void DrawCreditsScene() {

	Novice::ScreenPrintf(590, 220, "CREDITS");

	Novice::ScreenPrintf(490, 350, "Created by: (your name)");

	DEBUG_SCREEN_PRINTF(920, 330, "CREDITS");
	DEBUG_SCREEN_PRINTF(820, 470, "Created by: (your name)");
	DEBUG_SCREEN_PRINTF(790, 680, "PRESS ENTER / X TO RETURN");
}

// ボス選択（A / D または十字キー、Enter で決定）
void UpdateBossSelectScene(Scene& currentScene, int& selection, const char keys[], const char preKeys[]) {
	const bool left = (keys[DIK_A] && !preKeys[DIK_A]) || Controller::IsPressed(Controller::Button::kPadButton2) || Controller::IsLeftStickLeftPressed();
	const bool right = (keys[DIK_D] && !preKeys[DIK_D]) || Controller::IsPressed(Controller::Button::kPadButton3) || Controller::IsLeftStickRightPressed();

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

// ボス選択専用のプレビュー。戦闘状態は変更しない。
static void DrawSelectionOni(unsigned int timer) {
	static const int texture = ResourceManager::LoadTexture("./Resources/images/Boss_A_Oni/Oni_Idle.png");
	if (texture < 0)
		return;
	// 768×768 の待機画像を横4コマ、8フレームごとに切り替える。
	const int frame = static_cast<int>((timer / 8u) % 4u);
	// 透明余白を考慮し、鬼本体を左側パネルの中央に配置する。
	constexpr int size = 1152;
	constexpr int x = -130;
	constexpr int y = -420;
	Novice::DrawQuad(x, y, x + size, y, x, y + size, x + size, y + size, frame * 768, 0, 768, 768, texture, 0xFFFFFFFFu);
}

void DrawBossSelectScene(int selection) {
	static const int oniText = ResourceManager::LoadTexture("./Resources/images/Selection/Onitoubatu.png");
	static const int dragonText = ResourceManager::LoadTexture("./Resources/images/Selection/ryutoubatu.png");
	static const int dragonGuide = ResourceManager::LoadTexture("./Resources/images/Selection/setumei.png");
	static const int back = ResourceManager::LoadTexture("./Resources/images/Selection/BackspaceTitel.png");
	static const int choice = ResourceManager::LoadTexture("./Resources/images/Title/Choice.png");
	static const int sky = ResourceManager::LoadTexture("./Resources/images/Title/Background.png");
	static const int bg = ResourceManager::LoadTexture("./Resources/images/Boss_B_Dragon/haikei.png");
	static const int moon = ResourceManager::LoadTexture("./Resources/images/Boss_B_Dragon/tuki.png");
	static const int dragon = ResourceManager::LoadTexture("./Resources/images/Boss_B_Dragon/ryu_toujou.png");
	static unsigned int timer = 0;
	++timer;
	Novice::SetBlendMode(kBlendModeNormal);
	Novice::DrawBox(0, 0, 960, 1080, 0.0f, 0x35151CFFu, kFillModeSolid);
	Novice::DrawBox(960, 0, 960, 1080, 0.0f, 0x142A46FFu, kFillModeSolid);
	if (sky >= 0)
		Novice::DrawQuad(0, 0, 960, 0, 0, 1080, 960, 1080, 0, 0, 1920, 1080, sky, 0xFF9999FFu);
	if (bg >= 0)
		Novice::DrawQuad(960, 0, 1920, 0, 960, 1080, 1920, 1080, 0, 0, 1920, 1080, bg, 0x99BBFFFFu);
	if (moon >= 0)
		Novice::DrawSprite(1250, 70, moon, 1.0f, 1.0f, 0.0f, 0xAACCFFFFu);
	DrawSelectionOni(timer);
	if (dragon >= 0) {
		const int frame = static_cast<int>((timer / 8u) % 4u);
		const int y = 210 + static_cast<int>(std::sin(timer * 0.04f) * 15.0f);
		Novice::DrawQuad(1020, y, 1860, y, 1020, y + 360, 1860, y + 360, frame * 700, 0, 700, 300, dragon, 0xFFFFFFFFu);
	}
	// 赤い火の粉と青い魔力粒子。
	Novice::SetBlendMode(kBlendModeAdd);
	for (int side = 0; side < 2; ++side) {
		for (unsigned int i = 0; i < 42; ++i) {
			const int x = side * 960 + static_cast<int>((i * 137u + timer * (1u + i % 3u)) % 960u);
			const int y = 900 - static_cast<int>((i * 83u + timer * (2u + i % 4u)) % 900u);
			const int r = 2 + static_cast<int>(i % 4u);
			Novice::DrawEllipse(x, y, r, r, 0.0f, side == 0 ? 0xFF653477u : 0x55CCFF77u, kFillModeSolid);
		}
	}
	Novice::SetBlendMode(kBlendModeNormal);
	if (oniText >= 0)
		Novice::DrawSprite(255, 490, oniText, 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
	if (dragonText >= 0)
		Novice::DrawSprite(1215, 490, dragonText, 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
	// 龍の攻略説明を選択画面の右上に表示する。
	if (dragonGuide >= 0)
		Novice::DrawSprite(1380, 30, dragonGuide, 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
	TimeAttack::DrawTime(TimeAttack::Get().best[0], 480, 910, 32);
	TimeAttack::DrawTime(TimeAttack::Get().best[1], 1440, 910, 32);
	// 非選択側を暗くして、選択中の枠を発光させる。
	Novice::DrawBox(selection == 0 ? 960 : 0, 0, 960, 950, 0.0f, 0x00000099u, kFillModeSolid);
	const int sx = selection == 0 ? 0 : 960;
	const unsigned int edge = selection == 0 ? 0xFF8755FFu : 0x75DFFFFFu;
	for (int i = 0; i < 4; ++i)
		Novice::DrawBox(sx + 12 + i, 12 + i, 936 - i * 2, 926 - i * 2, 0.0f, edge, kFillModeWireFrame);
	Novice::DrawBox(0, 950, 1920, 130, 0.0f, 0x090D17FFu, kFillModeSolid);
	if (choice >= 0)
		Novice::DrawSprite(650, 965, choice, 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
	if (back >= 0)
		Novice::DrawSprite(970, 965, back, 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
}
