#include "ResourceManager.h"
#include <Novice.h>
#include <cstdio>
#include <fstream>
#include <string>
#include <unordered_map>

namespace ResourceManager {
	namespace {
		std::unordered_map<std::string, int> textures;
		std::unordered_map<std::string, int> audio;

		int Load(std::unordered_map<std::string, int>& cache, const char* path, bool isAudio) {
			if (!path || !*path)
				return -1;
			std::string key(path);
			for (char& c : key)
				if (c == '\\')
					c = '/';
			if (key.compare(0, 2, "./") == 0)
				key.erase(0, 2);
			const auto it = cache.find(key);
			if (it != cache.end())
				return it->second;
			std::ifstream file(key, std::ios::binary);
			if (!file) {
				std::fprintf(stderr, "Resource not found: %s\n", path);
				return -1;
			}
			file.close();
			const int handle = isAudio ? Novice::LoadAudio(path) : Novice::LoadTexture(path);
			if (handle >= 0)
				cache.emplace(key, handle);
			return handle;
		}
	} // namespace
	int LoadTexture(const char* path) { return Load(textures, path, false); }
	int LoadAudio(const char* path) { return Load(audio, path, true); }
	void Preload() {
		// Boss A の画像素材
		const char* oniImages[] = {
			"./Resources/images/Boss_A_Oni/BossA_BackGround.png",
		};

		for (const char* path : oniImages) {
			LoadTexture(path);
		}
		// Boss B の画像素材
		const char* dragonImages[] = {
			"./Resources/images/Boss_B_Dragon/haikei.png",
			"./Resources/images/Boss_B_Dragon/ryunamae.png",
			"./Resources/images/Boss_B_Dragon/jimen.png",
			"./Resources/images/Boss_B_Dragon/tuki.png",
			"./Resources/images/Boss_B_Dragon/PARRY.png",
			"./Resources/images/Boss_B_Dragon/PERFECT.png",
			"./Resources/images/Boss_B_Dragon/BREAK.png",
			"./Resources/images/Boss_B_Dragon/ryu.png",
			"./Resources/images/Boss_B_Dragon/tosinmae.png",
			"./Resources/images/Boss_B_Dragon/sipo.png",
			"./Resources/images/Boss_B_Dragon/sipo2.png",
			"./Resources/images/Boss_B_Dragon/ryu_kousoku.png",
			"./Resources/images/Boss_B_Dragon/ryu_toujou.png",
			"./Resources/images/Boss_B_Dragon/maru.png",
			"./Resources/images/Boss_B_Dragon/kougeki1.png",
			"./Resources/images/Boss_B_Dragon/maru2.png",
			"./Resources/images/Boss_B_Dragon/tosin1.png",
			"./Resources/images/Boss_B_Dragon/tosin2.png",
			"./Resources/images/Boss_B_Dragon/kaminari1.png",
			"./Resources/images/Boss_B_Dragon/kaminari2.png",
			"./Resources/images/Boss_B_Dragon/ryu_down.png",
		};
		for (const char* path : dragonImages) LoadTexture(path);

		// Develop3で追加された画面・ボス表示用画像
		LoadTexture("./Resources/images/BossHP/BossHP.png");
		LoadTexture("./Resources/images/BossHP/BossHP2.png");
		LoadTexture("./Resources/images/Boss_A_Oni/oninamae.png");
		LoadTexture("./Resources/images/Boss_A_Oni/OniMenu.png");
		LoadTexture("./Resources/images/Boss_B_Dragon/ryunamae.png");
		LoadTexture("./Resources/images/Boss_B_Dragon/DragonMenu.png");
		LoadTexture("./Resources/images/Selection/setumei.png");
		LoadTexture("./Resources/images/Tutorial/kontoro-ra-.png");

		// チュートリアル画像（背景・地面・サンドバッグの各アニメーション）
		LoadTexture("./Resources/images/Tutorial/haikei_Tutorial.png");
		LoadTexture("./Resources/images/Tutorial/jimen_Tutorial.png");
		LoadTexture("./Resources/images/Tutorial/PunchingBag.png");
		LoadTexture("./Resources/images/Tutorial/PunchingBagBreak.png");
		LoadTexture("./Resources/images/Tutorial/PunchingBagDamages.png");
		LoadTexture("./Resources/images/Tutorial/TutorialMenu1.png");
		LoadTexture("./Resources/images/Tutorial/TutorialMenu2.png");
		LoadTexture("./Resources/images/Tutorial/TutorialMenu3.png");
		LoadTexture("./Resources/images/Tutorial/TutorialMenu4.png");
		LoadTexture("./Resources/images/Tutorial/TutorialEnd.png");

		// プレイヤー画像
		const char* playerImages[] = {
			"./Resources/images/Player/player_attck2L.png",
			"./Resources/images/Player/player_attck2R.png",
			"./Resources/images/Player/player_attckL.png",
			"./Resources/images/Player/player_attckR.png",
			"./Resources/images/Player/player_idel.png",
			"./Resources/images/Player/player_idel_L.png",
			"./Resources/images/Player/player_keriL.png",
			"./Resources/images/Player/player_keriR.png",
			"./Resources/images/Player/Player_runL.png",
			"./Resources/images/Player/Player_runR.png",
			"./Resources/images/Player/player_tubazeri.png"
		};
		for (const char* path : playerImages) LoadTexture(path);

		// BGM / SE は各再生時に必要なパスを ResourceManager 経由で読み込む。
	}

	void Clear() {
		// Noviceのリソース自体はFinalizeで解放される。ここではキャッシュを破棄する。
		textures.clear();
		audio.clear();
	}
} // namespace ResourceManager
