#pragma once

// Novice::Initialize後に呼ぶ。画像・音声はパスごとに1度だけ読み込む。
namespace ResourceManager {
int LoadTexture(const char* path);
int LoadAudio(const char* path);
void Preload();
void Clear(); // Novice::Finalize直前に管理テーブルを破棄
} // namespace ResourceManager
