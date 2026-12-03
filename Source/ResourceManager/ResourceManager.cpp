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
	LoadTexture("./Resources/images/haikei.png");
	LoadTexture("./Resources/images/jimen.png");
	LoadTexture("./Resources/images/tuki.png");
	LoadTexture("./Resources/images/PARRY.png");
	LoadTexture("./Resources/images/PERFECT.png");
	LoadTexture("./Resources/images/BREAK.png");
	LoadTexture("./Resources/images/ryu.png");
	LoadTexture("./Resources/images/tosinmae.png");
	LoadTexture("./Resources/images/sipo.png");
	LoadTexture("./Resources/images/sipo2.png");
	LoadTexture("./Resources/images/player_idel.png");
	LoadTexture("./Resources/images/player_idel_L.png");
	LoadTexture("./Resources/images/Player_runR.png");
	LoadTexture("./Resources/images/Player_runL.png");
	LoadTexture("./Resources/images/player_tubazeri.png");
	LoadTexture("./Resources/images/player_attckL.png");
	LoadTexture("./Resources/images/player_attckR.png");
	LoadTexture("./Resources/images/player_attck2R.png");
	LoadTexture("./Resources/images/player_attck2L.png");
	LoadTexture("./Resources/images/ryu_toujou.png");
	LoadTexture("./Resources/images/maru.png");
	LoadTexture("./Resources/images/kougeki1.png");
	LoadTexture("./Resources/images/maru2.png");
	LoadTexture("./Resources/images/tosin1.png");
	LoadTexture("./Resources/images/tosin2.png");
	LoadTexture("./Resources/images/kaminari1.png");
	LoadTexture("./Resources/images/kaminari2.png");
	// SE素材を先読み。BGM側から呼んでもキャッシュが再利用される。
	LoadAudio("./Resources/Sounds/coin_se.mp3");
}
void Clear() {
	// Noviceのリソース自体はFinalizeで解放される。ここではキャッシュを破棄する。
	textures.clear();
	audio.clear();
}
} // namespace ResourceManager
