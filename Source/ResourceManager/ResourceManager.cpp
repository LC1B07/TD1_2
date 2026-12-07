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
		LoadTexture("./Resources/haikei.png");
		LoadTexture("./Resources/jimen.png");
		LoadTexture("./Resources/tuki.png");
		LoadTexture("./Resources/PARRY.png");
		LoadTexture("./Resources/PERFECT.png");
		LoadTexture("./Resources/BREAK.png");
		LoadTexture("./Resources/ryu.png");
		LoadTexture("./Resources/tosinmae.png");
		LoadTexture("./Resources/sipo.png");
		LoadTexture("./Resources/sipo2.png");
		LoadTexture("./Resources/ryu_kousoku.png");
		LoadTexture("./Resources/player_idel.png");
		LoadTexture("./Resources/player_idel_L.png");
		LoadTexture("./Resources/Player_runR.png");
		LoadTexture("./Resources/Player_runL.png");
		LoadTexture("./Resources/player_tubazeri.png");
		LoadTexture("./Resources/player_attckL.png");
		LoadTexture("./Resources/player_attckR.png");
		LoadTexture("./Resources/player_attck2R.png");
		LoadTexture("./Resources/player_attck2L.png");
		LoadTexture("./Resources/ryu_toujou.png");
		LoadTexture("./Resources/maru.png");
		LoadTexture("./Resources/kougeki1.png");
		LoadTexture("./Resources/maru2.png");
		LoadTexture("./Resources/tosin1.png");
		LoadTexture("./Resources/tosin2.png");
		LoadTexture("./Resources/kaminari1.png");
		LoadTexture("./Resources/kaminari2.png");
		LoadTexture("./Resources/ryu_down.png");
		LoadTexture("./Resources/player_keriR.png");
		LoadTexture("./Resources/player_keriL.png");
		// 効果音は龍戦初期化時に読み込む。BGMは追加しない。
	}
	void Clear() {
		// Noviceのリソース自体はFinalizeで解放される。ここではキャッシュを破棄する。
		textures.clear();
		audio.clear();
	}
} // namespace ResourceManager
