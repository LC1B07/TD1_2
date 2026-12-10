#include "BossA.h"
#include "../../Effect/effect.h"
#include "../../Player/player.h"
#include "../../ResourceManager/ResourceManager.h"
#include <cmath>

// Debug専用の文字描画。Releaseでは引数も評価せず、描画しない。
#if defined(_DEBUG)
// 通常戦闘のデバッグ表示は維持し、撃破演出中だけ非表示にする。
static bool showBattleDebugText = true;
#define DEBUG_SCREEN_PRINTF(...)                                                                                                                                                                       \
	do {                                                                                                                                                                                               \
		if (showBattleDebugText) {                                                                                                                                                                     \
			Novice::ScreenPrintf(__VA_ARGS__);                                                                                                                                                         \
		}                                                                                                                                                                                              \
	} while (false)
#else
// 変数の参照を残し、未使用変数の警告を防ぐ。
#define DEBUG_SCREEN_PRINTF(...)                                                                                                                                                                       \
	do {                                                                                                                                                                                               \
		if (false) {                                                                                                                                                                                   \
			Novice::ScreenPrintf(__VA_ARGS__);                                                                                                                                                         \
		}                                                                                                                                                                                              \
	} while (false)
#endif

// ダメージ数字画像（0～9、1文字32×32）を中央揃えで描画する。
namespace {
void DrawDamageNumber(int damage, float x, float y, int timer, int duration) {
	const int texture = ResourceManager::LoadTexture("./Resources/images/damage/DamageNumber.png");
	if (texture < 0 || damage < 0 || timer <= 0)
		return;
	int digits[10] = {};
	int count = 0;
	do {
		digits[count++] = damage % 10;
		damage /= 10;
	} while (damage > 0 && count < 10);
	const int age = duration - timer;
	const float scale = age < 8 ? 1.5f + 0.5f * (1.0f - static_cast<float>(age) / 8.0f) : 1.5f;
	const int size = static_cast<int>(32.0f * scale);
	const int step = static_cast<int>(16.0f * scale);
	const int width = size + (count - 1) * step;
	const int left = static_cast<int>(fmaxf(0.0f, fminf(x - width * 0.5f, static_cast<float>(kWidth - width))));
	const int top = static_cast<int>(fmaxf(0.0f, fminf(y, static_cast<float>(kHeight - size))));
	const unsigned int alpha = static_cast<unsigned int>(timer < 12 ? timer * 255 / 12 : 255);
	Novice::SetBlendMode(kBlendModeNormal);
	for (int i = 0; i < count; ++i) {
		const int dx = left + i * step;
		const int src = digits[count - 1 - i] * 32;
		Novice::DrawQuad(dx, top, dx + size, top, dx, top + size, dx + size, top + size, src, 0, 32, 32, texture, 0xFFFFFF00u | alpha);
	}
}
} // namespace

namespace BossA {

// 鬼ボス専用パラメータ（友達のチュートリアル設定は変更しない）
// 鬼専用倍率。プレイヤー共通のkCharacterScaleとは独立させる。
constexpr float kOniScale = 1.5f;
constexpr float kOniWidth = 136.0f * kOniScale;
constexpr float kOniHeight = 180.0f * kOniScale;
constexpr float kClubLength = 150.0f * kOniScale; // 全状態で共通の金棒の長さ（中心線）
constexpr int kOniMaxHp = 21000;
constexpr int kPlayerMaxHp = 6;
constexpr int kPlayerInvincibleFrames = 70;
constexpr int kSmashWindup = 72;
constexpr int kSmashActive = 12;
constexpr int kSmashRecovery = 72;
constexpr int kSweepWindup = 60;
constexpr int kSweepActive = 16;
constexpr int kSweepRecovery = 66;
constexpr int kChargeWindup = 84;
constexpr int kChargeActive = 46;
constexpr int kChargeRecovery = 90;
constexpr float kOniWalkSpeed = 5.2f;
constexpr float kOniChargeSpeed = 13.5f;
// 突進の攻撃判定は従来の身体判定の前方1/3だけ（後ろ・中央は攻撃判定なし）。
constexpr float kChargeBodyInset = 10.0f * kOniScale;
constexpr float kChargeHitWidth = (kOniWidth - kChargeBodyInset * 2.0f) / 3.0f;
constexpr int kClashFrames = 90;
constexpr int kClashRequiredClicks = 8;
constexpr int kClashFirstFrameDuration = 8;
constexpr int kClashClickShakeFrames = 7;
constexpr float kClashClickShakePower = 12.0f;
// 2コマ目の金棒とプレイヤーの斬撃画像を基準とする距離。
constexpr float kClashSpriteDistance = 250.0f;
constexpr int kClashPlayerDrawLift = 12;
constexpr float kClashSwordContactX = 113.0f;
constexpr float kClashSwordContactY = 108.0f;
constexpr float kClashFallSpeed = 22.0f; // 鍔迫り合い中の強制下降速度
constexpr int kDownFrames = 150;
constexpr int kRoarFrames = 150;

// ジャンプ振り下ろし：60FPS想定。2形態目は3連続で徐々に強化。
constexpr int kJumpWindup = 48;
constexpr int kJumpRepeatWindup = 30;
constexpr int kJumpAirFrames = 50;
constexpr int kJumpRecovery = 72;
constexpr float kJumpHeight = 245.0f;
constexpr float kShockwaveSpeeds[3] = {28.0f, 33.0f, 38.0f};
constexpr float kShockwaveWidths[3] = {42.0f, 48.0f, 62.0f};
constexpr float kShockwaveHeights[3] = {40.0f, 50.0f, 60.0f};
constexpr int kJumpShakeFrames[3] = {12, 16, 24};
constexpr float kJumpShakePowers[3] = {15.0f, 19.0f, 29.0f};

constexpr int kSwordDamage = 140;
constexpr int kDownDamage = 350;
constexpr int kClashWinDamage = 5; // 従来の鍔迫り合い勝利ダメージ
constexpr int kDamagePopupFrames = 60;
constexpr int kChargeTurnFrames = 30;
constexpr int kEnragedChargeActive = 60;
constexpr float kEnragedChargeSpeed = 14.0f;
constexpr float kEnragedWalkSpeed = 4.2f;

struct OniAttackBox {
	float x, y, width, height;
};

OniAttackBox GetOniAttackBox(const Boss& boss);
OniAttackBox GetOniTelegraphBox(const Boss& boss);
void StartClash(GameState& state);

struct ClubPose {
	float x, y, tipX, tipY;
};
ClubPose GetClubPose(const Boss& boss);

namespace {

float Clamp(float value, float minimum, float maximum) {
	if (value < minimum)
		return minimum;
	if (value > maximum)
		return maximum;
	return value;
}

int GetBaseWindup(OniAttack attack) {
	switch (attack) {
	case OniAttack::Smash:
		return kSmashWindup;
	case OniAttack::Sweep:
		return kSweepWindup;
	case OniAttack::Charge:
		return kChargeWindup;
	case OniAttack::JumpSlam:
		return kJumpWindup;
	}
	return kSmashWindup;
}

int GetBaseActive(OniAttack attack) {
	switch (attack) {
	case OniAttack::Smash:
		return kSmashActive;
	case OniAttack::Sweep:
		return kSweepActive;
	case OniAttack::Charge:
		return kChargeActive;
	case OniAttack::JumpSlam:
		return kJumpAirFrames;
	}
	return kSmashActive;
}

int GetBaseRecovery(OniAttack attack) {
	switch (attack) {
	case OniAttack::Smash:
		return kSmashRecovery;
	case OniAttack::Sweep:
		return kSweepRecovery;
	case OniAttack::Charge:
		return kChargeRecovery;
	case OniAttack::JumpSlam:
		return kJumpRecovery;
	}
	return kSmashRecovery;
}

int GetWindup(const Boss& boss) {
	if (boss.attack == OniAttack::JumpSlam)
		return boss.isEnraged && boss.jumpCount > 1 ? kJumpRepeatWindup : kJumpWindup;
	if (boss.isEnraged && boss.attack == OniAttack::Charge && boss.chargeCount > 1)
		return kChargeTurnFrames;
	return GetBaseWindup(boss.attack) * (boss.isEnraged ? 75 : 100) / 100;
}
int GetActive(const Boss& boss) { return boss.isEnraged && boss.attack == OniAttack::Charge ? kEnragedChargeActive : GetBaseActive(boss.attack); }
int GetRecovery(const Boss& boss) {
	if (boss.attack == OniAttack::JumpSlam)
		return kJumpRecovery;
	if (!boss.isEnraged)
		return GetBaseRecovery(boss.attack);
	switch (boss.attack) {
	case OniAttack::Smash:
		return 54;
	case OniAttack::Sweep:
		return 50;
	default:
		return 72;
	}
}
float GetChargeSpeed(const Boss& boss) { return boss.isEnraged ? kEnragedChargeSpeed : kOniChargeSpeed; }

// 次の突進の予兆に入る際に、プレイヤーの現在位置を見て向きを決める。
void FaceChargeTarget(Boss& boss, const Player& player) {
	const float dx = player.x + kPlayerHalfWidth - (boss.x + kOniWidth * 0.5f);
	if (dx < 0.0f)
		boss.direction = -1;
	else if (dx > 0.0f)
		boss.direction = 1;
	// 中心が完全に一致する場合は直前の向きを維持する。
}

// 線分と矩形の最短距離を利用した金棒のカプセル判定。
float PointBoxDistSq(float x, float y, const OniAttackBox& b) {
	const float dx = x - Clamp(x, b.x, b.x + b.width);
	const float dy = y - Clamp(y, b.y, b.y + b.height);
	return dx * dx + dy * dy;
}
float PointSegmentDistSq(float x, float y, const ClubPose& c) {
	const float dx = c.tipX - c.x, dy = c.tipY - c.y;
	const float lenSq = dx * dx + dy * dy;
	const float t = lenSq > 0.0f ? Clamp(((x - c.x) * dx + (y - c.y) * dy) / lenSq, 0.0f, 1.0f) : 0.0f;
	const float ex = x - (c.x + dx * t), ey = y - (c.y + dy * t);
	return ex * ex + ey * ey;
}
bool ClipAxis(float origin, float delta, float lo, float hi, float& enter, float& exit) {
	if (fabsf(delta) < 0.0001f)
		return origin >= lo && origin <= hi;
	float a = (lo - origin) / delta, b = (hi - origin) / delta;
	if (a > b) {
		float tmp = a;
		a = b;
		b = tmp;
	}
	if (a > enter)
		enter = a;
	if (b < exit)
		exit = b;
	return enter <= exit;
}
bool ClubHitsBox(const ClubPose& c, const OniAttackBox& b, float radius) {
	float enter = 0.0f, exit = 1.0f;
	if (ClipAxis(c.x, c.tipX - c.x, b.x, b.x + b.width, enter, exit) && ClipAxis(c.y, c.tipY - c.y, b.y, b.y + b.height, enter, exit))
		return true;
	const float r2 = radius * radius;
	if (PointBoxDistSq(c.x, c.y, b) <= r2 || PointBoxDistSq(c.tipX, c.tipY, b) <= r2)
		return true;
	for (int i = 0; i < 4; ++i) {
		if (PointSegmentDistSq(b.x + ((i & 1) ? b.width : 0.0f), b.y + ((i & 2) ? b.height : 0.0f), c) <= r2)
			return true;
	}
	return false;
}

constexpr float kClubRadius = 11.0f * kOniScale;
constexpr float kClashBackReach = 38.0f * kOniScale;
constexpr float kClashVerticalReach = 82.0f * kOniScale;

bool CanClashWithClub(const GameState& state, const ClubPose& club) {
	// 通常ダメージの命中済みフラグとは独立。密着時に先に本体を斬っても成立。
	if (!state.normalSwordActive || state.swordSwingTimer <= 0)
		return false;
	const float cx = state.player.x + kPlayerHalfWidth, cy = state.player.y + kPlayerHalfHeight;
	// 鬼の背後では成立させない。正面の密着時は補助判定を維持する。
	const float bossCenter = state.boss.x + kOniWidth * 0.5f;
	if ((cx - bossCenter) * state.boss.direction <= 0.0f)
		return false;
	// 双方が向き合っているときだけ成立。
	if (state.player.direction != -state.boss.direction)
		return false;
	// 鍔迫り合い専用の補助範囲。通常の剣ダメージ判定とは独立。
	const float forward = 112.0f * kCharacterScale;
	const float left = state.player.direction == 1 ? cx - kClashBackReach : cx - forward;
	const OniAttackBox reach = {left, cy - kClashVerticalReach, forward + kClashBackReach, kClashVerticalReach * 2.0f};
	return ClubHitsBox(club, reach, kClubRadius);
}

// 鍔迫り合い時の左右対称の固定配置。画面端では鬼も必要分だけ移動。
void AlignClash(GameState& state) {
	Boss& boss = state.boss;
	const int d = boss.direction;
	// 着地時は画像の金棒に剣先が接触する距離にする。
	// 空中では金棒の斜め上方向に合わせ、少しずつ近づける。
	const float airHeight = fmaxf(0.0f, kGroundY - kPlayerHeight - state.player.y);
	const float offset = kClashSpriteDistance + airHeight * 0.68f;
	const float minCenter = d == 1 ? kOniWidth * 0.5f : offset + kPlayerHalfWidth;
	const float maxCenter = d == 1 ? kWidth - offset - kPlayerHalfWidth : kWidth - kOniWidth * 0.5f;
	const float center = Clamp(boss.x + kOniWidth * 0.5f, minCenter, maxCenter);
	boss.x = center - kOniWidth * 0.5f;
	state.player.direction = -d;
	state.player.x = center + d * offset - kPlayerHalfWidth;

	// 金棒の手元から80%、剣の手元から60/72の位置の交点を求める。
	// 両武器の長さは維持し、空中から着地する間も接触点を追従。
	const float dy = state.player.y + kPlayerHalfHeight - (boss.y + 105.0f * kOniScale);
	const float dx = fmaxf(1.0f, offset - 36.0f * kOniScale - kSwordHandOffset);
	const float distance = sqrtf(dx * dx + dy * dy);
	const float clubReach = kClubLength * 0.8f;
	const float swordReach = kSwordLength * (60.0f / 72.0f);
	const float a = (clubReach * clubReach - swordReach * swordReach + distance * distance) / (2.0f * distance);
	const float h = sqrtf(Clamp(clubReach * clubReach - a * a, 0.0f, clubReach * clubReach));
	const float contactX = (a * dx + h * dy) / distance;
	const float contactY = (a * dy - h * dx) / distance;
	boss.clashClubAngle = atan2f(contactY, contactX);
}

void AddDamagePopup(Boss& boss, int damage, float x, float y) {
	if (damage <= 0)
		return;
	OniDamagePopup& popup = boss.damagePopups[boss.damagePopupIndex];
	popup = {x, y - 24.0f, damage, kDamagePopupFrames};
	boss.damagePopupIndex = (boss.damagePopupIndex + 1) % 32;
}

void UpdateDamagePopups(Boss& boss) {
	for (auto& popup : boss.damagePopups) {
		if (popup.timer > 0) {
			--popup.timer;
			popup.y -= 0.8f;
		}
	}
}

// 形態移行を最優先。HP半分で止め、演出中の操作・攻撃を無効化。
void ApplyOniDamage(GameState& state, int damage, float hitX, float hitY) {
	Boss& boss = state.boss;
	if (boss.state == OniState::Roar || boss.state == OniState::Dead)
		return;
	const int oldHp = boss.hp;
	boss.hp -= damage;
	if (!boss.isEnraged && boss.hp <= kOniMaxHp / 2) {
		boss.hp = kOniMaxHp / 2;
		boss.isEnraged = true;
		boss.state = OniState::Roar;
		boss.stateTimer = kRoarFrames;
		boss.clashClicks = 0;
		boss.chargeCount = 0;
		boss.jumpCount = 0;
		boss.y = kGroundY - kOniHeight;
		for (auto& wave : boss.shockwaves)
			wave = {};
		boss.hasHit = true;
		boss.roarStartX = state.player.x;
		boss.roarStartY = state.player.y;
		boss.roarTargetX = state.player.x + kPlayerHalfWidth < boss.x + kOniWidth * 0.5f ? 0.0f : kWidth - kPlayerWidth;

		// 鬼が端にいる場合も、再開時にプレイヤーと重ならないようにする。
		if (fabsf(boss.roarTargetX + kPlayerHalfWidth - (boss.x + kOniWidth * 0.5f)) < 220.0f * kOniScale)
			boss.roarTargetX = boss.roarTargetX == 0.0f ? kWidth - kPlayerWidth : 0.0f;
		CancelPlayerActions(state);
		state.counterArmed = state.justWindow = false;
		state.counterWindowTimer = state.counterCooldown = 0;
		state.hitStopTimer = state.slowTimer = 0;
		state.gameFrameAccumulator = 0.0f;
	} else if (boss.hp <= 0) {
		boss.hp = 0;
		boss.state = OniState::Dead;
		for (auto& wave : boss.shockwaves)
			wave = {};
	}
	AddDamagePopup(boss, oldHp - boss.hp, hitX, hitY);
}

void UpdateRoar(GameState& state) {
	Boss& boss = state.boss;
	const int elapsed = kRoarFrames - boss.stateTimer;
	if (elapsed >= 18) {
		const float t = Clamp((elapsed - 18) / 24.0f, 0.0f, 1.0f);
		const float eased = 1.0f - (1.0f - t) * (1.0f - t);
		state.player.x = boss.roarStartX + (boss.roarTargetX - boss.roarStartX) * eased;
		state.player.y = Clamp(boss.roarStartY + (kGroundY - kPlayerHeight - boss.roarStartY) * t - 65.0f * sinf(t * 3.14159265f), 0.0f, kGroundY - kPlayerHeight);
		state.player.velocityY = 0.0f;
		state.player.onGround = t >= 1.0f;
		if (state.player.onGround)
			state.player.jumpCount = 0;
	}
	if (elapsed == 42) {
		state.shakeTimer = state.shakeTotalFrames = 78;
		state.shakeMaxPower = 16.0f;
	}
	if (--boss.stateTimer <= 0) {
		boss.state = OniState::Idle;
		boss.stateTimer = 30;
		state.player.invincibleTimer = 30;
		state.counterCooldown = 0;
	}
}

void StartOniAttack(Boss& boss, const Player& player) {
	const float bossCenter = boss.x + kOniWidth * 0.5f;
	const float playerCenter = player.x + kPlayerHalfWidth;
	boss.direction = playerCenter < bossCenter ? -1 : 1;

	// 4種類を順番に出す。ランダムより初見で覚えやすい。
	switch (boss.attackCount % 4) {
	case 0:
		boss.attack = OniAttack::Smash;
		break;
	case 1:
		boss.attack = OniAttack::Sweep;
		break;
	case 2:
		boss.attack = OniAttack::Charge;
		break;
	default:
		boss.attack = OniAttack::JumpSlam;
		break;
	}
	++boss.attackCount;
	boss.state = OniState::Telegraph;
	boss.chargeCount = 1;
	boss.jumpCount = boss.attack == OniAttack::JumpSlam ? 1 : 0;
	boss.stateTimer = GetWindup(boss);
	boss.hasHit = false;
}

void HitPlayer(GameState& state) {
	if (state.dashTimer > 0 || !DamagePlayer(state.player, 1, kPlayerInvincibleFrames)) {
		return;
	}
	state.shakeTimer = 14;
	state.shakeTotalFrames = 14;
	state.shakeMaxPower = 13.0f;
	// 吹き飛ばし後も画面外へ出ない。
	state.player.x += state.boss.direction * 48.0f;
	state.player.x = Clamp(state.player.x, 0.0f, kWidth - kPlayerWidth);
}

// 金棒の接地点を中心に左右へ広がる。各着地につき最大1回被弾。
void SpawnShockwave(GameState& state) {
	Boss& boss = state.boss;
	const int stage = boss.jumpCount >= 1 && boss.jumpCount <= 3 ? boss.jumpCount - 1 : 0;
	const ClubPose club = GetClubPose(boss);
	OniShockwave& wave = boss.shockwaves[stage];
	wave = {};
	wave.active = true;
	wave.x = Clamp(club.tipX, 0.0f, (float)kWidth);
	wave.speed = kShockwaveSpeeds[stage];
	wave.width = kShockwaveWidths[stage];
	wave.height = kShockwaveHeights[stage];
	wave.stage = stage;
	state.shakeTimer = state.shakeTotalFrames = kJumpShakeFrames[stage];
	state.shakeMaxPower = kJumpShakePowers[stage];
}

bool HasActiveShockwaves(const Boss& boss) {
	for (const auto& wave : boss.shockwaves) {
		if (wave.active)
			return true;
	}
	return false;
}

void UpdateShockwaves(GameState& state) {
	for (auto& wave : state.boss.shockwaves) {
		if (!wave.active)
			continue;
		const float previous = wave.distance;
		wave.distance += wave.speed;
		const float half = wave.width * 0.5f;
		const float top = kGroundY - wave.height;
		// 前フレームから現在までの通過範囲を判定し、高速でもすり抜けない。
		const float span = wave.distance - previous + wave.width;
		const Player& p = state.player;
		if (!wave.hasHit && (IsHit(wave.x - wave.distance - half, top, span, wave.height, p.x, p.y, kPlayerWidth, kPlayerHeight) ||
		                     IsHit(wave.x + previous - half, top, span, wave.height, p.x, p.y, kPlayerWidth, kPlayerHeight))) {
			wave.hasHit = true;
			HitPlayer(state); // 従来のダッシュ回避・被弾無敵を維持
		}
		if (wave.x - wave.distance + half < 0.0f && wave.x + wave.distance - half > kWidth)
			wave.active = false;
	}
}

void TryOniAttackHit(GameState& state) {
	Boss& boss = state.boss;
	if (boss.hasHit || boss.state != OniState::Attack || boss.attack == OniAttack::JumpSlam) {
		return;
	}
	const OniAttackBox playerBox = {state.player.x, state.player.y, kPlayerWidth, kPlayerHeight};
	if (boss.attack == OniAttack::Charge) {
		// 突進は鍔迫り合い不可。剣を振っても止められない。
		const OniAttackBox area = GetOniAttackBox(boss);
		if (!IsHit(area.x, area.y, area.width, area.height, playerBox.x, playerBox.y, playerBox.width, playerBox.height))
			return;
	} else {
		const ClubPose club = GetClubPose(boss);
		// 金棒との鍔迫り合いを、プレイヤーの被弾より先に判定。
		if (CanClashWithClub(state, club)) {
			StartClash(state);
			return;
		}
		if (!ClubHitsBox(club, playerBox, kClubRadius))
			return;
	}

	// ダッシュ中は回避成功。判定は1回だけにする。
	boss.hasHit = true;
	HitPlayer(state);
}

} // namespace

void ResetOniBattle(Player& player, Boss& boss, Bullet bullets[]) {
	ResetPlayer(player, 260.0f, kPlayerMaxHp);
	boss = {};
	boss.x = 1120.0f;
	boss.y = kGroundY - kOniHeight;
	boss.direction = -1;
	boss.hp = kOniMaxHp;
	boss.state = OniState::Idle;
	boss.stateTimer = 30;

	// 旧BossAの弾を完全に消す。鬼は飛び道具を撃たない。
	for (int i = 0; i < kMaxBullets; ++i) {
		bullets[i] = {};
	}
}

// 描画と攻撃判定で共有する金棒の始点・終点（ワールド座標）。
ClubPose GetClubPose(const Boss& boss) {
	const int d = boss.direction;
	float y = boss.y;
	if (boss.attack == OniAttack::Charge && (boss.state == OniState::Telegraph || boss.state == OniState::Attack))
		y += 12.0f * kOniScale;
	if (boss.state == OniState::Down)
		y += 38.0f * kOniScale;
	const float x = boss.x + kOniWidth * 0.5f + d * 36.0f * kOniScale;
	const float handY = y + (boss.attack == OniAttack::Sweep && boss.state != OniState::Clash ? 125.0f : 105.0f) * kOniScale;
	const bool active = boss.state == OniState::Attack || boss.state == OniState::Clash;
	// 先端の半径も考慮し、長さを変えず角度だけで地面に接触させる。
	const float groundAngle = asinf(Clamp((kGroundY - kClubRadius - handY) / kClubLength, -1.0f, 1.0f));
	const float idleAngle = Clamp(0.25f, -1.57f, groundAngle);
	float angle = idleAngle;
	if (boss.attack == OniAttack::JumpSlam) {
		// 空中では頭上に構え、着地直前に接地角まで振り下ろす。
		const float raised = -1.45f;
		if (boss.state == OniState::Telegraph) {
			const float t = Clamp((GetWindup(boss) - boss.stateTimer) / 12.0f, 0.0f, 1.0f);
			angle = (boss.jumpCount > 1 ? groundAngle : idleAngle) * (1.0f - t) + raised * t;
		} else if (boss.state == OniState::Attack) {
			const float progress = 1.0f - boss.stateTimer / (float)kJumpAirFrames;
			const float t = Clamp((progress - 0.72f) / 0.28f, 0.0f, 1.0f);
			angle = raised + (groundAngle - raised) * t * t;
		} else if (boss.state == OniState::Recovery) {
			const float t = Clamp((kJumpRecovery - boss.stateTimer - 12.0f) / 18.0f, 0.0f, 1.0f);
			angle = groundAngle + (idleAngle - groundAngle) * t;
		}
	} else if (boss.attack != OniAttack::Charge) {
		const float startAngle = boss.attack == OniAttack::Smash ? -1.45f : -0.65f;
		const float endAngle = boss.attack == OniAttack::Smash ? groundAngle : Clamp(0.30f, -1.57f, groundAngle);
		if (active || boss.state == OniState::Telegraph) {
			const int timer = boss.state == OniState::Clash ? boss.clashClubTimer : boss.stateTimer;
			const float progress = active ? Clamp((GetActive(boss) - timer) / (float)(GetActive(boss) - 1), 0.0f, 1.0f) : 0.0f;
			// 振り下ろしは加速しながら地面へ、最後の数フレームは接地。
			const float t = boss.attack == OniAttack::Smash ? Clamp(progress / 0.82f, 0.0f, 1.0f) : progress;
			angle = startAngle + (endAngle - startAngle) * (boss.attack == OniAttack::Smash ? t * t : t);
		} else if (boss.state == OniState::Recovery) {
			const float elapsed = (float)(GetRecovery(boss) - boss.stateTimer);
			const float t = Clamp((elapsed - 10.0f) / 18.0f, 0.0f, 1.0f);
			angle = endAngle + (idleAngle - endAngle) * t;
		}
	} else if (active || boss.state == OniState::Telegraph) {
		angle = 2.8883f;
	}
	if (boss.state == OniState::Clash)
		angle = boss.clashClubAngle;
	// 待機・ダウン・突進も含め、金棒の外周を地面より上に保つ。
	if (sinf(angle) > sinf(groundAngle)) {
		angle = cosf(angle) >= 0.0f ? groundAngle : 3.14159265f - groundAngle;
	}
	return {x, handY, x + d * cosf(angle) * kClubLength, handY + sinf(angle) * kClubLength};
}

OniAttackBox GetOniAttackBox(const Boss& boss) {
	const float front = boss.direction == 1 ? boss.x + kOniWidth - 25.0f * kOniScale : boss.x + 25.0f * kOniScale;
	if (boss.attack == OniAttack::Smash) {
		return {boss.direction == 1 ? front : front - 148.0f * kOniScale, kGroundY - 115.0f * kOniScale, 148.0f * kOniScale, 115.0f * kOniScale};
	}
	if (boss.attack == OniAttack::Sweep) {
		return {boss.direction == 1 ? front : front - 235.0f * kOniScale, kGroundY - 100.0f * kOniScale, 235.0f * kOniScale, 96.0f * kOniScale};
	}
	// 突進中は進行方向側の前面だけが攻撃判定。
	const float x = boss.direction == 1 ? boss.x + kOniWidth - kChargeBodyInset - kChargeHitWidth : boss.x + kChargeBodyInset;
	return {x, boss.y + 24.0f * kOniScale, kChargeHitWidth, kOniHeight - 24.0f * kOniScale};
}

OniAttackBox GetOniTelegraphBox(const Boss& boss) {
	if (boss.attack != OniAttack::Charge) {
		// 金棒が通る範囲の概略。実際の判定は金棒だけ。
		const float x = boss.x + kOniWidth * 0.5f + boss.direction * 36.0f * kOniScale;
		const float handY = boss.y + (boss.attack == OniAttack::Sweep ? 125.0f : 105.0f) * kOniScale;
		const float reach = kClubLength;
		const float top = handY - (boss.attack == OniAttack::Sweep ? 125.0f : 160.0f) * kOniScale;
		return {boss.direction == 1 ? x - kClubRadius : x - reach - kClubRadius, top, reach + kClubRadius * 2.0f, kGroundY - top};
	}
	// 前面の攻撃判定が通過する範囲だけを予告する。
	const OniAttackBox front = GetOniAttackBox(boss);
	const float endX = Clamp(boss.x + boss.direction * GetChargeSpeed(boss) * GetActive(boss), 0.0f, kWidth - kOniWidth);
	const float dx = endX - boss.x;
	return {front.x + fminf(0.0f, dx), front.y, front.width + fabsf(dx), front.height};
}

// 攻撃がぶつかったら、攻撃と移動を止めて連打フェーズへ。
void StartClash(GameState& state) {
	Boss& boss = state.boss;
	boss.clashClubTimer = boss.stateTimer;
	boss.state = OniState::Clash;
	boss.stateTimer = kClashFrames;
	boss.clashClicks = 0;
	boss.hasHit = true;
	// 武器が届く高さに収め、残りは従来通り地面へ押し下げる。
	state.player.y = Clamp(state.player.y, kGroundY - 145.0f * kOniScale, kGroundY - kPlayerHeight);
	AlignClash(state);
	state.swordHitBoss = true;
	CancelPlayerActions(state);
	state.player.velocityY = 0.0f;
	state.shakeTimer = state.shakeTotalFrames = 12;
	state.shakeMaxPower = 10.0f;
}

void UpdateClash(GameState& state, bool pressed) {
	Boss& boss = state.boss;
	// 空中で成立した場合も停止させず、地面まで押し下げる。
	const float floorY = kGroundY - kPlayerHeight;
	state.player.y = Clamp(state.player.y + kClashFallSpeed, 0.0f, floorY);
	state.player.onGround = state.player.y >= floorY;
	if (state.player.onGround)
		state.player.jumpCount = 0;
	state.player.velocityY = state.player.onGround ? 0.0f : kClashFallSpeed;
	AlignClash(state);
	if (pressed) {
		if (boss.clashClicks < kClashRequiredClicks)
			++boss.clashClicks;
		// 押しっぱなしではなく、新しい入力のたびに短く強く振動。
		state.shakeTimer = state.shakeTotalFrames = kClashClickShakeFrames;
		state.shakeMaxPower = kClashClickShakePower;
	}
	if (boss.clashClicks >= kClashRequiredClicks && state.player.onGround) {
		PlayPlayerSE(PlayerSE::Clash);
		boss.state = OniState::Down;
		boss.stateTimer = kDownFrames;
		boss.chargeCount = 0;
		boss.clashClicks = 0;
		state.bossFlash = 18;
		state.shakeTimer = state.shakeTotalFrames = 16;
		state.shakeMaxPower = 18.0f;
		ApplyOniDamage(state, kClashWinDamage, boss.x + kOniWidth * 0.5f, boss.y + 100.0f * kOniScale);
	} else if (boss.clashClicks < kClashRequiredClicks && --boss.stateTimer <= 0) {
		boss.clashClicks = 0;
		boss.chargeCount = 0;
		boss.state = OniState::Recovery;
		boss.stateTimer = GetRecovery(boss);
		HitPlayer(state);
	}
}

void UpdateBoss(GameState& state) {
	Boss& boss = state.boss;
	if (boss.hp <= 0) {
		boss.state = OniState::Dead;
		return;
	}

	const float bossCenter = boss.x + kOniWidth * 0.5f;
	const float playerCenter = state.player.x + kPlayerHalfWidth;
	const float distance = fabsf(playerCenter - bossCenter);

	switch (boss.state) {
	case OniState::Idle:
		if (boss.stateTimer > 0) {
			--boss.stateTimer;
		} else if (distance > 177.0f * kOniScale && boss.attackCount % 4 != 3) {
			boss.state = OniState::Move;
		} else {
			StartOniAttack(boss, state.player);
		}
		break;

	case OniState::Move:
		boss.direction = playerCenter < bossCenter ? -1 : 1;
		if (distance > 177.0f * kOniScale && boss.attackCount % 4 != 3) {
			boss.x += boss.direction * (boss.isEnraged ? kEnragedWalkSpeed : kOniWalkSpeed);
			boss.x = Clamp(boss.x, 0.0f, kWidth - kOniWidth);
		} else {
			StartOniAttack(boss, state.player);
		}
		break;

	case OniState::Telegraph:
		// 予兆に入った時点の方向を固定し、予兆中も突進中も向き直らない。
		// 連続突進では次の予兆に入る際にだけ方向を決め直す。
		--boss.stateTimer;
		if (boss.stateTimer <= 0) {
			boss.state = OniState::Attack;
			boss.stateTimer = GetActive(boss);
			TryOniAttackHit(state);
		}
		break;

	case OniState::Attack:
		--boss.stateTimer;
		if (boss.attack == OniAttack::JumpSlam) {
			const float t = Clamp(1.0f - boss.stateTimer / (float)kJumpAirFrames, 0.0f, 1.0f);
			boss.y = kGroundY - kOniHeight - 4.0f * kJumpHeight * t * (1.0f - t);
			if (boss.stateTimer <= 0) {
				boss.y = kGroundY - kOniHeight;
				SpawnShockwave(state);
				if (boss.isEnraged && boss.jumpCount < 3) {
					++boss.jumpCount;
					boss.state = OniState::Telegraph;
					boss.stateTimer = GetWindup(boss);
				} else {
					boss.state = OniState::Recovery;
					boss.stateTimer = GetRecovery(boss);
				}
			}
			break;
		}
		if (boss.attack == OniAttack::Charge) {
			boss.x += boss.direction * GetChargeSpeed(boss);
			boss.x = Clamp(boss.x, 0.0f, kWidth - kOniWidth);
		}
		TryOniAttackHit(state);
		if (boss.state != OniState::Attack)
			break; // カウンターで中断
		// 画面端から内側へ向かう突進は、端にいることだけでは終了させない。
		if (boss.stateTimer <= 0 || (boss.attack == OniAttack::Charge && boss.isEnraged && ((boss.direction == -1 && boss.x <= 0.0f) || (boss.direction == 1 && boss.x >= kWidth - kOniWidth)))) {
			if (boss.isEnraged && boss.attack == OniAttack::Charge && boss.chargeCount < 3) {
				++boss.chargeCount;
				// 次の予兆に入る瞬間だけプレイヤーを狙い、以降は方向を固定。
				FaceChargeTarget(boss, state.player);
				boss.state = OniState::Telegraph;
				boss.stateTimer = GetWindup(boss);
				boss.hasHit = false;
			} else {
				boss.state = OniState::Recovery;
				boss.stateTimer = GetRecovery(boss);
			}
		}
		break;

	case OniState::Recovery:
		if (boss.stateTimer > 0)
			--boss.stateTimer;
		// 波が画面端まで届いてから次の攻撃に移る。
		if (boss.stateTimer <= 0 && !HasActiveShockwaves(boss)) {
			boss.state = OniState::Idle;
			boss.stateTimer = 16; // 攻撃間の小さな間
		}
		break;

	case OniState::Down:
		if (--boss.stateTimer <= 0) {
			boss.clashClicks = 0;
			boss.state = OniState::Idle;
			boss.stateTimer = 16;
		}
		break;
	case OniState::Clash:
	case OniState::Roar:
		break;
	case OniState::Dead:
		break;
	}
}

void Reset(GameState& state) {
	state = {};
	ResetOniBattle(state.player, state.boss, state.bullets);
	state.shakeTotalFrames = kCounterShakeFrames;
	state.shakeMaxPower = kCounterShakePower;
}

// 鬼への命中後の処理。剣の攻撃範囲と有効時間はplayer.cppで共通管理。
void CheckSwordHitBoss(GameState& state) {
	if (state.boss.state == OniState::Clash)
		return;
	float hitX = 0.0f, hitY = 0.0f;
	if (!IsSwordHitTarget(state, state.boss.x, state.boss.y, kOniWidth, kOniHeight, &hitX, &hitY)) {
		return;
	}
	state.swordHitBoss = true;
	if (state.boss.state == OniState::Roar || state.boss.state == OniState::Dead)
		return;
	// 実際に命中したコマ別判定の重なり位置にダメージを表示する。
	ApplyOniDamage(state, state.boss.state == OniState::Down ? kDownDamage : kSwordDamage, hitX, hitY);
	PlayPlayerSE(PlayerSE::Hit);
	state.swordHitFlashTimer = 12;
	state.bossFlash = 12;
}

// BossA更新：攻撃入力／カウンター／AI／勝敗判定。
void Update(GameState& state, Scene& currentScene, const char keys[], const char preKeys[], bool leftMousePressed, bool rightMousePressed) {
	if (keys[DIK_F1] && !preKeys[DIK_F1])
		state.showOniAttackHitboxes = !state.showOniAttackHitboxes;
	UpdateEffectTimers(state);
	UpdateDamagePopups(state.boss);
	if (state.boss.state == OniState::Roar) {
		UpdateRoar(state);
		return;
	}

	const PlayerInput input = ReadPlayerInput(keys, preKeys, leftMousePressed, rightMousePressed, PlayerAttackMode::Normal); // 鬼戦ではガード廃止
	if (state.boss.state == OniState::Clash) {
		UpdateClash(state, input.attackPressed);
		if (state.boss.hp <= 0)
			currentScene = SCENE_CLEAR;
		else if (state.player.hp <= 0)
			currentScene = SCENE_GAMEOVER;
		return;
	}

	QueuePlayerInput(state, input, PlayerAttackMode::Normal);

	float gameSpeed = 1.0f;
	if (state.hitStopTimer > 0) {
		gameSpeed = 0.0f;
		--state.hitStopTimer;
	} else if (state.slowTimer > 0) {
		gameSpeed = kCounterSlowScale;
		--state.slowTimer;
	}

	state.gameFrameAccumulator += gameSpeed;
	if (state.gameFrameAccumulator >= 1.0f) {
		state.gameFrameAccumulator -= 1.0f;
		// 剣の攻撃判定は共通、命中後の処理はBossAに分離。
		UpdatePlayer(state, input);

		// 被弾後の無敵時間を、ゲームが進むたびに1フレームずつ減らす。
		// 以前は増えるだけで減らず、一度被弾すると永久に無敵になっていた。
		if (state.player.invincibleTimer > 0) {
			--state.player.invincibleTimer;
		}

		// 鍔迫り合いを通常の命中より優先する。
		const OniState previousOniState = state.boss.state;
		UpdateBoss(state);
		UpdateShockwaves(state);
		if (state.boss.state != OniState::Roar && state.boss.state != OniState::Clash)
			BossA::CheckSwordHitBoss(state);

		// ヒットストップ中はアニメーションも停止。状態遷移時は先頭コマへ。
		if (state.boss.state != previousOniState) {
			state.boss.oniAnimTimer = 0;
		} else {
			state.boss.oniAnimTimer = (state.boss.oniAnimTimer + 1) % 480;
		}
	}

	if (state.boss.hp <= 0) {
		currentScene = SCENE_CLEAR;
	} else if (state.player.hp <= 0) {
		currentScene = SCENE_GAMEOVER;
	}
}

// BossA描画：予兆、鬼、プレイヤー、HUD。
static void DrawOniWarning(const Boss& boss, int sx, int sy) {
	if (boss.state != OniState::Telegraph && boss.state != OniState::Attack) {
		return;
	}

	const bool preparing = boss.state == OniState::Telegraph;
	if (boss.attack == OniAttack::JumpSlam) {
		// 地面だけを予告。着地前にジャンプすることを知らせる。
		const int stage = boss.jumpCount >= 1 && boss.jumpCount <= 3 ? boss.jumpCount - 1 : 0;
		const int height = (int)kShockwaveHeights[stage];
		Novice::DrawBox(sx, (int)kGroundY - height + sy, kWidth, height, 0.0f, 0xFFD34D30u, kFillModeSolid);
		Novice::DrawBox(sx, (int)kGroundY - height + sy, kWidth, height, 0.0f, 0xFFD34DFFu, kFillModeWireFrame);
		const int cx = (int)(boss.x + kOniWidth * 0.5f) + sx;
		const int y = (int)Clamp(boss.y - 80.0f + sy, 0.0f, kGroundY - 50.0f);
		const int total = preparing ? GetWindup(boss) : kJumpAirFrames;
		const int bar = (int)Clamp(boss.stateTimer * 150.0f / total, 0.0f, 150.0f);
		Novice::DrawBox(cx - 75, y + 23, 150, 10, 0.0f, 0x363A4DFFu, kFillModeSolid);
		Novice::DrawBox(cx - 75, y + 23, bar, 10, 0.0f, 0xFFD34DFFu, kFillModeSolid);
		return;
	}
	if (!preparing && boss.attack != OniAttack::Charge)
		return;
	const OniAttackBox area = preparing ? GetOniTelegraphBox(boss) : GetOniAttackBox(boss);

	unsigned int color = 0xFF8A48FFu; // 振り下ろし：橙
	const char* label = "OVERHEAD!";
	if (boss.attack == OniAttack::Sweep) {
		color = 0xE758E5FFu; // 薙ぎ払い：紫
		label = "SWEEP!";
	} else if (boss.attack == OniAttack::Charge) {
		color = 0xFF4B4BFFu; // 突進：赤
		label = "CHARGE! DODGE!";
	}

	const unsigned int alpha = preparing ? 48 : 105;
	Novice::DrawBox((int)area.x + sx, (int)area.y + sy, (int)area.width, (int)area.height, 0.0f, WithAlpha(color, alpha), kFillModeSolid);
	Novice::DrawBox((int)area.x + sx, (int)area.y + sy, (int)area.width, (int)area.height, 0.0f, color, kFillModeWireFrame);

	if (preparing) {
		int total = GetWindup(boss);
		int remainingBar = (boss.stateTimer * 150) / total;
		if (remainingBar < 0)
			remainingBar = 0;

		const int cx = (int)(boss.x + kOniWidth * 0.5f) + sx;
		const int y = (int)Clamp(boss.y - 80.0f + sy, 0.0f, kGroundY - 50.0f);
		Novice::DrawBox(cx - 75, y + 23, 150, 10, 0.0f, 0x363A4DFFu, kFillModeSolid);
		Novice::DrawBox(cx - 75, y + 23, remainingBar, 10, 0.0f, color, kFillModeSolid);
	}
}

static void DrawShockwaves(const Boss& boss, int sx, int sy) {
	for (const auto& wave : boss.shockwaves) {
		if (!wave.active)
			continue;
		const unsigned int color = wave.stage == 2 ? 0xFF6840FFu : (wave.stage == 1 ? 0xFFB94DFFu : 0xFFD34DFFu);
		for (int d = -1; d <= 1; d += 2) {
			const float center = wave.x + d * wave.distance;
			const float left = Clamp(center - wave.width * 0.5f, 0.0f, (float)kWidth);
			const float right = Clamp(center + wave.width * 0.5f, 0.0f, (float)kWidth);
			if (right <= left)
				continue;
			const int x = (int)left + sx;
			const int y = (int)(kGroundY - wave.height) + sy;
			const int w = (int)(right - left);
			const int h = (int)wave.height;
			Novice::DrawBox(x, y, w, h, 0.0f, WithAlpha(color, 115), kFillModeSolid);
			Novice::DrawBox(x, y, w, h, 0.0f, color, kFillModeWireFrame);
			Novice::DrawLine(x, y + h - 2, x + w / 2, y + 2, color);
			Novice::DrawLine(x + w / 2, y + 2, x + w, y + h - 2, color);
		}
	}
}

static void DrawOniPlaceholder(const Boss& boss, int sx, int sy, bool flashing) {
	int x = (int)boss.x + sx;
	int y = (int)boss.y + sy;
	const unsigned int bodyColor = flashing ? 0xFFFFFFFFu : (boss.isEnraged ? 0xC52C32FFu : 0xAF4A50FFu);
	const unsigned int faceColor = flashing ? 0xFFFFFFFFu : (boss.isEnraged ? 0xEF4136FFu : 0xD85A4FFFu);

	// 旧2倍描画の座標を鬼専用倍率で変換する。
	const auto size = [](float oldSize) { return (int)std::lround(oldSize * kOniScale / 2.0f); };
	const bool crouch = boss.attack == OniAttack::Charge && (boss.state == OniState::Telegraph || boss.state == OniState::Attack);
	if (crouch)
		y += size(24);
	if (boss.state == OniState::Down)
		y += size(76);

	// 脚・胴・頭を基本図形で描き、画像素材なしでも動作確認できる。
	Novice::DrawBox(x + size(58), y + size(240), size(64), (int)(boss.y + kOniHeight) + sy - (y + size(240)), 0.0f, 0x553E54FFu, kFillModeSolid);
	Novice::DrawBox(x + size(152), y + size(240), size(64), (int)(boss.y + kOniHeight) + sy - (y + size(240)), 0.0f, 0x553E54FFu, kFillModeSolid);
	Novice::DrawBox(x + size(44), y + size(116), size(184), size(172), 0.0f, bodyColor, kFillModeSolid);
	Novice::DrawEllipse(x + size(136), y + size(84), size(74), size(78), 0.0f, faceColor, kFillModeSolid);
	// 2本の角
	Novice::DrawLine(x + size(94), y + size(28), x + size(60), y - size(46), 0xF5E5BCFFu);
	Novice::DrawLine(x + size(176), y + size(28), x + size(212), y - size(46), 0xF5E5BCFFu);
	// 目
	Novice::DrawEllipse(x + size(110), y + size(78), size(12), size(10), 0.0f, 0xFFECB0FFu, kFillModeSolid);
	Novice::DrawEllipse(x + size(162), y + size(78), size(12), size(10), 0.0f, 0xFFECB0FFu, kFillModeSolid);

	// 当たり判定と同じ座標から金棒を描画する。
	const ClubPose club = GetClubPose(boss);
	const float dx = club.tipX - club.x, dy = club.tipY - club.y;
	const float length = sqrtf(dx * dx + dy * dy);
	const float nx = length > 0.0f ? -dy / length : 0.0f;
	const float ny = length > 0.0f ? dx / length : 0.0f;
	const int drawRadius = (int)std::lround(kClubRadius);
	for (int offset = -drawRadius + 1; offset < drawRadius; ++offset) {
		Novice::DrawLine((int)(club.x + nx * offset) + sx, (int)(club.y + ny * offset) + sy, (int)(club.tipX + nx * offset) + sx, (int)(club.tipY + ny * offset) + sy, 0x4E515BFFu);
	}
	Novice::DrawEllipse((int)club.x + sx, (int)club.y + sy, drawRadius, drawRadius, 0.0f, 0x4E515BFFu, kFillModeSolid);
	Novice::DrawEllipse((int)club.tipX + sx, (int)club.tipY + sy, drawRadius, drawRadius, 0.0f, 0x727985FFu, kFillModeSolid);

	if (boss.state == OniState::Down) {
		DEBUG_SCREEN_PRINTF(x + (int)(kOniWidth * 0.5f) - 20, y - 65, "DOWN!");
	} else if (boss.state == OniState::Recovery) {
		DEBUG_SCREEN_PRINTF(x + (int)(kOniWidth * 0.5f) - 20, y - 50, "OPEN!");
	}
}

// 鬼の画像素材。各画像の実際の1コマサイズ・コマ数・足元基準を使う。
struct OniSprite {
	const char* path;
	int frameWidth;
	int frameHeight;
	int frameCount;
	float anchorX;
	float anchorY;
	float scale; // 待機画像の身長270pxに合わせた素材別倍率
};

static constexpr OniSprite kOniIdle = {"./Resources/images/Boss_A_Oni/Oni_Idle.png", 768, 768, 4, 384.0f, 640.0f, 1.0f};
static constexpr OniSprite kOniWalk = {"./Resources/images/Boss_A_Oni/Oni_Walk.png", 768, 768, 4, 384.0f, 640.0f, 1.0f};
static constexpr OniSprite kOniSmashReady = {"./Resources/images/Boss_A_Oni/Oni_SmashReady.png", 768, 768, 2, 384.0f, 640.0f, 1.0f};
static constexpr OniSprite kOniSmash = {"./Resources/images/Boss_A_Oni/Oni_Smash.png", 768, 768, 3, 384.0f, 640.0f, 1.0f};
static constexpr OniSprite kOniSweepReady = {"./Resources/images/Boss_A_Oni/Oni_SweepReady.png", 768, 768, 2, 384.0f, 640.0f, 1.0f};
static constexpr OniSprite kOniSweep = {"./Resources/images/Boss_A_Oni/Oni_Sweep.png", 768, 768, 3, 384.0f, 640.0f, 1.0f};
static constexpr OniSprite kOniRushReady = {"./Resources/images/Boss_A_Oni/Oni_RushReady.png", 768, 768, 2, 384.0f, 640.0f, 1.0f};
static constexpr OniSprite kOniRush = {"./Resources/images/Boss_A_Oni/Oni_Rush.png", 768, 768, 4, 384.0f, 640.0f, 1.0f};
static constexpr OniSprite kOniClash = {"./Resources/images/Boss_A_Oni/Oni_Clash.png", 768, 768, 2, 384.0f, 640.0f, 1.0f};
static constexpr OniSprite kOniDown = {"./Resources/images/Boss_A_Oni/Oni_Down.png", 768, 768, 2, 384.0f, 640.0f, 1.0f};
static constexpr OniSprite kOniRage = {"./Resources/images/Boss_A_Oni/Oni_Rage.png", 768, 768, 4, 384.0f, 640.0f, 1.0f};

struct OniSpritePose {
	const OniSprite* sprite;
	int frame;
};

// カウントダウン式の状態タイマーを、0から始まるアニメーション番号に変換。
static int GetOniSpriteFrame(int remaining, int total, int frames) {
	if (total <= 0)
		return frames - 1;
	return (int)Clamp((float)(total - remaining) * frames / total, 0.0f, (float)(frames - 1));
}

static OniSpritePose GetOniSpritePose(const Boss& boss) {
	const OniSprite* ready = &kOniSmashReady;
	const OniSprite* attack = &kOniSmash;
	if (boss.attack == OniAttack::Sweep) {
		ready = &kOniSweepReady;
		attack = &kOniSweep;
	} else if (boss.attack == OniAttack::Charge) {
		ready = &kOniRushReady;
		attack = &kOniRush;
	}

	switch (boss.state) {
	case OniState::Idle:
		return {&kOniIdle, (boss.oniAnimTimer / 12) % kOniIdle.frameCount};
	case OniState::Move:
		return {&kOniWalk, (boss.oniAnimTimer / 8) % kOniWalk.frameCount};
	case OniState::Telegraph:
		// 前半で構え、後半で攻撃直前のポーズを保持する。
		return {ready, GetOniSpriteFrame(boss.stateTimer, GetWindup(boss), ready->frameCount)};
	case OniState::Attack:
		if (boss.attack == OniAttack::Charge) {
			// 突進は4コマを繰り返す。
			const int elapsed = GetActive(boss) - boss.stateTimer;
			return {&kOniRush, (elapsed / 5) % kOniRush.frameCount};
		}
		if (boss.attack == OniAttack::JumpSlam) {
			// 専用画像がないので、空中は振り下ろし準備、着地直前に攻撃画像を使う。
			if (boss.stateTimer > 14)
				return {&kOniSmashReady, 1};
			return {&kOniSmash, GetOniSpriteFrame(boss.stateTimer, 14, kOniSmash.frameCount)};
		}
		return {attack, GetOniSpriteFrame(boss.stateTimer, GetActive(boss), attack->frameCount)};
	case OniState::Recovery:
		// 攻撃後は最後の姿勢を少し保持してから待機に戻す。
		if (GetRecovery(boss) - boss.stateTimer < 20) {
			if (boss.attack == OniAttack::Charge)
				return {&kOniRushReady, 0};
			return {attack, attack->frameCount - 1};
		}
		return {&kOniIdle, (boss.oniAnimTimer / 12) % kOniIdle.frameCount};
	case OniState::Clash:
		return {&kOniClash, kClashFrames - boss.stateTimer < kClashFirstFrameDuration ? 0 : 1}; // 2コマ目で固定
	case OniState::Down:
		return {&kOniDown, boss.stateTimer > kDownFrames - 12 ? 0 : 1};
	case OniState::Roar:
		return {&kOniRage, GetOniSpriteFrame(boss.stateTimer, kRoarFrames, kOniRage.frameCount)};
	case OniState::Dead:
		return {&kOniDown, kOniDown.frameCount - 1};
	}
	return {&kOniIdle, 0};
}

static void DrawOni(const Boss& boss, int sx, int sy, bool flashing) {
	const OniSpritePose pose = GetOniSpritePose(boss);
	const OniSprite& sprite = *pose.sprite;
	const int texture = ResourceManager::LoadTexture(sprite.path);
	if (texture < 0) {
		// 素材がない場合は旧図形描画を使用。
		DrawOniPlaceholder(boss, sx, sy, flashing);
		return;
	}

	// boss.x/yは従来の当たり判定の左上。画像は足元と中心を合わせる。
	const float scale = kOniHeight / 270.0f * sprite.scale;
	const float centerX = boss.x + kOniWidth * 0.5f + sx;
	const float feetY = boss.y + kOniHeight + sy;
	const bool flip = boss.direction < 0; // 素材はすべて右向き

	const float anchorX = sprite.anchorX;
	const float anchorY = sprite.anchorY;
	const int top = (int)std::lround(feetY - anchorY * scale);
	const int bottom = (int)std::lround(feetY + (sprite.frameHeight - anchorY) * scale);
	const int left = (int)std::lround(centerX - (flip ? sprite.frameWidth - anchorX : anchorX) * scale);
	const int right = (int)std::lround(centerX + (flip ? anchorX : sprite.frameWidth - anchorX) * scale);
	const int x0 = flip ? right : left;
	const int x1 = flip ? left : right;
	const unsigned int color = flashing ? 0xFFB0B0FFu : 0xFFFFFFFFu;

	// 画像に金棒が含まれるため、旧金棒の描画は行わない。
	// DrawQuadはプレイヤー画像と同じ方法で、左向き時は頂点を入れ替える。
	Novice::DrawQuad(x0, top, x1, top, x0, bottom, x1, bottom, pose.frame * sprite.frameWidth, 0, sprite.frameWidth, sprite.frameHeight, texture, color);

	if (boss.state == OniState::Down) {
		DEBUG_SCREEN_PRINTF((int)centerX - 20, (int)boss.y + sy - 65, "DOWN!");
	} else if (boss.state == OniState::Recovery) {
		DEBUG_SCREEN_PRINTF((int)centerX - 20, (int)boss.y + sy - 50, "OPEN!");
	}
}

// BossA戦描画
void Draw(const GameState& state) {
#if defined(_DEBUG)
	showBattleDebugText = state.boss.hp > 0;
#endif

	const int sx = state.shakeX;
	const int sy = state.shakeY;

	// 背景画像
	int oniImages = ResourceManager::LoadTexture("./Resources/images/Boss_A_Oni/BossA_BackGround.png");

	// 背景もシェイクに追従。揺れたときの端の隙間は下地で覆う。
	if (oniImages >= 0) {
		Novice::DrawSprite(0, 0, oniImages, 1.0f, 1.0f, 0.0f, WHITE);
		if (sx != 0 || sy != 0)
			Novice::DrawSprite(sx, sy, oniImages, 1.0f, 1.0f, 0.0f, WHITE);
	}

	// UI描画

	if (state.boss.isEnraged)
		DEBUG_SCREEN_PRINTF(460, 76, "ENRAGED");
	if (state.boss.state == OniState::Down)
		DEBUG_SCREEN_PRINTF(170, 120, "DOWN: %.1fs / DAMAGE 350", state.boss.stateTimer / 60.0f);
	if (state.boss.isEnraged && state.boss.attack == OniAttack::Charge && (state.boss.state == OniState::Telegraph || state.boss.state == OniState::Attack))
		DEBUG_SCREEN_PRINTF(460, 100, "CHARGE %d / 3", state.boss.chargeCount);
	if (state.boss.attack == OniAttack::JumpSlam && (state.boss.state == OniState::Telegraph || state.boss.state == OniState::Attack))
		DEBUG_SCREEN_PRINTF(460, 100, "JUMP SLAM %d / %d", state.boss.jumpCount, state.boss.isEnraged ? 3 : 1);

	// 地面
	Novice::DrawBox(0, (int)kGroundY + sy, kWidth, 6, 0.0f, 0x53627CFFu, kFillModeSolid);

	DrawPlayerDashEffects(state, sx, sy);

	// 攻撃範囲を鬼より先に描画し、予兆をはっきり見せる。
	DrawOniWarning(state.boss, sx, sy);
	DrawOni(state.boss, sx, sy, state.bossFlash > 0);
	DrawShockwaves(state.boss, sx, sy);

	if (state.boss.state == OniState::Roar) {
		const int elapsed = kRoarFrames - state.boss.stateTimer;
		const int cx = (int)(state.boss.x + kOniWidth * 0.5f) + sx;
		const int cy = (int)(state.boss.y + 85 * kOniScale) + sy;
		if (elapsed < 120) {
			Novice::DrawEllipse(cx, cy, (int)(94 * kOniScale), (int)(116 * kOniScale), 0.0f, 0x66CCFF44u, kFillModeSolid);
			Novice::DrawEllipse(cx, cy, (int)(94 * kOniScale), (int)(116 * kOniScale), 0.0f, 0x99DDFFFFu, kFillModeWireFrame);
		}
		if (elapsed >= 18 && elapsed < 42) {
			const int radius = (int)(90 * kOniScale) + (elapsed - 18) * 34;
			Novice::DrawEllipse(cx, cy, radius, radius, 0.0f, 0xFFDDAAFFu, kFillModeWireFrame);
		}
		if (elapsed >= 42 && elapsed < 120) {
			for (int i = 0; i < 48; ++i) {
				const float a = i * 6.2831853f / 48.0f;
				const float inner = 150.0f + ((i * 37 + elapsed * 11) % 100);
				Novice::DrawLine(cx + (int)(cosf(a) * inner), cy + (int)(sinf(a) * inner), cx + (int)(cosf(a) * 2400), cy + (int)(sinf(a) * 2400), 0xFFB0A099u);
			}
			DEBUG_SCREEN_PRINTF(kWidth / 2 - 80, 250, "ROAR!!");
		}
	}

	// 被弾無敵中のプレイヤーは点滅。画像がない場合は従来描画へ戻す。
	if (state.player.invincibleTimer == 0 || (state.player.invincibleTimer / 5) % 2 == 0) {
		if (!DrawPlayerSprite(state, sx, sy, state.boss.state == OniState::Clash)) {
			Novice::DrawBox((int)state.player.x + sx, (int)state.player.y + sy, (int)kPlayerWidth, (int)kPlayerHeight, 0.0f, 0x66BFFFFFu, kFillModeSolid);
		}
	}

	DrawPlayerKickWave(state, sx, sy);
	if (state.showOniAttackHitboxes)
		DrawPlayerAttackHitboxes(state, sx, sy);
	if (state.boss.state == OniState::Clash) {
		// 剣は共通プレイヤーの鍔迫り合い画像に含まれるため、追加描画しない。
		// 金棒の接触位置のエフェクトと連打UIだけを残す。
		const ClubPose club = GetClubPose(state.boss);
		const float contactX = club.x + (club.tipX - club.x) * 0.8f;
		const float contactY = club.y + (club.tipY - club.y) * 0.8f;
		Novice::DrawEllipse((int)contactX + sx, (int)contactY + sy, 12, 12, 0.0f, 0xFFDC55FFu, kFillModeWireFrame);
		// プレイヤーと鬼の中間にゲージを追従させる。
		const int gaugeX = (int)Clamp((state.player.x + kPlayerHalfWidth + state.boss.x + kOniWidth * 0.5f) * 0.5f + sx - 100.0f, 8.0f, kWidth - 208.0f);
		const int gaugeY = (int)Clamp(contactY + sy - 65.0f, 8.0f, kHeight - 55.0f);
		Novice::DrawBox(gaugeX, gaugeY, 200, 16, 0.0f, 0x333333FFu, kFillModeSolid);
		Novice::DrawBox(gaugeX, gaugeY, 200 * state.boss.clashClicks / kClashRequiredClicks, 16, 0.0f, 0xFFD060FFu, kFillModeSolid);
		Novice::DrawBox(gaugeX, gaugeY + 22, 200, 6, 0.0f, 0x333333FFu, kFillModeSolid);
		Novice::DrawBox(gaugeX, gaugeY + 22, (int)Clamp(200.0f * state.boss.stateTimer / kClashFrames, 0.0f, 200.0f), 6, 0.0f, 0x77CFFFFFu, kFillModeSolid);
		DEBUG_SCREEN_PRINTF(gaugeX, gaugeY - 20, "CLASH! CLICK RAPIDLY!");
		DEBUG_SCREEN_PRINTF(gaugeX + 80, gaugeY + 30, "%d / %d", state.boss.clashClicks, kClashRequiredClicks);
	}

	if (state.swordHitFlashTimer > 0) {
	}
	if (state.counterEffect.timer > 0) {
	}

	// 命中位置に固定された数値を上へ浮かせる。複数ヒットも個別表示。
	for (const auto& popup : state.boss.damagePopups) {
		if (popup.timer <= 0)
			continue;
		DrawDamageNumber(popup.damage, popup.x + sx, popup.y + sy, popup.timer, kDamagePopupFrames);
	}

	// 操作案内（地面より下に置く）
	DEBUG_SCREEN_PRINTF(30, (int)kGroundY + 44, "A/D: MOVE   SPACE: DOUBLE JUMP   SHIFT: DASH");
	DEBUG_SCREEN_PRINTF(30, (int)kGroundY + 74, "LEFT CLICK / H: ATTACK / CLASH");
	DEBUG_SCREEN_PRINTF(30, (int)kGroundY + 104, "ORANGE: OVERHEAD  PURPLE: SWEEP  RED: CHARGE  YELLOW: JUMP SLAM");
	DEBUG_SCREEN_PRINTF(30, (int)kGroundY + 134, "Clash with the club! Dodge charges and jump over shockwaves.");

	if (state.specialFlashTimer > 0) {
		Novice::DrawBox(0, 0, kWidth, kHeight, 0.0f, WithAlpha(0xD8FAFF00u, 150 * state.specialFlashTimer / kDashCounterFlashFrames), kFillModeSolid);
	}
	// UI描画：名前画像とHPバーを戦闘描画より手前に表示する。
	Novice::SetBlendMode(kBlendModeNormal);
	const int nameTexture = ResourceManager::LoadTexture("./Resources/images/Boss_A_Oni/oninamae.png");
	if (nameTexture >= 0) {
		Novice::DrawSprite(702, 12, nameTexture, 1.2f, 1.2f, 0.0f, 0xFFFFFFFFu);
	}
	// プレイヤーHPゲージ：BossBと同じ画面左下に固定。
	Novice::DrawBox(30, 990, 406, 30, 0.0f, 0xB9D8E8FFu, kFillModeSolid);
	Novice::DrawBox(33, 993, 400, 24, 0.0f, 0x292331FFu, kFillModeSolid);
	if (state.player.hp > 0) {
		Novice::DrawBox(33, 993, (int)Clamp(400.0f * state.player.hp / kPlayerMaxHp, 0.0f, 400.0f), 24, 0.0f, state.player.hp * 4 <= kPlayerMaxHp ? 0xEF5050FFu : 0x45BCEAFFu, kFillModeSolid);
	}
	DEBUG_SCREEN_PRINTF(33, 965, "PLAYER HP : %d / %d", state.player.hp, kPlayerMaxHp);
	DEBUG_SCREEN_PRINTF(890, 272, "ONI HP    : %d / %d", state.boss.hp, kOniMaxHp);

	// HP画像の外枠は固定し、赤い部分だけを左から切り出す。
	const int hpFrameTexture = ResourceManager::LoadTexture("./Resources/images/BossHP/BossHP.png");
	const int hpFillTexture = ResourceManager::LoadTexture("./Resources/images/BossHP/BossHP2.png");
	const float imageHpRatio =
	    ((static_cast<float>(state.boss.hp) / kOniMaxHp) < 0.0f) ? 0.0f : (((static_cast<float>(state.boss.hp) / kOniMaxHp) > 1.0f) ? 1.0f : (static_cast<float>(state.boss.hp) / kOniMaxHp));
	constexpr int imageX = 550;
	constexpr int imageY = 235;
	constexpr int imageW = 820;
	constexpr int imageH = 68;
	if (hpFrameTexture >= 0 && hpFillTexture >= 0) {
		Novice::DrawQuad(imageX, imageY, imageX + imageW, imageY, imageX, imageY + imageH, imageX + imageW, imageY + imageH, 0, 0, 600, 50, hpFrameTexture, 0xFFFFFFFFu);
		const int sourceW = static_cast<int>(574.0f * imageHpRatio);
		if (sourceW > 0) {
			const int left = imageX + 14 * imageW / 600;
			const int right = imageX + (14 + sourceW) * imageW / 600;
			Novice::DrawQuad(left, imageY, right, imageY, left, imageY + imageH, right, imageY + imageH, 14, 0, sourceW, 50, hpFillTexture, 0xFFFFFFFFu);
		}
	} else {
		Novice::DrawBox(560, 255, 800, 12, 0.0f, 0x333333FFu, kFillModeSolid);
		Novice::DrawBox(560, 255, 800 * state.boss.hp / kOniMaxHp, 12, 0.0f, 0xC94444FFu, kFillModeSolid);
	}

	if (state.boss.isEnraged)
		DEBUG_SCREEN_PRINTF(560, 294, "ENRAGED");
	if (state.boss.state == OniState::Down)
		DEBUG_SCREEN_PRINTF(820, 294, "DOWN: %.1fs / DAMAGE 350", state.boss.stateTimer / 60.0f);
	if (state.boss.isEnraged && state.boss.attack == OniAttack::Charge && (state.boss.state == OniState::Telegraph || state.boss.state == OniState::Attack))
		DEBUG_SCREEN_PRINTF(1120, 294, "CHARGE %d / 3", state.boss.chargeCount);
	if (state.boss.attack == OniAttack::JumpSlam && (state.boss.state == OniState::Telegraph || state.boss.state == OniState::Attack))
		DEBUG_SCREEN_PRINTF(1120, 294, "JUMP SLAM %d / %d", state.boss.jumpCount, state.boss.isEnraged ? 3 : 1);
}

} // namespace BossA
