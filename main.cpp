#include <Novice.h>
#include "Controller.h"
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <ctime>

// シーンの種類
enum Scene {
    SCENE_TITLE,
    SCENE_BOSS,
    SCENE_GAMEOVER,
    SCENE_CLEAR,
    SCENE_CREDITS // クレジット画面を追加
};

// 全シーン共通の背景色（パーティクルなし）
const int kWidth = 1920;
const int kHeight = 1080;
// ボスは画面右端に固定し、画面の高さ全体を覆う大型の矩形にする。
const float kBossWidth = 450.0f;
const float kBossHeight = 1080.0f;
const float kBossWireOffsetX = 12.0f;
const float kBossWireOffsetY = 360.0f;
void DrawBackground() {
    Novice::DrawBox(0, 0, kWidth, kHeight, 0.0f, 0x151826FF, kFillModeSolid);
}

// ガチャの背景パーティクルを移植。背景画像は塗りつぶさず光の粒だけ描画する。
const int kBackgroundParticleCount = 32;
void DrawBackgroundParticles(int frame) {
    Novice::SetBlendMode(kBlendModeNormal);
    for (int i = 0; i < kBackgroundParticleCount; ++i) {
        int x = (i * 191 + 83) % kWidth;
        int y = (i * 127 + 47 - frame / (2 + i % 3)) % kHeight;
        if (y < 0) y += kHeight;
        int radius = 2 + i % 4;
        // 外側の半透明の光と中心の明るい粒を重ねる。
        Novice::DrawBox(x - radius * 2, y - radius * 2, radius * 4, radius * 4,
            0.0f, 0x7BBFFF30u, kFillModeSolid);
        Novice::DrawBox(x, y, radius, radius, 0.0f, 0xD9F3FF90u, kFillModeSolid);
    }
}

// ガチャで使ったアルファブレンディング（色の下位8bitが透明度）
unsigned int WithAlpha(unsigned int rgb, int alpha) {
    if (alpha < 0) alpha = 0;
    if (alpha > 255) alpha = 255;
    return (rgb & 0xFFFFFF00u) | (unsigned int)alpha;
}

// タイトルの選択ボタンを描画する
void DrawMenuButton(int x, int y, const char* label, bool selected) {
    unsigned int fill = selected ? 0x293D59FF : 0x1D2536FF;
    unsigned int edge = selected ? 0x8BCBFFFF : 0x53627CFF;
    // 選択時は半透明の影とハイライトを重ねて立体感を出す
    Novice::DrawBox(x + 5, y + 7, 320, 64, 0.0f,
        WithAlpha(0x00000000u, 100), kFillModeSolid);
    Novice::DrawBox(x, y, 320, 64, 0.0f, fill, kFillModeSolid);
    if (selected) {
        Novice::DrawBox(x + 3, y + 3, 314, 9, 0.0f,
            WithAlpha(0x8BCBFF00u, 75), kFillModeSolid);
    }
    Novice::DrawBox(x, y, 320, 64, 0.0f, edge, kFillModeWireFrame);
    Novice::ScreenPrintf(x + 95, y + 23, "%s", label);
    if (selected) Novice::ScreenPrintf(x + 25, y + 23, ">");
}

// ボス戦の設定（60FPSを想定：180フレーム = 約3秒）
// A/Dで左右移動、SPACEでジャンプ。空中ダッシュ中はW/Sで上下方向も指定可能。Hは通常攻撃。
const float kPlayerWidth = 38.0f;
const float kPlayerHeight = 96.0f;
const float kPlayerHalfWidth = kPlayerWidth * 0.5f;
const float kPlayerHalfHeight = kPlayerHeight * 0.5f;
const float kGroundY = 830.0f;
const float kGravity = 0.55f;
const float kJumpPower = -12.0f;
const float kMoveSpeed = 6.5f;
const float kSecondJumpPower = -11.0f; // 二段目のジャンプ力
const int kMaxJumpCount = 2;
// ダッシュ：左Shiftを押した瞬間に左右方向へ10ゲームフレーム高速移動
const float kDashSpeed = 16.0f;
const int kDashDuration = 10;
const int kDashCooldown = 30; // 実フレームで管理（スロー中の連打防止）
const int kDashWaveFrames = 18;
const int kKickWaveFrames = 18; // 三段目の衝撃波の寿命
const float kKickWaveSpeed = 8.0f; // 前方への移動速度
const int kDashAfterimageCount = 8;
const int kDashAfterimageFrames = 18; // 残像が消えるまでの実フレーム数
// 剣の試作：Hで前方を大きく振る（通常攻撃だけ広い当たり判定）
const int kSwordSwingFrames = 16;
const float kSwordLength = 58.0f;
const float kSwordHitWidth = 60.0f;
const float kSwordHitHeight = 60.0f;
// 16Fの斬撃のうち中盤12Fのみ攻撃判定を出す
const int kSwordHitStart = 14;
const int kSwordHitEnd = 3;
// 攻撃は共通スケジューラから1種類ずつ選択する
const int kAttackWaitMin = 45;  // 攻撃終了後の最短待機（実フレーム）
const int kAttackWaitRandom = 46; // 0～45フレームを加算

const float kCounterBulletSpeed = 23.0f; // 反射弾の速さ（元は13）
const int kCounterShakeFrames = 12; // 強いシェイクの長さ
const float kCounterShakePower = 14.0f; // 揺れ幅（ピクセル）
// カウンター成功時：3F停止 → 12Fだけゲーム速度25% → 通常速度
const int kCounterHitStopFrames = 3;
const int kCounterSlowFrames = 12;
const float kCounterSlowScale = 0.25f;
const int kCounterRetryCooldown = 30; // 攻撃入力から30Fは再挑戦不可（連打対策）
const int kJustCounterWindow = 8; // Hを押してから8実フレームがジャスト判定
// ダッシュ中にジャストカウンターした場合の特別演出
const float kDashCounterBulletSpeed = 32.0f;
const int kDashCounterHitStopFrames = 5;
const int kDashCounterSlowFrames = 18;
const int kDashCounterShakeFrames = 16;
const float kDashCounterShakePower = 20.0f;
const int kDashCounterFlashFrames = 9;
const int kDashCounterImpactFrames = 24;

// プレイヤーのHPと龍の攻撃ダメージ（第一形態・第二形態）
const int kPlayerMaxHP = 100;
const int kPlayerInvincibleFrames = 60;
const int kOrbDamage[2] = { 15, 20 };
const int kBreathDamage[2] = { 20, 25 };
const int kChargeDamage[2] = { 30, 40 };
const int kLightningDamage[2] = { 15, 20 };
const int kWireDamage[2] = { 20, 25 };
struct Player {
    float x, y;
    int direction; // 1:右向き、-1:左向き
    float velocityY;
    bool onGround;
    int hp;
    int invincibleTimer;
    int jumpCount; // 着地するまでのジャンプ回数
};

// 全攻撃で共通の被弾処理。HPは0未満にしない。
void DamagePlayer(Player& player, int damage) {
    if (player.hp <= 0 || player.invincibleTimer > 0) return;
    player.hp -= damage;
    if (player.hp < 0) player.hp = 0;
    player.invincibleTimer = kPlayerInvincibleFrames;
}

// ダッシュ中に残すプレイヤーの残像
struct DashAfterimage {
    float x, y;
    int timer;
    int texture; // 記録時の向き・姿勢の画像
    int frame;
    int sourceWidth;
    float anchorX;
};

// 発動位置から広がる青い衝撃波
struct DashWave {
    float x, y;
    int timer;
};

// 龍のしっぽ拘束攻撃：地面の予告→地中から突き上げ→拘束→後隙
// 60FPS想定。ワイヤーが触れる瞬間にHで攻撃してカウンターすると拘束を防げる。
enum WirePhase { WIRE_IDLE, WIRE_WARNING, WIRE_FLYING, WIRE_CLASH, WIRE_BOUND, WIRE_RECOVERY };
const int kWireInterval = 300;
const int kTailRiseFrames = 3; // 地面から一気に出現する時間
const int kTailGrabFrame = 1; // 予告終了直後に捕獲判定を1回だけ行う
const int kWireWarningFrames = 90; // 予告を1.5秒に延長（以前は0.5秒）
const int kWireMaxBoundFrames = 125;
const float kWireSpeed = 16.0f; // しっぽが地面から伸びる速度
const float kWireAreaWidth = 480.0f; // 拘束範囲の横幅
const float kWireAreaHeight = 240.0f; // 地面からの拘束範囲の高さ
const int kClashFrames = 180; // 鍔迫り合いの制限時間
const int kClashGoal = 100;
struct WireAttack {
    int clashPower;
    WirePhase phase;
    int timer;
    float x, y;
    float vx, vy;
    float targetX, targetY;
    float groundX, groundY; // しっぽが地面から現れる固定位置
    int flashTimer;
    bool escaped;
};

// 巨大龍ブレス：右上の口からプレイヤーの位置へ照準を固定して発射。
// 予告線を見てジャンプ・空中ダッシュで射線から逃げる。
enum BreathPhase { BREATH_IDLE, BREATH_WARNING, BREATH_EXTEND, BREATH_HOLD, BREATH_RECOVERY };
const int kBreathInterval = 420; // 約7秒ごと（実フレーム）
const int kBreathWarningFrames = 75;
const int kBreathExtendFrames = 28;
const int kBreathHoldFrames = 65;
const int kBreathRecoveryFrames = 45;
const float kBreathLength = 1600.0f; // 描画・予告・判定の共通距離
const float kBreathRadius = 45.0f; // ブレスの半径
const float kDragonMouthOffsetX = 25.0f; // 右上にある龍の口（ボス左端基準）
const float kDragonMouthY = 115.0f;
struct DragonBreath {
    BreathPhase phase;
    int timer;
    int waitTimer;
    float startX, startY; // 龍の口
    float dirX, dirY;     // 予告開始時に固定した照準方向
    float length;         // 伸びたブレスの長さ
    int hitFlash;
    int hitCooldown;
};

// 画面外からの龍突進：予告→退避→左から高速突進→後隙。
// 突進はプレイヤーの高さを予告開始時に固定する。
enum ChargePhase { CHARGE_IDLE, CHARGE_WARNING, CHARGE_LEAVE, CHARGE_RUSH, CHARGE_FALL, CHARGE_DOWN, CHARGE_GETUP, CHARGE_RECOVERY };
const int kChargeWarningFrames = 85;  // 約1.4秒の予告
const int kChargeLeaveFrames = 24;    // 画面外へ移動する時間
const int kChargeRecoveryFrames = 45;
const float kChargeSpeed = 32.0f;
const float kChargeWidth = 230.0f;
const float kChargeHeight = 110.0f;
const int kChargeDownFrames = 240; // ダウン時間：60FPSで4秒
const int kChargeGetupFrames = 35;
const float kChargeFallGravity = 1.25f;
struct DragonCharge {
    ChargePhase phase;
    int timer;
    float x, y;
    float targetY;
    float vx, vy; // ランダム角度の突進速度
    float angle;  // 描画用角度（ラジアン）
    int hitFlash;
    bool hitOnce;
    float fallVelocityY; // パリィ後の落下速度
    float fallSpin;      // 墜落中の回転角度
    int dustTimer;       // 着地の土煙（実フレーム）
    int downHitFlash;    // ダウン中に剣が命中した演出
};

const int kBossMaxHP = 1000;
const int kBossPhase2MaxHP = 1500;
const int kAwakeningFrames = 180; // 第二形態への覚醒時間（3秒）
// 龍の登場演出（60FPS想定）
// 上空を横切る演出を先に再生する（60FPS想定）。
const int kDragonFlyFrames = 180;
const int kDragonFlyFrameDuration = 8;
const int kDragonFlyFrameWidth = 700;
const int kDragonFlyFrameHeight = 300;
const float kDragonFlyScale = 1.0f;
const int kDragonFlyY = 120;
const int kBossIntroFrames = kDragonFlyFrames + 180;
const int kBossIntroDelay = kDragonFlyFrames + 30;
const int kBossIntroMoveEnd = kDragonFlyFrames + 120;

struct Boss {
    float x, y;
    int shotTimer;
    int hp; // 龍の現在HP
};

// 反射弾の残像：過去の位置を最大12個記録する
const int kTrailLength = 12;
struct TrailPoint {
    float x, y;
};

struct Bullet {
    float x, y;
    float vx, vy;
    bool active;
    bool reflected; // カウンターで反射した弾かどうか
    bool dashReflected; // ダッシュジャストカウンターで強化された弾か
    bool giant; // 巨大魔力球か
    int reflectLevel; // 0:未反射 1:通常パリィ 2:ジャスト 3:ダッシュジャスト
    int homingTimer; // 巨大魔力球の追尾残り時間。反射すると追尾しない
    int appearanceTimer; // 魔力球が回転しながら大きくなる登場演出の経過フレーム
    TrailPoint trail[kTrailLength]; // 古い位置を保持
    int trailCount;                 // 現在記録している数
};

const int kMaxBullets = 20;

// カウンター成功時の光エフェクト（画像・パーティクル配列不要）
struct CounterEffect {
    float x, y;
    int timer;
    bool enhanced; // ダッシュジャストカウンターの大きな衝撃波か
};

// カウンター成功時の画像演出。画像は Resources フォルダから読み込む。
// 表示は実フレームで進むので、ヒットストップ・スロー中も自然に動く。
enum CounterTextType { COUNTER_TEXT_NONE, COUNTER_TEXT_PARRY, COUNTER_TEXT_PERFECT, COUNTER_TEXT_BREAK };
const int kCounterTextFrames = 32;
struct CounterTextEffect {
    CounterTextType type;
    int timer;
    float x, y; // 画面座標（シェイクは加算しない）
};

void StartCounterText(CounterTextEffect& effect, CounterTextType type, float x, float y) {
    effect = { type, kCounterTextFrames, x, y };
}

void DrawCounterText(const CounterTextEffect& effect, int parryTexture,
    int perfectTexture, int breakTexture) {
    if (effect.timer <= 0 || effect.type == COUNTER_TEXT_NONE) return;
    int texture = -1;
    if (effect.type == COUNTER_TEXT_PARRY) texture = parryTexture;
    if (effect.type == COUNTER_TEXT_PERFECT) texture = perfectTexture;
    if (effect.type == COUNTER_TEXT_BREAK) texture = breakTexture;
    if (texture < 0) return;

    const int elapsed = kCounterTextFrames - effect.timer;
    // 128x128の画像内に文字が描かれている。透明部分も含めて中央揃え。
    // 0～5Fで勢いよく拡大、6～13Fで落ち着き、後半は上へ浮かびながら消える。
    float scale = 1.0f;
    if (elapsed < 6) scale = 0.85f + 0.25f * (float)elapsed;
    else if (elapsed < 14) scale = 2.10f - 0.065f * (float)(elapsed - 6);
    else scale = 1.58f;
    int alpha = 255;
    if (effect.timer < 12) alpha = effect.timer * 255 / 12;
    float rise = elapsed > 12 ? (float)(elapsed - 12) * 2.0f : 0.0f;
    // DrawSpriteの位置は画像左上なので、画像サイズを基準に中央へ配置する。
    Novice::DrawSprite((int)(effect.x - 64.0f * scale),
        (int)(effect.y - rise - 64.0f * scale), texture,
        scale, scale, 0.0f, WithAlpha(0xFFFFFFFFu, alpha));
}

void DrawCounterEffect(const CounterEffect& e, int shakeX, int shakeY) {
    if (e.timer <= 0) return;
    const int elapsed = 30 - e.timer;
    const float t = (float)e.timer / 30.0f;
    const int cx = (int)e.x + shakeX;
    const int cy = (int)e.y + shakeY;
    // 2重の衝撃波：時間が進むほど大きく、薄くなる
    for (int i = 0; i < 2; ++i) {
        int radius = 12 + elapsed * 5 - i * 18;
        if (radius <= 0) continue;
        unsigned int color = WithAlpha(0x72DFFFFFu, (int)(190.0f * t));
        Novice::DrawEllipse(cx, cy, radius, radius, 0.0f, color, kFillModeWireFrame);
    }
    // ダッシュジャストカウンター限定：三重の巨大衝撃波と追加の光線
    if (e.enhanced) {
        for (int i = 0; i < 3; ++i) {
            int radius = 30 + elapsed * 12 - i * 28;
            if (radius > 0) {
                Novice::DrawEllipse(cx, cy, radius, radius, 0.0f,
                    WithAlpha(0xD7FFFFFFu, (int)(225.0f * t) - i * 25), kFillModeWireFrame);
            }
        }
        for (int i = 0; i < 12; ++i) {
            float a = 6.2831853f * i / 12.0f;
            float dx = cosf(a), dy = sinf(a);
            float inner = 24.0f + elapsed * 7.0f;
            float outer = inner + 80.0f;
            Novice::DrawLine((int)(cx + dx * inner), (int)(cy + dy * inner),
                (int)(cx + dx * outer), (int)(cy + dy * outer),
                WithAlpha(0xA4F2FFFFu, (int)(200.0f * t)));
        }
    }
    // 十字閃光：最初の数フレームだけ強く光る
    if (elapsed < 7) {
        int len = 65 - elapsed * 6;
        unsigned int flash = WithAlpha(0xFFFFFFFFu, 255 - elapsed * 30);
        Novice::DrawLine(cx - len, cy, cx + len, cy, flash);
        Novice::DrawLine(cx, cy - len, cx, cy + len, flash);
        Novice::DrawEllipse(cx, cy, 15, 15, 0.0f,
            WithAlpha(0xA8FFFFFFu, 170 - elapsed * 20), kFillModeSolid);
    }
    // 放射状の青いスパーク（ランダム値を使わず安定描画）
    const float pi = 3.14159265f;
    for (int i = 0; i < 16; ++i) {
        float angle = (2.0f * pi * i / 16.0f) + (i % 3) * 0.15f;
        float dist = 10.0f + elapsed * (2.0f + (i % 4) * 0.6f);
        float length = 8.0f + (i % 4) * 5.0f;
        float dx = cosf(angle), dy = sinf(angle);
        Novice::DrawLine((int)(e.x + dx * dist) + shakeX, (int)(e.y + dy * dist) + shakeY,
            (int)(e.x + dx * (dist + length)) + shakeX, (int)(e.y + dy * (dist + length)) + shakeY,
            WithAlpha(0x70CFFFFFu, (int)(235.0f * t)));
    }
}


bool IsHit(float ax, float ay, float aw, float ah,
    float bx, float by, float bw, float bh) {
    return ax < bx + bw && ax + aw > bx &&
        ay < by + bh && ay + ah > by;
}

// 円と矩形：魔力球の四隅に存在しない当たり判定をなくす。
bool CircleRect(float cx, float cy, float radius, float x, float y, float w, float h) {
    float nx = fmaxf(x, fminf(cx, x + w));
    float ny = fmaxf(y, fminf(cy, y + h));
    float dx = cx - nx, dy = cy - ny;
    return dx * dx + dy * dy <= radius * radius;
}

// 回転した突進矩形とプレイヤー矩形の分離軸判定。
bool RotatedChargeHit(float x, float y, float angle, const Player& p) {
    float c = cosf(angle), sn = sinf(angle);
    float hw = kChargeWidth * 0.5f, hh = kChargeHeight * 0.5f;
    float dx = p.x + kPlayerHalfWidth - (x + hw), dy = p.y + kPlayerHalfHeight - (y + hh);
    return fabsf(dx) <= kPlayerHalfWidth + hw * fabsf(c) + hh * fabsf(sn) &&
        fabsf(dy) <= kPlayerHalfHeight + hw * fabsf(sn) + hh * fabsf(c) &&
        fabsf(dx * c + dy * sn) <= hw + kPlayerHalfWidth * fabsf(c) + kPlayerHalfHeight * fabsf(sn) &&
        fabsf(-dx * sn + dy * c) <= hh + kPlayerHalfWidth * fabsf(sn) + kPlayerHalfHeight * fabsf(c);
}

void ResetBossBattle(Player& player, Boss& boss, Bullet bullets[]) {
    player = { 210.0f, kGroundY - kPlayerHeight, 1, 0.0f, true, kPlayerMaxHP, 0, 0 };
    boss = { kWidth - kBossWidth, 0.0f, 0, kBossMaxHP };
    for (int i = 0; i < kMaxBullets; ++i) bullets[i].active = false;
}

// 剣の描画。振り始めは上、途中は前、振り終わりは下を向く。
// 攻撃判定は別途、更新処理で計算する。
void DrawSword(const Player& player, int swingTimer, int shakeX, int shakeY) {
    const float pi = 3.14159265f;
    const float cx = player.x + kPlayerHalfWidth + player.direction * 12.0f + shakeX;
    const float cy = player.y + kPlayerHalfHeight + shakeY;
    const bool swinging = swingTimer > 0;
    const float progress = swinging ?
        (float)(kSwordSwingFrames - swingTimer) / (float)kSwordSwingFrames : 0.0f;

    // 待機時は斜め前上に構える。攻撃時は上から下へ約180度振る。
    const float baseAngle = swinging ? (-pi * 0.75f + progress * pi) : (-pi * 0.22f);
    const float angle = player.direction == 1 ? baseAngle : pi - baseAngle;

    // 振っている間だけ過去の角度に薄い残光を重ねる。
    if (swinging) {
        for (int i = 1; i <= 4; ++i) {
            float oldProgress = progress - 0.055f * i;
            if (oldProgress < 0.0f) continue;
            float oldBase = -pi * 0.75f + oldProgress * pi;
            float oldAngle = player.direction == 1 ? oldBase : pi - oldBase;
            float ex = cx + cosf(oldAngle) * kSwordLength;
            float ey = cy + sinf(oldAngle) * kSwordLength;
            Novice::DrawLine((int)cx, (int)cy, (int)ex, (int)ey,
                WithAlpha(0x63CFFFFFu, 100 - i * 19));
        }
    }

    const float dx = cosf(angle), dy = sinf(angle);
    const float tipX = cx + dx * kSwordLength;
    const float tipY = cy + dy * kSwordLength;
    // 刃の外側と明るい芯を2本の線で表現する。
    Novice::DrawLine((int)cx, (int)cy, (int)tipX, (int)tipY, 0x52BFFFFFu);
    Novice::DrawLine((int)(cx - dy * 2.0f), (int)(cy + dx * 2.0f),
        (int)(tipX - dy * 2.0f), (int)(tipY + dx * 2.0f), 0xE5F9FFFFu);
    // 柄と鍔
    Novice::DrawLine((int)(cx - dx * 12.0f), (int)(cy - dy * 12.0f),
        (int)cx, (int)cy, 0x326E9BFFu);
    Novice::DrawLine((int)(cx - dy * 7.0f), (int)(cy + dx * 7.0f),
        (int)(cx + dy * 7.0f), (int)(cy - dx * 7.0f), 0xFFFFFFFFu);
}

// 描画専用の疑似乱数：毎フレームの炎を安定してちらつかせる。
// rand()を使わないのでボスのランダム攻撃順には影響しない。
unsigned int FireHash(unsigned int x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    return x ^ (x >> 16);
}

// 炎の描画専用。ゲーム内の攻撃範囲・衝突判定は元のまま。
// maru2.png (64x64) を中心位置と半径を指定して描画する。
// 元の円と同じ範囲に収まるように、直径を基準に拡縮する。
void DrawBreathCircleSprite(int texture, float cx, float cy, float radius, unsigned int color) {
    if (texture < 0 || radius <= 0.0f) return;
    const float diameter = radius * 2.0f;
    const float scale = diameter / 64.0f;
    Novice::DrawSprite((int)(cx - radius), (int)(cy - radius),
        texture, scale, scale, 0.0f, color);
}

void DrawDragonFireBreath(const DragonBreath& breath, int breathCircleTexture, int shakeX, int shakeY, bool triple = false) {
    if (breath.waitTimer > 0) return;
    if (breath.phase != BREATH_WARNING && breath.phase != BREATH_EXTEND &&
        breath.phase != BREATH_HOLD) return;

    const float sx = breath.startX;
    const float sy = breath.startY;
    const float dx = breath.dirX;
    const float dy = breath.dirY;
    const float nx = -dy;
    const float ny = dx;
    const float pi = 3.14159265f;
    const float time = (float)breath.timer;

    if (breath.phase == BREATH_WARNING) {
        // 既存の攻撃範囲の予告線を残す。
        const float ex = sx + dx * kBreathLength;
        const float ey = sy + dy * kBreathLength;
        const int alpha = 65 + (breath.timer % 16) * 8;
        for (int side = -1; side <= 1; ++side) {
            float offset = side * kBreathRadius;
            Novice::DrawLine((int)(sx + nx * offset) + shakeX,
                (int)(sy + ny * offset) + shakeY,
                (int)(ex + nx * offset) + shakeX,
                (int)(ey + ny * offset) + shakeY,
                WithAlpha(0xFFD737FFu, alpha));
        }
        // 口元に炎の粒が吸い込まれる。予告後半ほど密集し、明るくなる。
        const float charge = (float)breath.timer / (float)kBreathWarningFrames;
        for (int i = 0; i < 20; ++i) {
            unsigned int seed = FireHash((unsigned int)i * 971u + 19u);
            float angle = (float)(seed % 628u) * 0.01f;
            float phase = fmodf(charge * (1.7f + (i % 4) * 0.13f) + (float)(i % 17) / 17.0f, 1.0f);
            float radius = (1.0f - phase) * (90.0f + (float)(seed % 65u));
            float px = sx + cosf(angle) * radius;
            float py = sy + sinf(angle) * radius;
            int size = 2 + (int)(phase * 5.0f);
            unsigned int color = (i % 3 == 0) ? 0xFFFAC4FFu :
                ((i % 3 == 1) ? 0xFFE85AFFu : 0xFFBB1DFFu);
            Novice::DrawEllipse((int)px + shakeX, (int)py + shakeY,
                size, size, 0.0f, color, kFillModeSolid);
        }
        int mouthRadius = 9 + (int)(charge * 20.0f) + (breath.timer % 5);
        // 予告中の口元の円も maru2.png で表示する。
        DrawBreathCircleSprite(breathCircleTexture, sx + shakeX, sy + shakeY,
            (float)(mouthRadius + 12), WithAlpha(0xFFA81A00u, 75 + (int)(charge * 65)));
        DrawBreathCircleSprite(breathCircleTexture, sx + shakeX, sy + shakeY,
            (float)mouthRadius, 0xFFD738FFu);
        DrawBreathCircleSprite(breathCircleTexture, sx + shakeX, sy + shakeY,
            (float)(mouthRadius / 2), 0xFFFAC5FFu);
        Novice::ScreenPrintf(430, 105, "DRAGON BREATH WARNING!");
        return;
    }

    // 画面外へ延びる炎は描画せず、衝突判定には一切影響させない。
    float length = breath.length;
    if (length <= 0.0f) return;
    if (length > kBreathLength) length = kBreathLength;
    // 炎は遠くほど広がる。中心の当たり判定は従来の半径45pxのまま。
    // 外側の炎・火の粉は演出用で、当たり判定を持たない。
    // 2000スプライト上限対策：炎の断面を24px間隔に間引く。
    // 1断面4枚 + 火の粉64枚 + 着弾演出最大17枚に制限。
    const float kFireSegmentStep = triple ? 36.0f : 24.0f;
    const int segmentCount = (int)(length / kFireSegmentStep) + 1;
    for (int i = 0; i < segmentCount; ++i) {
        float d = (float)i * kFireSegmentStep;
        if (d > length) d = length;
        float spread = 14.0f + 0.068f * d;
        if (spread > 112.0f) spread = 112.0f;
        float sway = sinf(d * 0.037f - time * 0.23f) * (4.0f + d * 0.012f)
            + sinf(d * 0.083f + time * 0.17f) * 6.0f;
        float cx = sx + dx * d + nx * sway;
        float cy = sy + dy * d + ny * sway;
        float jag = sinf(d * 0.13f + time * 0.35f) * 8.0f;
        int outer = (int)(spread + jag);
        if (outer < 9) outer = 9;
        // 以前の4層の円を maru2.png に置き換える。
        // 半透明の金色の本体に、従来の maru.png 加算発光を重ねる。
        DrawBreathCircleSprite(breathCircleTexture, cx + shakeX, cy + shakeY,
            (float)outer, 0xFFA81348u);
        DrawBreathCircleSprite(breathCircleTexture, cx + shakeX, cy + shakeY,
            outer * 0.69f, 0xFFC51C68u);
        DrawBreathCircleSprite(breathCircleTexture, cx + shakeX, cy + shakeY,
            outer * 0.38f, 0xFFE85A88u);
        DrawBreathCircleSprite(breathCircleTexture, cx + shakeX, cy + shakeY,
            outer * 0.18f + 2.0f, 0xFFFAC6FFu);

    }

    // 流れる火の粉：発射方向に進みながら左右へ散
    for (int i = 0; i < 64; ++i) {
        unsigned int seed = FireHash((unsigned int)i * 1381u + 29u);
        float u = fmodf((float)(seed % 1000u) / 1000.0f + time * (0.009f + (i % 4) * 0.002f), 1.0f);
        float d = u * length;
        float spread = 19.0f + d * 0.11f;
        float side = ((float)((seed >> 10) % 2001u) / 1000.0f - 1.0f) * spread;
        float flicker = sinf(time * 0.31f + i * 2.1f) * 5.0f;
        float px = sx + dx * d + nx * (side + flicker);
        float py = sy + dy * d + ny * (side + flicker);
        int r = 2 + (int)((seed >> 22) % 5u);
        unsigned int color = (i % 3 == 0) ? 0xFFFAC3FFu :
            ((i % 3 == 1) ? 0xFFE85DFFu : 0xFFBC1EFFu);
        Novice::DrawEllipse((int)px + shakeX, (int)py + shakeY,
            r, r, 0.0f, color, kFillModeSolid);
    }

    // 地面(kGroundY)と炎の中心線が交差する位置に着弾炎を描画。
    if (dy > 0.001f) {
        float impactDistance = (kGroundY - sy) / dy;
        if (impactDistance >= 0.0f && impactDistance <= length) {
            float ix = sx + dx * impactDistance;
            int iy = (int)kGroundY;
            for (int i = 0; i < 12; ++i) {
                float angle = pi + pi * (float)i / 11.0f;
                float burst = 16.0f + (float)((i * 37 + breath.timer * 11) % 95);
                float px = ix + cosf(angle) * burst;
                float py = (float)iy + sinf(angle) * burst * 0.7f;
                int r = 3 + (i % 5);
                unsigned int color = i % 2 ? 0xFFDC36E0u : 0xFFF28EF0u;
                Novice::DrawEllipse((int)px + shakeX, (int)py + shakeY,
                    r, r, 0.0f, color, kFillModeSolid);
            }
            for (int i = 0; i < 3; ++i) {
                int rx = 18 + i * 17 + (breath.timer % 8);
                Novice::DrawEllipse((int)ix + shakeX, iy + shakeY,
                    rx, 8 + i * 3, 0.0f,
                    WithAlpha(0xFFB92000u, 130 - i * 20), kFillModeWireFrame);
            }
        }
    }
    Novice::ScreenPrintf(510, 105, "DRAGON BREATH!");
}

// maru.png (64x64) を加算合成で重ねるブレス専用の発光演出。
// 当たり判定や攻撃タイマーは変更せず、描画だけを追加する。
void DrawBreathGlow(const DragonBreath& breath, int maruTexture, int shakeX, int shakeY, bool triple = false) {
    if (maruTexture < 0) return; // 画像が読み込めなかった場合は描画しない
    if (breath.waitTimer > 0) return;
    if (breath.phase != BREATH_WARNING && breath.phase != BREATH_EXTEND &&
        breath.phase != BREATH_HOLD) return;

    // DrawSprite は左上座標なので、64x64の画像を中心基準で描画する。
    const float imageSize = 64.0f;
    const float sx = breath.startX + (float)shakeX;
    const float sy = breath.startY + (float)shakeY;
    const float flicker = 1.0f + 0.08f * sinf((float)breath.timer * 0.45f);

    Novice::SetBlendMode(kBlendModeAdd);

    if (breath.phase == BREATH_WARNING) {
        // 発射前は龍の口元に光を溜める。予告時間に応じて少しずつ強くする。
        float charge = (float)breath.timer / (float)kBreathWarningFrames;
        if (charge > 1.0f) charge = 1.0f;
        const float outerSize = (85.0f + 105.0f * charge) * flicker;
        const float innerSize = (30.0f + 42.0f * charge) * flicker;
        Novice::DrawSprite((int)(sx - outerSize * 0.5f), (int)(sy - outerSize * 0.5f),
            maruTexture, outerSize / imageSize, outerSize / imageSize, 0.0f,
            WithAlpha(0xFFB01600u, 42 + (int)(charge * 55.0f)));
        Novice::DrawSprite((int)(sx - innerSize * 0.5f), (int)(sy - innerSize * 0.5f),
            maruTexture, innerSize / imageSize, innerSize / imageSize, 0.0f,
            WithAlpha(0xFFDA3800u, 100 + (int)(charge * 95.0f)));
        Novice::DrawSprite((int)(sx - innerSize * 0.22f), (int)(sy - innerSize * 0.22f),
            maruTexture, innerSize * 0.44f / imageSize, innerSize * 0.44f / imageSize, 0.0f,
            WithAlpha(0xFFF6BF00u, 145 + (int)(charge * 100.0f)));
    }
    else {
        // ブレスに沿って光を重ねる。描画枚数を抑えるため36px間隔にする。
        float length = breath.length;
        if (length > kBreathLength) length = kBreathLength;
        for (float d = 0.0f; d <= length; d += (triple ? 54.0f : 36.0f)) {
            float cx = sx + breath.dirX * d;
            float cy = sy + breath.dirY * d;
            float spread = 14.0f + 0.07f * d;
            if (spread > 112.0f) spread = 112.0f;
            float outerSize = (spread * 2.5f + 38.0f) * flicker;
            float coreSize = (spread * 0.7f + 18.0f) * flicker;
            // 広く薄い金色の光
            Novice::DrawSprite((int)(cx - outerSize * 0.5f), (int)(cy - outerSize * 0.5f),
                maruTexture, outerSize / imageSize, outerSize / imageSize, 0.0f,
                WithAlpha(0xFFB01600u, 46));
            // 中心付近の明るい黄金色の発光
            Novice::DrawSprite((int)(cx - coreSize * 0.5f), (int)(cy - coreSize * 0.5f),
                maruTexture, coreSize / imageSize, coreSize / imageSize, 0.0f,
                WithAlpha(0xFFE86700u, 120));
            // 小さな黄白い芯を重ね、中心だけを強く光らせる。
            const float brightSize = coreSize * 0.48f;
            Novice::DrawSprite((int)(cx - brightSize * 0.5f), (int)(cy - brightSize * 0.5f),
                maruTexture, brightSize / imageSize, brightSize / imageSize, 0.0f,
                WithAlpha(0xFFF7C400u, 105));
        }
        // 龍の口元の強い発光
        const float mouthSize = 110.0f * flicker;
        Novice::DrawSprite((int)(sx - mouthSize * 0.5f), (int)(sy - mouthSize * 0.5f),
            maruTexture, mouthSize / imageSize, mouthSize / imageSize, 0.0f,
            WithAlpha(0xFFF4A300u, 195));
    }

    // 後続の画像やUIが加算合成にならないよう必ず元に戻す。
    Novice::SetBlendMode(kBlendModeNormal);
}

// 巨大魔力球用の発光。ブレスと同じ maru.png を加算合成で重ねる。
// 魔法陣の模様を隠さないよう、外側の光は薄く、中心は小さく明るくする。
// 呼び出し元で加算合成に切り替えてから描画する。
void DrawGiantOrbGlow(float cx, float cy, float radius, int maruTexture,
    float time, bool enhanced, bool reflected = false) {
    if (maruTexture < 0) return;
    // 現在のブレスと同じ64x64の画像を想定。サイズ変更時はここを調整。
    const float imageSize = 64.0f;
    const float pulse = 1.0f + 0.07f * sinf(time * 0.22f);
    const float strength = enhanced ? 1.25f : 1.0f;
    const float outerSize = radius * 3.6f * pulse * strength;
    const float middleSize = radius * 2.6f * pulse * strength;
    const float coreSize = radius * 0.95f * pulse;
    // 外側の広い青い光
    Novice::DrawSprite((int)(cx - outerSize * 0.5f), (int)(cy - outerSize * 0.5f),
        maruTexture, outerSize / imageSize, outerSize / imageSize, 0.0f,
        WithAlpha(reflected ? 0x1479FF00u : 0xFF9A1800u, enhanced ? 85 : 55));
    // 魔法陣を包む水色の光
    Novice::DrawSprite((int)(cx - middleSize * 0.5f), (int)(cy - middleSize * 0.5f),
        maruTexture, middleSize / imageSize, middleSize / imageSize, 0.0f,
        WithAlpha(reflected ? 0x42C6FF00u : 0xFFD34A00u, enhanced ? 115 : 80));
    // 中心の小さな青白い発光
    Novice::DrawSprite((int)(cx - coreSize * 0.5f), (int)(cy - coreSize * 0.5f),
        maruTexture, coreSize / imageSize, coreSize / imageSize, 0.0f,
        WithAlpha(reflected ? 0xD5F6FF00u : 0xFFF5C900u, enhanced ? 140 : 105));
}

// 雷の画像2枚を重ねて描画する。画像はどちらも128x1080。
// kaminari1: 半透明の雷本体 / kaminari2: 加算合成する明るい芯。
// x は雷の中心位置、bottomY は雷の下端。
void DrawImageLightning(int texture1, int texture2, float x, float bottomY, int timer) {
    if (timer <= 0) return;
    const float imageWidth = 128.0f;
    const float imageHeight = 1080.0f;
    const float scaleX = 1.4f;
    const float scaleY = 1.0f;
    const float width = imageWidth * scaleX;
    const float height = imageHeight * scaleY;
    const int left = (int)(x - width * 0.5f);
    const int top = (int)(bottomY - height);
    // 最初に強く光り、最後の数フレームで消える。
    const int alpha = timer < 7 ? timer * 255 / 7 : 255;
    const float flicker = 1.0f + 0.045f * sinf((float)timer * 3.7f);
    const int glowLeft = (int)(x - width * flicker * 0.5f);
    const int glowTop = (int)(bottomY - height);

    // 本体は通常合成。白い背景を残さず、元画像の透明度を活かす。
    Novice::SetBlendMode(kBlendModeNormal);
    if (texture1 >= 0) {
        Novice::DrawSprite(left, top, texture1, scaleX, scaleY, 0.0f,
            WithAlpha(0xFFE89CFFu, alpha));
    }
    // 白い芯を加算合成で重ねる。雷の中心座標を共通にしてずれを防ぐ。
    Novice::SetBlendMode(kBlendModeAdd);
    if (texture2 >= 0) {
        Novice::DrawSprite(glowLeft, glowTop, texture2,
            scaleX * flicker, scaleY, 0.0f, WithAlpha(0xFFEE9DFFu, alpha));
        // 少し広い発光層。画像を増やさず同じ素材を薄く重ねる。
        Novice::DrawSprite((int)(x - width * 0.77f), top, texture2,
            scaleX * 1.54f, scaleY, 0.0f,
            WithAlpha(0xFFB22B00u, alpha * 55 / 255));
    }
    Novice::SetBlendMode(kBlendModeNormal);
}

// 突進画像（500x120）を共通の中心と角度で描画する。
void DrawChargeImage(int texture, float cx, float cy, float angle, unsigned int color) {
    if (texture < 0) return;
    const float hw = kChargeWidth * 0.5f;
    const float hh = kChargeHeight * 0.5f;
    const float lx[4] = { -hw, hw, -hw, hw };
    const float ly[4] = { -hh, -hh, hh, hh };
    int x[4], y[4];
    for (int i = 0; i < 4; ++i) {
        x[i] = (int)roundf(cx + lx[i] * cosf(angle) - ly[i] * sinf(angle));
        y[i] = (int)roundf(cy + lx[i] * sinf(angle) + ly[i] * cosf(angle));
    }
    Novice::DrawQuad(x[0], y[0], x[1], y[1], x[2], y[2], x[3], y[3],
        0, 0, 500, 120, texture, color);
}

const char kWindowTitle[] = "LC1D_03_イシダ_ノリヒコ_タイトル";

// Windowsアプリでのエントリーポイント(main関数)
int WINAPI WinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPSTR, _In_ int) {

    // ライブラリの初期化
    Novice::Initialize(kWindowTitle, kWidth, kHeight);

    // ボス戦専用BGM（開発用）。音量は0.0f～1.0f。
    const int bossBgm = Novice::LoadAudio("./Resources/Devine-Fencer.mp3");
    const float kBossBgmVolume = 0.5f;
    int bossBgmVoice = -1;
    // 龍が横切った直後に再生する咆哮音（ループなし）
    const int dragonRoar = Novice::LoadAudio("./Resources/UMA_scream.mp3");
    const float kDragonRoarVolume = 0.8f;
    // ブレス発射音：複数のブレスで共通の再生ハンドルを使用する。
    const int dragonBreathSE = Novice::LoadAudio("./Resources/dragon_breath1.mp3");
    const float kDragonBreathVolume = 0.7f;
    int dragonBreathVoice = -1;
    bool wasBreathFiring = false;
    // 落雷の瞬間に再生する効果音（ループなし）
    const int lightningSE = Novice::LoadAudio("./Resources/small_explosion2.mp3");
    const float kLightningSEVolume = 0.5f;
    // 突進開始時に一度だけ再生する効果音。
    const int dragonRushSE = Novice::LoadAudio("./Resources/ryu_tosin.mp3");
    const float kDragonRushVolume = 0.6f;
    int dragonRushVoice = -1;
    bool wasDragonRushing = false;
    // しっぽの薙ぎ払い開始時に再生する拘束攻撃音。
    const int dragonBindSE = Novice::LoadAudio("./Resources/ryu_kousoku.mp3");
    const float kDragonBindVolume = 0.8f;
    int dragonBindVoice = -1;
    bool wasDragonBinding = false;

    // 動く背景の4枚の画像（ボス戦専用）
    const int bgTexture = Novice::LoadTexture("./Resources/haikei.png");
    // 地面画像（1920x1080、地面の上端は896px）
    const int groundTexture = Novice::LoadTexture("./Resources/jimen.png");
    const int moonTexture = Novice::LoadTexture("./Resources/tuki.png");

    float cloudScroll = 0.0f;
    float mistScroll = 0.0f;
    float backgroundTime = 0.0f;

    Controller::Initialize(); // ゲームパッドのデッドゾーンを初期化
    srand((unsigned int)time(nullptr)); // 攻撃順序を毎回ランダムにする
    // カウンター表示画像（実行ファイルの作業フォルダからの相対パス）
    const int parryTexture = Novice::LoadTexture("./Resources/PARRY.png");
    const int perfectTexture = Novice::LoadTexture("./Resources/PERFECT.png");
    const int breakTexture = Novice::LoadTexture("./Resources/BREAK.png");
    // ボス待機アニメーション：7680x1080の横4コマ画像を1枚のまま使用。
    // 各フレームは1920x1080。Resources/ryu.png に配置する。
    const int kBossIdleFrameCount = 4;
    const int kBossIdleFrameDuration = 10;
    const int kBossIdleFrameWidth = 450;
    const int kBossIdleFrameHeight = 1080;
    // 通常描画の倍率は変更せず、被攻撃判定だけ画像に合わせる。
    const float kBossIdleScaleX = 0.25f;
    const float kBossIdleDrawX = 1490.0f;
    const int bossIdleTexture = Novice::LoadTexture("./Resources/ryu.png");
    // 突進前：龍が青い炎へ変化する6コマ（450×1080）。
    const int chargePrepTexture = Novice::LoadTexture("./Resources/tosinmae.png");
    const int kChargePrepFrames = 6;
    const int kChargeGatherCount = 36;

    // プレイヤーの横並びスプライト（1コマ128x128）
    // しっぽの出現画像：256x256の横4コマ。
    const int tailTexture = Novice::LoadTexture("./Resources/sipo.png");
    const int kTailSpriteSize = 256;
    const int kTailSpriteFrames = 4;
    const int kTailSpriteFrameDuration = 4;
    // しっぽの攻撃画像：横512px、縦256pxの3コマ。
    const int tailAttackTexture = Novice::LoadTexture("./Resources/sipo2.png");
    const int kTailAttackWidth = 512;
    const int kTailAttackHeight = 256;
    const int kTailAttackFrames = 3;
    const int kTailAttackFrameDuration = 3;
    bool tailAttackFlip = false;
    const int playerIdleR = Novice::LoadTexture("./Resources/player_idel.png");
    const int playerIdleL = Novice::LoadTexture("./Resources/player_idel_L.png");
    const int playerRunR = Novice::LoadTexture("./Resources/Player_runR.png");
    const int playerRunL = Novice::LoadTexture("./Resources/Player_runL.png");
    // 鍔迫り合い専用画像（256x128、1コマ）。
    const int playerClashTexture = Novice::LoadTexture("./Resources/player_tubazeri.png");
    // 拘束専用：256×256の横4コマ。
    const int playerBoundTexture = Novice::LoadTexture("./Resources/ryu_kousoku.png");
    const int kBoundSpriteSize = 256;
    const int kBoundSpriteFrames = 4;
    const int kBoundSpriteDuration = 8;
    const int playerAttackL = Novice::LoadTexture("./Resources/player_attckL.png");
    const int playerAttackR = Novice::LoadTexture("./Resources/player_attckR.png");
    const int playerAttack2R = Novice::LoadTexture("./Resources/player_attck2R.png");
    const int playerAttack2L = Novice::LoadTexture("./Resources/player_attck2L.png");
    // 三段目の蹴り攻撃：256x128の横4コマ。
    const int playerAttack3R = Novice::LoadTexture("./Resources/player_keriR.png");
    const int playerAttack3L = Novice::LoadTexture("./Resources/player_keriL.png");
    // 攻撃画像は斬撃を含めて横256px、縦128pxの4コマ。
    const int kPlayerAttackWidth = 256;
    const int kPlayerAttackFrames = 4;
    const int kPlayerFrameSize = 128;
    const int kPlayerIdleFrames = 5;
    const int kPlayerRunFrames = 3;
    const int kPlayerIdleDuration = 10;
    const int kPlayerRunDuration = 6;
    const float kPlayerDrawScale = 1.0f; // 縦横同じ倍率で描画
    int playerAnimTimer = 0;
    bool playerRunning = false;
    const int dragonFlyTexture = Novice::LoadTexture("./Resources/ryu_toujou.png");
    int bossIntroTimer = kBossIntroFrames;
    int bossPhase = 1;
    int awakeningTimer = 0;
    // 最終撃破演出：実フレームで5秒間再生する。
    const int kDefeatFrames = 300;
    int defeatTimer = -1; // -1: 通常戦闘
    DragonCharge defeatCharge = {};
    bool defeatRushImage = false;
    int bossIdleTimer = 0;
    int giantGlowFrame = 0; // 魔力球の光を滑らかに脈動させる描画用タイマー
    int bossIdleFrame = 0; // 0～3の4コマを順番に再生
    //ブレンディングで利用するまるpng
    int maruTexture = Novice::LoadTexture("./Resources/maru.png");
    // 巨大魔力球の魔法陣（256x256）
    const int giantOrbTexture = Novice::LoadTexture("./Resources/kougeki1.png");
    // ブレス本体の円形描画を置き換える64x64画像
    int breathCircleTexture = Novice::LoadTexture("./Resources/maru2.png");

    // 突進本体と加算発光の画像（500x120）
    const int chargeTexture1 = Novice::LoadTexture("./Resources/tosin1.png");
    const int chargeTexture2 = Novice::LoadTexture("./Resources/tosin2.png");
    // 龍のダウン専用画像（横4コマ）
    const int dragonDownTexture = Novice::LoadTexture("./Resources/ryu_down.png");
    const int kDragonDownWidth = 1920;
    const int kDragonDownHeight = 500;
    const int kDragonDownGroundOffset = 32; // 地面への埋まりを防ぐため上にずらす量
    // ダウン画像と当たり判定で共通の左上座標を使う。
    const int dragonDownX = (kWidth - kDragonDownWidth) / 2;
    const int dragonDownY = (int)(kGroundY - kDragonDownHeight - kDragonDownGroundOffset);
    const int kDragonDownFrames = 4;
    const int kDragonDownFrameDuration = 8;

    // 雷の描画用画像（Resourcesフォルダに配置）
    const int lightningTexture1 = Novice::LoadTexture("./Resources/kaminari1.png");
    const int lightningTexture2 = Novice::LoadTexture("./Resources/kaminari2.png");
    // 突進と連動する3本（第二形態は4本）の落雷。位置は突進予告時に決定する。
    const int kRushLightningCount = 4; // 最大本数（第二形態）
    const int kPhase1LightningCount = 3;
    const int kRushLightningDuration = 18;
    const int kRushLightningInterval = 12;
    float lightningX[kRushLightningCount] = {};
    int lightningTimer[kRushLightningCount] = {};
    bool lightningHit[kRushLightningCount] = {};
    bool rushLightningReady = false;

    // キー入力結果を受け取る箱
    char keys[256] = { 0 };
    char preKeys[256] = { 0 };

    Scene currentScene = SCENE_TITLE; // 最初はタイトル画面
    int titleSelection = 0; // 0: GAME START、1: CREDITS
    Player player = {};
    Boss boss = {};
    Bullet bullets[kMaxBullets] = {};
    ResetBossBattle(player, boss, bullets);
    CounterEffect counterEffect = {};
    CounterTextEffect counterText = {};
    int counterCooldown = 0;
    int bossFlash = 0;
    int hitStopTimer = 0; // 残りヒットストップ時間（実フレーム）
    int slowTimer = 0;    // 残りスロー時間（実フレーム）
    float gameFrameAccumulator = 0.0f; // 0.25倍速でも更新を正しく間引くための蓄積値
    int shakeTimer = 0; // カウンター成功時の画面シェイク
    int shakeTotalFrames = kCounterShakeFrames;
    float shakeMaxPower = kCounterShakePower;
    int specialFlashTimer = 0; // ダッシュカウンター成功時の画面フラッシュ
    int specialImpactTimer = 0; // 強化弾がボスに命中したときの爆発
    float specialImpactX = 0.0f, specialImpactY = 0.0f;
    int shakeX = 0;
    int shakeY = 0;
    // ダッシュの状態と演出
    bool dashRequest = false;
    int dashTimer = 0;
    int dashDodgeEffect = 0; // ダッシュ回避成功の表示時間
    int dashCooldown = 0;
    float dashDirX = 0.0f;
    float dashDirY = 0.0f;
    DashWave dashWave = {};
    DashWave kickWave = {}; // 蹴りの衝撃波（演出専用）
    int kickWaveDirection = 1;
    DashAfterimage dashImages[kDashAfterimageCount] = {};
    int dashImageIndex = 0;
    int swordSwingTimer = 0; // 残り斬撃フレーム（ゲーム速度に合わせて進める）
    int swordComboStage = 1; // 通常攻撃の段数
    bool swordComboQueued = false; // 次の段の先行入力
    bool swordRequest = false; // スロー中の入力を取りこぼさない
    bool normalSwordRequest = false; // 通常攻撃の予約
    bool normalSwordActive = false; // カウンター成功後は通常攻撃判定を出さない
    bool swordHitBoss = false; // 1回の斬撃でボスへの命中は1回だけ
    int swordHitFlashTimer = 0; // 通常攻撃の命中確認用
    int counterWindowTimer = 0; // Hを押した後のジャスト判定残り時間
    bool counterArmed = false; // この攻撃入力でジャストカウンター可能か
    bool jumpRequest = false; // ヒットストップ中でもジャンプ入力を保持
    DragonBreath breath = {};
    DragonBreath breathSecond = {}; // 2本目のランダム方向ブレス
    DragonBreath breathThird = {}; // 第二形態限定の中央ブレス
    DragonCharge charge = {};
    WireAttack wire = {};
    int wireWait = 0; // 互換用（ワイヤーの自動発動には使わない）
    int nextAttackWait = kAttackWaitMin;
    int attackStreak = 0;
    int attackVariant = 0;
    int orbComboTimer = 0;
    int orbWave = 0;
    int tailRemaining = 0;
    int lastAttack = -1; // 0:通常弾 1:しっぽ 2:ブレス 3:突進
    bool attackInProgress = false;
    int wireEscapeEffect = 0;
    // 巨大魔力球のチャージ。0の攻撃枠でのみ発動する。
    int giantChargeTimer = 0;
    const int kGiantChargeFrames = 75;
    const float kGiantRadius = 62.0f;
    const int kGiantOrbCount = 5; // 同時に発射する魔力球の数
    const int kGiantHomingFrames = 30; // 発射後約0.5秒だけ追尾（60FPS想定）
    const float kGiantOrbSpeed = 8.0f;
    const int kGiantAppearFrames = 24; // 24Fかけて回転しながら拡大（描画のみ）
    const float kGiantHomingTurn = 0.035f; // 1フレームの方向補正率（小さいほど弱い追尾）

    // ウィンドウの×ボタンが押されるまでループ
    while (Novice::ProcessMessage() == 0) {
        // フレームの開始
        Novice::BeginFrame();
        ++giantGlowFrame;
        // 登場アニメーションは実フレームで更新。ヒットストップ中も止めない。
        for (int i = 0; i < kMaxBullets; ++i) {
            if (bullets[i].active && bullets[i].giant &&
                bullets[i].appearanceTimer < kGiantAppearFrames) {
                ++bullets[i].appearanceTimer;
            }
        }

        // キー入力を受け取る
        memcpy(preKeys, keys, 256);
        Novice::GetHitKeyStateAll(keys);
        // デバッグ用：ゲームパッド合成前のEnter入力を取得する。
        static bool debugEnterPrev = false;
        const bool debugEnter = keys[DIK_RETURN] && !debugEnterPrev;
        debugEnterPrev = keys[DIK_RETURN] != 0;
        static bool showHitboxes = false;
        if (keys[DIK_F1] && !preKeys[DIK_F1]) showHitboxes = !showHitboxes;

        // ゲームパッド入力を既存のキー操作に合成する。
        // キーボード操作を残したまま、既存の当たり判定・パリィ受付・シーン遷移を共用。
        Controller::Update();
        if (Controller::IsConnected()) {
            // Noviceのボタン番号はkPadButton.txtの対応表を使用する。0.3はコントローラーのでっとゾーン
            ////////////////////////////////////////////////////////////////////////////////////////////////////////
            ////////////////////////////////////////////////////////////////////////////////////////////////////////
            const bool left = Controller::IsDown(kPadButton2) || Controller::GetLeftStickX() < -0.10f;
            const bool right = Controller::IsDown(kPadButton3) || Controller::GetLeftStickX() > 0.10f;
            const bool upPad = Controller::IsDown(kPadButton0) || Controller::GetLeftStickY() < 0.10f;
            const bool downPad = Controller::IsDown(kPadButton1) || Controller::GetLeftStickY() > -0.10f;
            /////////////////////////////////////////////////////////////////////////////////////////////////////////
            /////////////////////////////////////////////////////////////////////////////////////////////////////////
            if (left) keys[DIK_A] = 1;
            if (right) keys[DIK_D] = 1;
            if (upPad) keys[DIK_W] = 1;
            if (downPad) keys[DIK_S] = 1;

            // Aボタンはシーンによって役割を変更する。
            switch (currentScene) {
            case SCENE_BOSS:
                if (Controller::IsDown(kPadButton10)) keys[DIK_SPACE] = 1; // A: ジャンプ
                break;
            case SCENE_TITLE:
            case SCENE_GAMEOVER:
            case SCENE_CLEAR:
            case SCENE_CREDITS:
                if (Controller::IsDown(kPadButton10)) keys[DIK_RETURN] = 1; // A: 決定
                break;
            default:
                break;
            }

            if (Controller::IsDown(kPadButton11)) keys[DIK_LSHIFT] = 1; // B: ダッシュ
            if (Controller::IsDown(kPadButton15)) keys[DIK_H] = 1; // R2: 剣
            if (Controller::IsDown(kPadButton14)) keys[DIK_LSHIFT] = 1; // L2: ダッシュ
            if (Controller::IsDown(kPadButton4)) keys[DIK_RETURN] = 1; // START: 決定
            if (Controller::IsDown(kPadButton5)) keys[DIK_ESCAPE] = 1; // BACK: 終了
        }

        // 落雷は突進攻撃の一部。毎フレーム表示時間を減らす。
        for (int i = 0; i < kRushLightningCount; ++i) {
            if (lightningTimer[i] > 0) --lightningTimer[i];
        }
        if (currentScene != SCENE_BOSS) {
            for (int i = 0; i < kRushLightningCount; ++i) lightningTimer[i] = 0;
            rushLightningReady = false;
        }

        // 更新処理と描画処理の両方から参照するため、このスコープで宣言する。
        bool justWindow = false;

        ///
        /// ↓更新処理ここから
        ///

        // Enterキーを押した瞬間だけシーンを切り替える
        bool enter = preKeys[DIK_RETURN] == 0 && keys[DIK_RETURN] != 0;
        bool up = preKeys[DIK_W] == 0 && keys[DIK_W] != 0;
        bool down = preKeys[DIK_S] == 0 && keys[DIK_S] != 0;

        // デバッグ用：ボス戦でEnterを押すと最終撃破へ進む。
        const bool debugKillBoss = currentScene == SCENE_BOSS && defeatTimer < 0 && debugEnter;
        if (debugKillBoss) {
            bossPhase = 2;
            boss.hp = 0;
            bossIntroTimer = kBossIntroFrames;
            awakeningTimer = 0;
        }

        if (currentScene == SCENE_TITLE) {
            // W/Sキーでタイトルのボタンを選択
            if (up || down) titleSelection = 1 - titleSelection;
            if (enter) {
                if (titleSelection == 0) {
                    ResetBossBattle(player, boss, bullets);
                    playerAnimTimer = 0;
                    playerRunning = false;
                    counterEffect = {};
                    counterText = {};
                    counterCooldown = 0;
                    bossFlash = 0;
                    hitStopTimer = 0;
                    slowTimer = 0;
                    gameFrameAccumulator = 0.0f;
                    shakeTimer = 0;
                    shakeTotalFrames = kCounterShakeFrames;
                    shakeMaxPower = kCounterShakePower;
                    specialFlashTimer = 0;
                    specialImpactTimer = 0;
                    shakeX = shakeY = 0;
                    dashRequest = false;
                    jumpRequest = false;
                    dashTimer = 0;
                    dashDodgeEffect = 0;
                    dashCooldown = 0;
                    dashDirX = dashDirY = 0.0f;
                    dashWave = {};
                    kickWave = {};
                    for (int i = 0; i < kDashAfterimageCount; ++i) dashImages[i] = {};
                    dashImageIndex = 0;
                    swordSwingTimer = 0;
                    swordRequest = false;
                    normalSwordRequest = false;
                    normalSwordActive = false;
                    swordComboQueued = false;
                    swordComboStage = 1;
                    swordHitBoss = false;
                    swordHitFlashTimer = 0;
                    counterWindowTimer = 0;
                    counterArmed = false;
                    breath = {};
                    breathSecond = {};
                    breathThird = {};
                    charge = {};
                    rushLightningReady = false;
                    for (int i = 0; i < kRushLightningCount; ++i) {
                        lightningTimer[i] = 0;
                        lightningHit[i] = false;
                    }
                    wire = {};
                    wireWait = 0;
                    nextAttackWait = kAttackWaitMin;
                    attackStreak = 0;
                    attackVariant = 0;
                    orbComboTimer = 0;
                    orbWave = 0;
                    tailRemaining = 0;
                    lastAttack = -1;
                    attackInProgress = false;
                    wireEscapeEffect = 0;
                    giantChargeTimer = 0;
                    // 戦闘開始・リトライ時に登場演出を初期化する。
                    bossIntroTimer = 0;
                    bossPhase = 1;
                    awakeningTimer = 0;
                    defeatTimer = -1;
                    defeatCharge = {};
                    defeatRushImage = false;
                    bossIdleTimer = 0;
                    bossIdleFrame = 0;
                    currentScene = SCENE_BOSS;
                }
                else currentScene = SCENE_CREDITS;
            }
        }
        else if (currentScene == SCENE_BOSS && bossIntroTimer < kBossIntroFrames) {
            // 登場中は戦闘更新を行わない。背景と待機アニメーションは描画側で進む。
            ++bossIntroTimer;
            // 横切り演出が終了した瞬間に一度だけ咆哮を再生する。
            if (bossIntroTimer == kDragonFlyFrames && dragonRoar >= 0) {
                Novice::PlayAudio(dragonRoar, false, kDragonRoarVolume);
            }
        }
        else if (currentScene == SCENE_BOSS && defeatTimer >= 0) {
            // 攻撃・入力・被弾を停止し、空中のプレイヤーだけ自然に着地させる。
            ++defeatTimer;
            player.velocityY += kGravity;
            player.y += player.velocityY;
            if (player.y >= kGroundY - kPlayerHeight) {
                player.y = kGroundY - kPlayerHeight;
                player.velocityY = 0.0f;
                player.onGround = true;
            }
            ++playerAnimTimer;
            if (defeatTimer >= kDefeatFrames) currentScene = SCENE_CLEAR;
        }
        else if (currentScene == SCENE_BOSS && awakeningTimer > 0) {
            // 覚醒中は戦闘を停止し、HPを徐々に回復する。
            --awakeningTimer;
            boss.hp = kBossPhase2MaxHP * (kAwakeningFrames - awakeningTimer) / kAwakeningFrames;
        }
        else if (currentScene == SCENE_BOSS) {
            if (!debugKillBoss) {
                // 演出はヒットストップ・スロー中も実時間で進める
                if (player.invincibleTimer > 0) --player.invincibleTimer;
                if (dashCooldown > 0) --dashCooldown;
                if (dashDodgeEffect > 0) --dashDodgeEffect;
                if (dashWave.timer > 0) --dashWave.timer;
                if (kickWave.timer > 0) --kickWave.timer;
                for (int i = 0; i < kDashAfterimageCount; ++i) {
                    if (dashImages[i].timer > 0) --dashImages[i].timer;
                }
                if (counterCooldown > 0) --counterCooldown;
                // H（R2）の通常攻撃とカウンターを統合。連打で斬撃を上書きしない。
                if (keys[DIK_H] && !preKeys[DIK_H] && wire.phase != WIRE_BOUND && wire.phase != WIRE_CLASH &&
                    swordSwingTimer > 0 && normalSwordActive && swordComboStage < 3) {
                    swordComboQueued = true; // 一段目・二段目の途中で次の攻撃を予約
                }
                if (keys[DIK_H] && !preKeys[DIK_H] && wire.phase != WIRE_BOUND && wire.phase != WIRE_CLASH &&
                    !swordRequest && swordSwingTimer == 0 && counterCooldown == 0) {
                    swordComboStage = 1;
                    swordComboQueued = false;
                    swordRequest = true;
                    normalSwordRequest = true;
                    counterArmed = true;
                    counterWindowTimer = kJustCounterWindow;
                    counterCooldown = kCounterRetryCooldown;
                }
                if (counterEffect.timer > 0) --counterEffect.timer;
                if (counterText.timer > 0) --counterText.timer;
                if (bossFlash > 0) --bossFlash;
                if (swordHitFlashTimer > 0) --swordHitFlashTimer;
                if (shakeTimer > 0) --shakeTimer;
                if (specialFlashTimer > 0) --specialFlashTimer;
                if (specialImpactTimer > 0) --specialImpactTimer;
                if (wireEscapeEffect > 0) --wireEscapeEffect;
                if (wire.flashTimer > 0) --wire.flashTimer;
                if (charge.hitFlash > 0) --charge.hitFlash;
                if (charge.dustTimer > 0) --charge.dustTimer;
                if (charge.downHitFlash > 0) --charge.downHitFlash;

                // 攻撃が完全に終わるまで次の攻撃を選ばない。
                // 反射された通常弾も消えるまで待つので攻撃が重ならない。
                bool bulletRemaining = false;
                for (int i = 0; i < kMaxBullets; ++i) {
                    if (bullets[i].active) { bulletRemaining = true; break; }
                }
                // 魔力球からブレスへの派生は最大1回。拘束・ダウンとは重ねない。
                bool comboBreath = false;
                if (orbComboTimer > 0 && --orbComboTimer == 0 && bulletRemaining &&
                    wire.phase == WIRE_IDLE && charge.phase == CHARGE_IDLE &&
                    breath.phase == BREATH_IDLE && breathSecond.phase == BREATH_IDLE && breathThird.phase == BREATH_IDLE) {
                    comboBreath = true;
                }
                const bool bossBusy = wire.phase != WIRE_IDLE ||
                    breath.phase != BREATH_IDLE || breathSecond.phase != BREATH_IDLE || breathThird.phase != BREATH_IDLE || charge.phase != CHARGE_IDLE || bulletRemaining || giantChargeTimer > 0;
                if (bossBusy && !comboBreath) {
                    attackInProgress = true;
                }
                else if (attackInProgress && !comboBreath) {
                    attackInProgress = false;
                    orbComboTimer = 0;
                    nextAttackWait = bossPhase == 2 ? 25 + rand() % 26 : kAttackWaitMin + rand() % kAttackWaitRandom;
                }
                else if (nextAttackWait > 0 && !comboBreath) {
                    --nextAttackWait;
                }
                else {
                    // 直前と同じ攻撃は選ばない。4種類をランダムに切り替える。
                    // 距離・空中状態・HPで重みを変更する。3連続は禁止。
                    float distance = boss.x - (player.x + kPlayerHalfWidth);
                    int weights[4] = { 25, 15, 20, 40 };
                    if (distance > 900.0f) { weights[0] = 45; weights[1] = 10; weights[2] = 30; weights[3] = 15; }
                    else if (distance < 350.0f) { weights[0] = 15; weights[1] = 45; weights[2] = 20; weights[3] = 20; }
                    if (!player.onGround) weights[3] += 15;
                    if (boss.hp <= 300) { weights[2] += 10; weights[3] += 10; }
                    if (attackStreak >= 2 && lastAttack >= 0) weights[lastAttack] = 0;
                    int total = 0;
                    for (int i = 0;i < 4;++i) total += weights[i];
                    int roll = rand() % total;
                    int choice = 0;
                    while (choice < 3 && roll >= weights[choice]) { roll -= weights[choice]; ++choice; }
                    if (comboBreath) choice = 2;
                    attackStreak = choice == lastAttack ? attackStreak + 1 : 1;
                    lastAttack = choice;
                    attackVariant = rand() % (bossPhase == 2 || boss.hp <= 700 ? 3 : 2);
                    attackInProgress = true;
                    if (choice == 3) {
                        // 毎回ランダムな角度で左画面外から突進する（約-18～+18度）。
                        // プレイヤーの予告開始時の位置を通る軌道に固定する。
                        charge = {};
                        charge.phase = CHARGE_WARNING;
                        // 画面の地面に3か所（第二形態は4か所）の着弾位置をランダム決定。
                        // 互いに近すぎる位置を避けて回避できる隙間を作る。
                        for (int i = 0; i < (bossPhase == 2 ? kRushLightningCount : kPhase1LightningCount); ++i) {
                            float candidate = 170.0f;
                            for (int attempt = 0; attempt < 30; ++attempt) {
                                candidate = 170.0f + (float)(rand() % (kWidth - 340));
                                bool separated = true;
                                for (int j = 0; j < i; ++j) {
                                    if (fabsf(candidate - lightningX[j]) < 230.0f) separated = false;
                                }
                                if (separated) break;
                            }
                            lightningX[i] = candidate;
                            lightningTimer[i] = 0;
                            lightningHit[i] = false;
                        }
                        rushLightningReady = true;
                        const float degrees = attackVariant == 0 ? 0.0f : (float)(rand() % 37 - 18);
                        charge.angle = degrees * 3.14159265f / 180.0f + (attackVariant == 2 ? 3.14159265f : 0.0f);
                        charge.vx = cosf(charge.angle) * kChargeSpeed;
                        charge.vy = sinf(charge.angle) * kChargeSpeed;
                        charge.targetY = player.y + kPlayerHalfHeight;
                        charge.x = charge.vx > 0.0f ? -(kChargeWidth + 30.0f) : kWidth + 30.0f;
                        // プレイヤーのX位置で指定した高さになるよう、開始位置を逆算。
                        charge.y = charge.targetY - kChargeHeight * 0.5f
                            - (player.x + kPlayerHalfWidth - charge.x) * (charge.vy / charge.vx);
                    }
                    else if (choice == 1) {
                        wire = {};
                        tailRemaining = attackVariant;
                        wire.phase = WIRE_WARNING;
                        wire.timer = 0;
                        // 予告開始時のプレイヤーの真下を出現地点として固定する。
                        wire.groundX = player.x + kPlayerHalfWidth;
                        wire.groundY = kGroundY + 16.0f;
                        wire.targetX = player.x + kPlayerHalfWidth;
                        wire.targetY = player.y + kPlayerHalfHeight;
                    }
                    else if (choice == 2) {
                        // ブレスを画面上部の左右から2本、第二形態は中央を加えた3本を発射する。
                        // それぞれ地面のランダムな位置を狙い、予告開始時に着弾位置を固定する。
                        const float breathStartY = 70.0f;
                        const float breathStartLeftX = 110.0f;
                        const float breathStartRightX = (float)kWidth - 110.0f;
                        const int targetMargin = 160;
                        const int targetRange = kWidth - targetMargin * 2;
                        const float firstTargetX = (float)(targetMargin + rand() % targetRange);
                        float secondTargetX = (float)(targetMargin + rand() % targetRange);
                        // 2本の着弾地点が近すぎる場合は再抽選する。
                        for (int retry = 0; retry < 12 && fabsf(secondTargetX - firstTargetX) < 280.0f; ++retry) {
                            secondTargetX = (float)(targetMargin + rand() % targetRange);
                        }
                        float thirdTargetX = 0.0f;
                        if (bossPhase == 2) {
                            thirdTargetX = (float)(targetMargin + rand() % targetRange);
                            // 左右の着弾点から離れた位置を選ぶ。
                            for (int retry = 0; retry < 30 &&
                                (fabsf(thirdTargetX - firstTargetX) < 280.0f ||
                                    fabsf(thirdTargetX - secondTargetX) < 280.0f); ++retry) {
                                thirdTargetX = (float)(targetMargin + rand() % targetRange);
                            }
                        }
                        for (int i = 0; i < (bossPhase == 2 ? 3 : 2); ++i) {
                            DragonBreath& currentBreath = (i == 0) ? breath : (i == 1 ? breathSecond : breathThird);
                            currentBreath = {};
                            currentBreath.phase = BREATH_WARNING;
                            currentBreath.waitTimer = (attackVariant != 0) ? i * 55 : 0;
                            if (comboBreath && bossPhase == 1 && i == 1) { currentBreath.phase = BREATH_IDLE; continue; }
                            currentBreath.startX = (i == 0) ? breathStartLeftX : (i == 1 ? breathStartRightX : kWidth * 0.5f);
                            currentBreath.startY = breathStartY;
                            const float targetX = (i == 0) ? firstTargetX : (i == 1 ? secondTargetX : thirdTargetX);
                            const float targetY = kGroundY;
                            const float dx = targetX - currentBreath.startX;
                            const float dy = targetY - currentBreath.startY;
                            float dist = sqrtf(dx * dx + dy * dy);
                            if (dist < 0.001f) dist = 1.0f;
                            currentBreath.dirX = dx / dist;
                            currentBreath.dirY = dy / dist;
                        }
                    }
                    else {
                        // 通常弾の代わりに、巨大魔力球の溜め攻撃を開始する。
                        giantChargeTimer = 1;
                        orbWave = 0;
                    }
                }

                // 巨大魔力球：チャージ後に5個同時発射する。
                // 発射方向を扇状にずらし、最初の30ゲームフレームだけ緩やかに追尾する。
                if (giantChargeTimer > 0) {
                    ++giantChargeTimer;
                    if (giantChargeTimer >= kGiantChargeFrames) {
                        const bool stagger = attackVariant == 1;
                        const int waveCount = stagger ? (orbWave == 0 ? 2 : 3) : kGiantOrbCount;
                        giantChargeTimer = (stagger && orbWave == 0) ? kGiantChargeFrames - 42 : 0;
                        ++orbWave;
                        if (giantChargeTimer == 0 && (bossPhase == 2 || boss.hp <= 700) && rand() % 100 < (bossPhase == 2 ? 65 : boss.hp <= 300 ? 45 : 25)) orbComboTimer = 45;
                        const float sx = boss.x + kDragonMouthOffsetX;
                        const float sy = boss.y + kDragonMouthY;
                        const float dx = player.x + kPlayerHalfWidth - sx;
                        const float dy = player.y + kPlayerHalfHeight - sy;
                        const float baseAngle = atan2f(dy, dx);
                        int spawned = 0;
                        for (int i = 0; i < kMaxBullets && spawned < waveCount; ++i) {
                            if (bullets[i].active) continue;
                            // 5発を約±24度の扇形に発射。出現位置も少しずらして重なりを減らす。
                            const float offset = (float)(spawned - 2);
                            const float angle = baseAngle + offset * 0.21f;
                            const float vx = cosf(angle) * kGiantOrbSpeed;
                            const float vy = sinf(angle) * kGiantOrbSpeed;
                            bullets[i] = {};
                            bullets[i].x = sx + cosf(baseAngle + 1.5707963f) * offset * 22.0f;
                            bullets[i].y = sy + sinf(baseAngle + 1.5707963f) * offset * 22.0f;
                            if (attackVariant == 2) {
                                bullets[i].x = 180.0f + spawned * 300.0f;
                                bullets[i].y = 80.0f;
                            }
                            bullets[i].vx = vx;
                            bullets[i].vy = vy;
                            if (attackVariant == 2) { bullets[i].vx = 0.0f; bullets[i].vy = kGiantOrbSpeed; }
                            bullets[i].active = true;
                            bullets[i].giant = true;
                            bullets[i].reflectLevel = 0;
                            bullets[i].homingTimer = kGiantHomingFrames;
                            bullets[i].appearanceTimer = 0;
                            ++spawned;
                        }
                    }
                }

                // 龍の画面外突進。実フレーム更新で予告時間を安定させる。
                if (charge.phase == CHARGE_WARNING) {
                    if (++charge.timer >= kChargeWarningFrames) {
                        charge.phase = CHARGE_LEAVE;
                        charge.timer = 0;
                    }
                }
                else if (charge.phase == CHARGE_LEAVE) {
                    if (++charge.timer >= kChargeLeaveFrames) {
                        charge.phase = CHARGE_RUSH;
                        charge.timer = 0;
                        charge.x = charge.vx > 0.0f ? -(kChargeWidth + 30.0f) : kWidth + 30.0f;
                        // 開始位置は予告時に決めた斜めの軌道を維持する。
                    }
                }
                else if (charge.phase == CHARGE_RUSH) {
                    ++charge.timer;
                    // 突進開始とともに、3本（第二形態は4本）の落雷を12F間隔で落とす。
                    if (rushLightningReady) {
                        for (int i = 0; i < (bossPhase == 2 ? kRushLightningCount : kPhase1LightningCount); ++i) {
                            if (charge.timer == 1 + i * kRushLightningInterval) {
                                lightningTimer[i] = kRushLightningDuration;
                                // 雷が1本落ちるごとに一度だけ効果音を鳴らす。
                                if (lightningSE >= 0) {
                                    Novice::PlayAudio(lightningSE, false, kLightningSEVolume);
                                }
                            }
                            // 雷は地面付近でのみ当たり判定を持つ。
                            if (lightningTimer[i] > 0 && !lightningHit[i] && dashTimer <= 0 &&
                                IsHit(player.x, player.y, kPlayerWidth, kPlayerHeight,
                                    lightningX[i] - 42.0f, kGroundY - 190.0f, 84.0f, 190.0f)) {
                                lightningHit[i] = true;
                                charge.hitFlash = 16; // 落雷の被弾演出
                                DamagePlayer(player, kLightningDamage[bossPhase - 1]);
                            }
                        }
                    }
                    const float previousX = charge.x;
                    const float previousY = charge.y;
                    charge.x += charge.vx;
                    charge.y += charge.vy;
                    // 斜め移動でも高速すり抜けを防ぐため4分割で判定する。
                    bool chargeHit = false;
                    for (int step = 1; step <= 4; ++step) {
                        float t = (float)step / 4.0f;
                        float hitX = previousX + charge.vx * t;
                        float hitY = previousY + charge.vy * t;
                        if (RotatedChargeHit(hitX, hitY, charge.angle, player)) {
                            chargeHit = true;
                            break;
                        }
                    }
                    if (!charge.hitOnce && chargeHit) {
                        charge.hitOnce = true;
                        // 突進へのジャストパリィはダッシュ回避より優先する。
                        // Hを押してからの受付時間内に接触すると成功。
                        if ((counterArmed && counterWindowTimer > 0)) {
                            charge.phase = CHARGE_FALL;
                            charge.timer = 0;
                            charge.fallVelocityY = -9.0f; // 一度上に弾かれてから墜落
                            charge.fallSpin = charge.angle;
                            charge.hitFlash = 18;
                            counterEffect = { player.x + kPlayerHalfWidth, player.y + kPlayerHalfHeight, 30, true };
                            StartCounterText(counterText, COUNTER_TEXT_BREAK,
                                player.x + kPlayerHalfWidth, player.y - 48.0f);
                            hitStopTimer = kDashCounterHitStopFrames;
                            slowTimer = kDashCounterSlowFrames;
                            shakeTotalFrames = kDashCounterShakeFrames;
                            shakeMaxPower = kDashCounterShakePower;
                            shakeTimer = shakeTotalFrames;
                            gameFrameAccumulator = 0.0f;
                            counterArmed = false;
                            counterWindowTimer = 0;
                            counterCooldown = 0;
                            swordSwingTimer = kSwordSwingFrames;
                            swordRequest = false;
                            normalSwordRequest = false;
                            normalSwordActive = false;
                            swordComboQueued = false;
                            swordComboStage = 1;
                        }
                        else if (dashTimer > 0) {
                            dashDodgeEffect = 20;
                        }
                        else {
                            // 突進を回避・カウンターできなかった場合にダメージ。
                            DamagePlayer(player, kChargeDamage[bossPhase - 1]);
                            charge.hitFlash = 20;
                        }
                    }
                    if (charge.phase == CHARGE_RUSH && ((charge.vx > 0.0f && charge.x > kWidth + 30.0f) ||
                        (charge.vx < 0.0f && charge.x < -kChargeWidth - 30.0f) || charge.y > kHeight + kChargeHeight + 100.0f ||
                        charge.y < -kChargeHeight - 350.0f)) {
                        charge.phase = CHARGE_RECOVERY;
                        charge.timer = 0;
                    }
                }
                else if (charge.phase == CHARGE_FALL) {
                    // パリィされた龍は勢いを失u
                    ++charge.timer;
                    charge.fallVelocityY += kChargeFallGravity;
                    charge.y += charge.fallVelocityY;
                    charge.x += charge.vx * 0.12f; // 慣性で少しだけ前進
                    charge.fallSpin += 0.13f;
                    if (charge.x > kWidth - kChargeWidth) charge.x = kWidth - kChargeWidth;
                    if (charge.x < 0.0f) charge.x = 0.0f;
                    if (charge.y >= kGroundY - kChargeHeight) {
                        charge.y = kGroundY - kChargeHeight;
                        charge.phase = CHARGE_DOWN;
                        charge.timer = 0;
                        charge.fallVelocityY = 0.0f;
                        charge.fallSpin = 0.0f;
                        charge.dustTimer = 36;
                        shakeTotalFrames = 20;
                        shakeMaxPower = 19.0f;
                        shakeTimer = 20;
                    }
                }
                else if (charge.phase == CHARGE_DOWN) {
                    // ダウン中は他の攻撃を出さず、240実フレーム追撃可能。
                    if (++charge.timer >= kChargeDownFrames) {
                        charge.phase = CHARGE_GETUP;
                        charge.timer = 0;
                    }
                }
                else if (charge.phase == CHARGE_GETUP) {
                    // 起き上がりの間も新しい攻撃を禁止。
                    if (++charge.timer >= kChargeGetupFrames) {
                        charge.phase = CHARGE_RECOVERY;
                        charge.timer = 0;
                    }
                }
                else if (charge.phase == CHARGE_RECOVERY) {
                    if (++charge.timer >= kChargeRecoveryFrames) {
                        charge.phase = CHARGE_IDLE;
                        charge.timer = 0;
                    }
                }

                // 最大3本のブレスをそれぞれ更新し、当たり判定も個別に計算する。
                for (int breathIndex = 0; breathIndex < 3; ++breathIndex) {
                    DragonBreath& currentBreath = (breathIndex == 0) ? breath : (breathIndex == 1 ? breathSecond : breathThird);
                    // 龍ブレスは予告開始時のランダムな位置に向けて照準を固定する。
                    // 発射後にプレイヤーを追尾しないため、ジャンプや空中ダッシュで回避できる。
                    if (currentBreath.waitTimer > 0) { --currentBreath.waitTimer; continue; }
                    if (currentBreath.hitFlash > 0) --currentBreath.hitFlash;
                    if (currentBreath.hitCooldown > 0) --currentBreath.hitCooldown;
                    if (currentBreath.phase == BREATH_WARNING) {
                        if (++currentBreath.timer >= kBreathWarningFrames) {
                            currentBreath.phase = BREATH_EXTEND;
                            currentBreath.timer = 0;
                        }
                    }
                    else if (currentBreath.phase == BREATH_EXTEND) {
                        ++currentBreath.timer;
                        float progress = (float)currentBreath.timer / (float)kBreathExtendFrames;
                        if (progress > 1.0f) progress = 1.0f;
                        currentBreath.length = kBreathLength * progress;
                        if (currentBreath.timer >= kBreathExtendFrames) {
                            currentBreath.phase = BREATH_HOLD;
                            currentBreath.timer = 0;
                            currentBreath.length = kBreathLength;
                        }
                    }
                    else if (currentBreath.phase == BREATH_HOLD) {
                        if (++currentBreath.timer >= kBreathHoldFrames) {
                            currentBreath.phase = BREATH_RECOVERY;
                            currentBreath.timer = 0;
                        }
                    }
                    else if (currentBreath.phase == BREATH_RECOVERY) {
                        if (++currentBreath.timer >= kBreathRecoveryFrames) {
                            currentBreath.phase = BREATH_IDLE;
                            currentBreath.timer = 0;
                        }
                    }
                    // 当たり判定：プレイヤー中心とブレス線分の最短距離で判定。
                    // ブレスの被弾時は共通の無敵時間を適用する。
                    if ((currentBreath.phase == BREATH_EXTEND || currentBreath.phase == BREATH_HOLD) &&
                        currentBreath.hitCooldown == 0 && currentBreath.length > 0.0f) {
                        float px = player.x + kPlayerHalfWidth - currentBreath.startX;
                        float py = player.y + kPlayerHalfHeight - currentBreath.startY;
                        float along = px * currentBreath.dirX + py * currentBreath.dirY;
                        if (along < 0.0f) along = 0.0f;
                        if (along > currentBreath.length) along = currentBreath.length;
                        float nearX = currentBreath.startX + currentBreath.dirX * along;
                        float nearY = currentBreath.startY + currentBreath.dirY * along;
                        float diffX = player.x + kPlayerHalfWidth - nearX;
                        float diffY = player.y + kPlayerHalfHeight - nearY;
                        const float hitRadius = kBreathRadius + 22.0f;
                        if (diffX * diffX + diffY * diffY <= hitRadius * hitRadius && dashTimer > 0) {
                            dashDodgeEffect = 20; // ブレスをダッシュで回避
                            currentBreath.hitCooldown = 12;
                        }
                        else if (diffX * diffX + diffY * diffY <= hitRadius * hitRadius) {
                            DamagePlayer(player, kBreathDamage[bossPhase - 1]);
                            currentBreath.hitFlash = 14;
                            currentBreath.hitCooldown = 45;
                        }
                    }

                }

                // しっぽは演出中も実フレームで進める）。
                // 拘束範囲は予告開始時の地面位置に固定する。
                if (wire.phase == WIRE_WARNING) {
                    if (++wire.timer >= kWireWarningFrames - 1) {
                        wire.phase = WIRE_FLYING;
                        wire.timer = 0;
                        tailAttackFlip = player.x + kPlayerHalfWidth > wire.groundX;
                        // 龍のしっぽは予告矩形の中央へ伸びる。
                        wire.x = wire.groundX;
                        wire.y = kGroundY - kWireAreaHeight;
                        wire.targetX = wire.groundX;
                        wire.targetY = kGroundY - kWireAreaHeight;
                        float dx = wire.targetX - wire.x;
                        float dy = wire.targetY - wire.y;
                        float len = sqrtf(dx * dx + dy * dy);
                        if (len < 0.001f) len = 1.0f;
                        wire.vx = dx / len * kWireSpeed;
                        wire.vy = dy / len * kWireSpeed;
                    }
                }
                else if (wire.phase == WIRE_FLYING) {
                    ++wire.timer;
                    // 予告矩形とプレイヤーの矩形が重なっていれば拘束対象にする。
                    // 発動直後の1回だけ判定し、範囲外へ逃げたプレイヤーは追尾しない。
                    bool caught = wire.timer == kTailGrabFrame && IsHit(player.x, player.y, kPlayerWidth, kPlayerHeight,
                        wire.groundX - kWireAreaWidth * 0.5f, kGroundY - kWireAreaHeight,
                        kWireAreaWidth, kWireAreaHeight);
                    // 予告中に伸びきった尾で捕獲する。
                    wire.x = wire.groundX;
                    wire.y = wire.targetY;
                    if (caught) {
                        wire.x = player.x + kPlayerHalfWidth;
                        wire.y = player.y + kPlayerHalfHeight;
                    }
                    if (caught && ((counterArmed && counterWindowTimer > 0))) {
                        // パリィではなく鍔迫り合いへ移行する。
                        wire.phase = WIRE_CLASH;
                        wire.timer = 0;
                        wire.clashPower = 0;
                        player.velocityY = 0.0f;
                        dashTimer = 0;
                        dashRequest = jumpRequest = false;
                        swordRequest = normalSwordRequest = normalSwordActive = false;
                        swordComboQueued = false;
                        swordComboStage = 1;
                        swordSwingTimer = 0;
                        counterArmed = false;
                        counterWindowTimer = 0;
                        playerRunning = false;
                    }
                    else if (caught && dashTimer > 0) {
                        // ダッシュ中はしっぽを回避、拘束されない。
                        dashDodgeEffect = 20;
                        wire.phase = WIRE_RECOVERY;
                        wire.timer = 0;
                        wire.flashTimer = 12;
                    }
                    else if (caught && player.invincibleTimer > 0) {
                        wire.phase = WIRE_RECOVERY;
                        wire.timer = 0;
                    }
                    else if (caught) {
                        DamagePlayer(player, kWireDamage[bossPhase - 1]);
                        wire.phase = WIRE_BOUND;
                        wire.timer = 0;
                        wire.x = player.x + kPlayerHalfWidth;
                        wire.y = player.y + kPlayerHalfHeight;
                        player.velocityY = 0.0f;
                        dashTimer = 0;
                        dashRequest = false;
                        jumpRequest = false;
                        swordRequest = normalSwordRequest = normalSwordActive = false;
                        swordComboQueued = false;
                        swordComboStage = 1;
                        swordSwingTimer = 0;
                        counterArmed = false;
                        counterWindowTimer = 0;
                    }
                    else if (wire.timer >= kTailGrabFrame + 8 || wire.x < -40 || wire.x > kWidth + 40 ||
                        wire.y < -40 || wire.y > kHeight + 40) {
                        wire.phase = WIRE_RECOVERY;
                        wire.timer = 0;
                    }
                }
                else if (wire.phase == WIRE_CLASH) {
                    ++wire.timer;
                    // 押した瞬間だけ加算。押しっぱなしでは増えない。
                    if (keys[DIK_H] && !preKeys[DIK_H]) wire.clashPower += bossPhase == 2 ? 8 : 10;
                    if (wire.timer % 15 == 0 && wire.clashPower > 0) --wire.clashPower;
                    wire.x = player.x + kPlayerHalfWidth + player.direction * 30.0f;
                    wire.y = player.y + 10.0f;
                    if (wire.clashPower >= kClashGoal) {
                        wire.phase = WIRE_RECOVERY;
                        wire.timer = 0;
                        wire.escaped = true;
                        wireEscapeEffect = 30;
                        counterCooldown = 0;
                        counterEffect = { wire.x, wire.y, 30, true };
                        boss.hp -= 50;
                        if (boss.hp < 0) boss.hp = 0;
                        bossFlash = 15;
                        shakeTimer = shakeTotalFrames = 12;
                        shakeMaxPower = 14.0f;
                    }
                    else if (wire.timer >= kClashFrames) {
                        DamagePlayer(player, kWireDamage[bossPhase - 1]);
                        wire.phase = WIRE_BOUND;
                        wire.timer = 0;
                    }
                }
                else if (wire.phase == WIRE_BOUND) {
                    ++wire.timer;
                    // しっぽが地面へ引きずり込む。画面と地面からはみ出さない。
                    float tx = wire.groundX - kPlayerHalfWidth;
                    float ty = kGroundY - kPlayerHeight;
                    float dx = tx - player.x;
                    float dy = ty - player.y;
                    float len = sqrtf(dx * dx + dy * dy);
                    if (len > 0.001f) {
                        float speed = len < 4.0f ? len : 4.0f;
                        player.x += dx / len * speed;
                        player.y += dy / len * speed;
                    }
                    if (player.x < 0.0f) player.x = 0.0f;
                    if (player.x > kWidth - kPlayerWidth) player.x = kWidth - kPlayerWidth;
                    if (player.y < 0.0f) player.y = 0.0f;
                    if (player.y > kGroundY - kPlayerHeight) player.y = kGroundY - kPlayerHeight;
                    wire.x = player.x + kPlayerHalfWidth;
                    wire.y = player.y + kPlayerHalfHeight;
                    player.velocityY = 0.0f;
                    player.onGround = (player.y >= kGroundY - kPlayerHeight);
                    if (player.onGround) player.jumpCount = 0;
                    if (wire.timer >= kWireMaxBoundFrames) {
                        wire.phase = WIRE_RECOVERY;
                        wire.timer = 0;
                    }
                }
                else if (wire.phase == WIRE_RECOVERY) {
                    if (++wire.timer >= 35) {
                        if (tailRemaining > 0 && !wire.escaped) {
                            --tailRemaining;
                            wire = {};
                            wire.phase = WIRE_WARNING;
                            wire.groundX = player.x + kPlayerHalfWidth;
                            wire.groundY = kGroundY + 16.0f;
                            wire.targetX = player.x + kPlayerHalfWidth;
                            wire.targetY = player.y + kPlayerHalfHeight;
                        }
                        else { wire.phase = WIRE_IDLE; wire.timer = 0; tailRemaining = 0; }
                    }
                }
                justWindow = wire.phase != WIRE_BOUND && wire.phase != WIRE_CLASH && counterArmed && counterWindowTimer > 0;
                // ヒットストップ中は判定時間を減らさない。
                if (hitStopTimer == 0 && counterWindowTimer > 0) {
                    --counterWindowTimer;
                    if (counterWindowTimer == 0) counterArmed = false;
                }
                // 演出タイマーは毎フレーム進めるが、ゲーム本体の更新だけを止めたり間引いたりする。
                // ヒットストップ中は物理更新0回、スロー中は4フレームに1回、通常時は毎フレーム。
                float gameSpeed = 1.0f;
                if (hitStopTimer > 0) {
                    gameSpeed = 0.0f;
                    --hitStopTimer;
                }
                else if (slowTimer > 0) {
                    gameSpeed = kCounterSlowScale;
                    --slowTimer;
                }
                // Shift押下を更新フレームまで保持し、スロー中の入力抜けを防ぐ。
                if (keys[DIK_LSHIFT] && !preKeys[DIK_LSHIFT]) dashRequest = true;
                if (!keys[DIK_LSHIFT]) dashRequest = false;
                // SPACEを押した瞬間にジャンプ予約（スロー・ヒットストップ中の入力抜け対策）。
                if (wire.phase != WIRE_BOUND && wire.phase != WIRE_CLASH && keys[DIK_SPACE] && !preKeys[DIK_SPACE]) jumpRequest = true;
                gameFrameAccumulator += gameSpeed;
                bool updateGame = false;
                if (gameFrameAccumulator >= 1.0f) {
                    gameFrameAccumulator -= 1.0f;
                    updateGame = true;
                }

                if (updateGame && wire.phase != WIRE_BOUND && wire.phase != WIRE_CLASH) {
                    if (swordSwingTimer > 0) --swordSwingTimer;
                    if (!normalSwordActive) swordComboQueued = false;
                    if (swordSwingTimer == 0) {
                        if (swordComboQueued && swordComboStage < 3 && normalSwordActive) {
                            ++swordComboStage;
                            swordSwingTimer = kSwordSwingFrames;
                            swordHitBoss = false; // 各段で一度だけ命中
                            counterArmed = true;
                            counterWindowTimer = kJustCounterWindow;
                            counterCooldown = kCounterRetryCooldown;
                        }
                        else {
                            normalSwordActive = false;
                            swordComboQueued = false;
                            swordComboStage = 1;
                        }
                        swordComboQueued = false;
                    }
                    if (swordRequest) {
                        swordSwingTimer = kSwordSwingFrames;
                        normalSwordActive = normalSwordRequest;
                        swordHitBoss = false;
                    }
                    swordRequest = false;
                    normalSwordRequest = false;
                    // A/Dで左右移動。W/Sは空中ダッシュの方向指定にだけ使用する。
                    float moveX = 0.0f;
                    if (keys[DIK_A]) moveX -= 1.0f;
                    if (keys[DIK_D]) moveX += 1.0f;
                    const bool running = moveX != 0.0f && player.onGround && dashTimer == 0;
                    if (running != playerRunning) playerAnimTimer = 0;
                    else ++playerAnimTimer;
                    playerRunning = running;
                    if (moveX < 0.0f) player.direction = -1;
                    else if (moveX > 0.0f) player.direction = 1;

                    // 地上で一段目、空中で二段目のジャンプを行う。
                    if (jumpRequest && dashTimer == 0 && player.jumpCount < kMaxJumpCount) {
                        player.velocityY = player.jumpCount == 0 ? kJumpPower : kSecondJumpPower;
                        ++player.jumpCount;
                        player.onGround = false;
                        dashRequest = false; // 同時入力時はジャンプを優先する。
                    }
                    jumpRequest = false;

                    // Shiftダッシュ：地上では左右、空中ではW/Sで上下にも移動できる。
                    // 空中でW+ Dなどを同時押しすると斜めダッシュ（速度は正規化）。
                    if (dashRequest && dashCooldown == 0 && dashTimer == 0) {
                        float inputDashX = moveX;
                        float inputDashY = 0.0f;
                        if (!player.onGround) {
                            if (keys[DIK_W]) inputDashY -= 1.0f;
                            if (keys[DIK_S]) inputDashY += 1.0f;
                        }
                        // 方向キーなしなら現在向いている左右へダッシュ。
                        if (inputDashX == 0.0f && inputDashY == 0.0f) {
                            inputDashX = (float)player.direction;
                        }
                        float dashLength = sqrtf(inputDashX * inputDashX + inputDashY * inputDashY);
                        dashDirX = inputDashX / dashLength;
                        dashDirY = inputDashY / dashLength;
                        dashTimer = kDashDuration;
                        dashCooldown = kDashCooldown;
                        dashWave = { player.x + kPlayerHalfWidth, player.y + kPlayerHalfHeight, kDashWaveFrames };
                        // 空中ダッシュ開始時に落下速度をリセット。
                        if (!player.onGround) player.velocityY = 0.0f;
                    }
                    dashRequest = false;
                    const bool recordDashImage = dashTimer > 0;
                    if (dashTimer > 0) {
                        player.x += dashDirX * kDashSpeed;
                        player.y += dashDirY * kDashSpeed;
                        --dashTimer;
                        // ダッシュ中は重力を止めて、指定した方向へまっすぐ進む。
                        player.velocityY = 0.0f;

                    }
                    else {
                        player.x += moveX * kMoveSpeed;
                        player.velocityY += kGravity;
                        player.y += player.velocityY;
                    }

                    // 地面への着地処理。
                    if (player.y >= kGroundY - kPlayerHeight) {
                        player.y = kGroundY - kPlayerHeight;
                        player.velocityY = 0.0f;
                        player.onGround = true;
                        player.jumpCount = 0; // 着地で二段ジャンプを回復する。
                        // 地面に当たったら下向きダッシュを終了する。
                        if (dashDirY > 0.0f) dashTimer = 0;
                    }
                    else {
                        player.onGround = false;
                    }
                    // プレイヤーが画面外に出ないように制限。
                    if (player.x < 0.0f) player.x = 0.0f;
                    if (player.x > kWidth - kPlayerWidth) player.x = kWidth - kPlayerWidth;
                    if (player.y < 0.0f) {
                        player.y = 0.0f;
                        if (player.velocityY < 0.0f) player.velocityY = 0.0f;
                    }

                    // 三段目の2コマ目に入った瞬間だけ、蹴りの衝撃波を発生させる。
                    if (normalSwordActive && swordComboStage == 3 &&
                        swordSwingTimer == kSwordSwingFrames - 4) {
                        kickWaveDirection = player.direction;
                        kickWave = { player.x + kPlayerHalfWidth + kickWaveDirection * 35.0f,
                            player.y + kPlayerHalfHeight, kKickWaveFrames };
                    }
                    // 座標補正後の位置と、その瞬間の画像・コマを残像に保存する。
                    if (recordDashImage) {
                        const int attackTex = swordComboStage == 3
                            ? (player.direction == 1 ? playerAttack3R : playerAttack3L)
                            : swordComboStage == 2
                            ? (player.direction == 1 ? playerAttack2R : playerAttack2L)
                            : (player.direction == 1 ? playerAttackR : playerAttackL);
                        const bool attackPose = swordSwingTimer > 0 && attackTex >= 0;
                        int tex = attackPose ? attackTex : (player.direction == 1 ? playerIdleR : playerIdleL);
                        int frame = (playerAnimTimer / kPlayerIdleDuration) % kPlayerIdleFrames;
                        if (attackPose) {
                            frame = (kSwordSwingFrames - swordSwingTimer) * kPlayerAttackFrames / kSwordSwingFrames;
                            if (frame < 0) frame = 0;
                            if (frame >= kPlayerAttackFrames) frame = kPlayerAttackFrames - 1;
                        }
                        dashImages[dashImageIndex] = { player.x, player.y, kDashAfterimageFrames,
                            tex, frame, attackPose ? kPlayerAttackWidth : kPlayerFrameSize,
                            attackPose ? (swordComboStage == 3 ? (player.direction == 1 ? 100.0f : 156.0f) : swordComboStage == 2 ? (player.direction == 1 ? 106.0f : 150.0f) : (player.direction == 1 ? 140.0f : 116.0f)) : 64.0f };
                        dashImageIndex = (dashImageIndex + 1) % kDashAfterimageCount;
                    }

                    // H通常攻撃：プレイヤーの向いている側に60x60の判定を置く。
                    // 斬撃の中盤だけ有効。カウンター成功後は判定しない。
                    const bool swordHitActive = normalSwordActive &&
                        swordSwingTimer <= kSwordHitStart && swordSwingTimer >= kSwordHitEnd;
                    if (swordHitActive && !swordHitBoss) {
                        float hitX = player.direction == 1
                            ? player.x + kPlayerHalfWidth : player.x + kPlayerHalfWidth - kSwordHitWidth;
                        float hitY = player.y + kPlayerHalfHeight - kSwordHitHeight * 0.5f;
                        // ダウン中の龍は、ダウン画像と同じ1920×500の矩形で判定。
                        const bool hitDownDragon = charge.phase == CHARGE_DOWN &&
                            IsHit(hitX, hitY, kSwordHitWidth, kSwordHitHeight,
                                dragonDownX, dragonDownY, kDragonDownWidth, kDragonDownHeight);
                        const bool hitStandingDragon = charge.phase != CHARGE_LEAVE &&
                            charge.phase != CHARGE_RUSH && charge.phase != CHARGE_FALL &&
                            charge.phase != CHARGE_DOWN && charge.phase != CHARGE_GETUP &&
                            IsHit(hitX, hitY, kSwordHitWidth, kSwordHitHeight,
                                kBossIdleDrawX, 0.0f, (charge.phase == CHARGE_WARNING && chargePrepTexture >= 0) ? 450.0f : kBossIdleFrameWidth * kBossIdleScaleX, (float)kBossIdleFrameHeight);
                        if (hitDownDragon || hitStandingDragon) {
                            if (hitDownDragon) {
                                charge.downHitFlash = 12;
                                counterEffect = { fmaxf((float)dragonDownX, fminf(hitX + kSwordHitWidth * 0.5f, (float)(dragonDownX + kDragonDownWidth))),
                                    fmaxf((float)dragonDownY, fminf(hitY + kSwordHitHeight * 0.5f, (float)(dragonDownY + kDragonDownHeight))), 30, false };
                            }
                            // ダウン中は通常の3倍のダメージ
                            const int attackDamage = swordComboStage == 3 ? 20 : swordComboStage == 2 ? 15 : 10;
                            boss.hp -= hitDownDragon ? attackDamage * 3 : attackDamage;
                            if (boss.hp < 0) boss.hp = 0;
                            swordHitBoss = true;
                            swordHitFlashTimer = 12;
                            bossFlash = 12; // 試作用：命中するとボスが白く光る
                        }
                    }

                    // 通常弾の発射は共通スケジューラで管理する（重複発射しない）。
                    // 弾の移動とプレイヤーへの当たり判定
                    for (int i = 0; i < kMaxBullets; ++i) {
                        Bullet& b = bullets[i];
                        if (!b.active) continue;
                        // 反射弾だけ、移動前の位置を残像として保存する。
                        // ゲーム更新時だけ記録するのでスロー中に残像が増えすぎない。
                        if (b.reflected) {
                            for (int j = kTrailLength - 1; j > 0; --j) {
                                b.trail[j] = b.trail[j - 1];
                            }
                            b.trail[0] = { b.x, b.y };
                            if (b.trailCount < kTrailLength) ++b.trailCount;
                        }
                        // 未反射の巨大魔力球だけ、短時間ゆるくプレイヤーへ向きを変える。
                        // 反射した弾は従来どおりボスへ直進する。
                        if (b.giant && !b.reflected && b.homingTimer > 0) {
                            --b.homingTimer;
                            const float dx = player.x + kPlayerHalfWidth - b.x;
                            const float dy = player.y + kPlayerHalfHeight - b.y;
                            const float dist = sqrtf(dx * dx + dy * dy);
                            if (dist > 0.001f) {
                                // 現在の進行方向と目標方向を混ぜて、急に曲がらないようにする。
                                const float targetVX = dx / dist * kGiantOrbSpeed;
                                const float targetVY = dy / dist * kGiantOrbSpeed;
                                b.vx += (targetVX - b.vx) * kGiantHomingTurn;
                                b.vy += (targetVY - b.vy) * kGiantHomingTurn;
                                const float speed = sqrtf(b.vx * b.vx + b.vy * b.vy);
                                if (speed > 0.001f) {
                                    b.vx = b.vx / speed * kGiantOrbSpeed;
                                    b.vy = b.vy / speed * kGiantOrbSpeed;
                                }
                            }
                        }
                        b.x += b.vx;
                        b.y += b.vy;
                        // ジャスト判定中はプレイヤー中心から90px以内に入った弾を反射。
                        // 成功した瞬間に、既存の強いシェイク・停止・スローを開始する。
                        if (!b.reflected && justWindow) {
                            float dx = b.x - (player.x + kPlayerHalfWidth);
                            float dy = b.y - (player.y + kPlayerHalfHeight);
                            if (dx * player.direction >= 0.0f && dx * dx + dy * dy <= (b.giant ? 120.0f * 120.0f : 90.0f * 90.0f)) {
                                // Shiftキーではなく「実際にダッシュしているか」で判定する。
                                const bool dashJustCounter = recordDashImage;
                                counterEffect = { b.x, b.y, 30, dashJustCounter };
                                StartCounterText(counterText,
                                    dashJustCounter ? COUNTER_TEXT_PERFECT : COUNTER_TEXT_PARRY,
                                    player.x + kPlayerHalfWidth, player.y - 48.0f);
                                shakeTotalFrames = dashJustCounter ? kDashCounterShakeFrames : kCounterShakeFrames;
                                shakeMaxPower = dashJustCounter ? kDashCounterShakePower : kCounterShakePower;
                                shakeTimer = shakeTotalFrames;
                                hitStopTimer = dashJustCounter ? kDashCounterHitStopFrames : kCounterHitStopFrames;
                                slowTimer = dashJustCounter ? kDashCounterSlowFrames : kCounterSlowFrames;
                                if (dashJustCounter) specialFlashTimer = kDashCounterFlashFrames;
                                gameFrameAccumulator = 0.0f;
                                counterCooldown = 0;
                                justWindow = false;
                                float toBossX = boss.x + kBossWidth * 0.5f - b.x;
                                float toBossY = boss.y + kBossWireOffsetY - b.y;
                                float length = sqrtf(toBossX * toBossX + toBossY * toBossY);
                                if (length < 0.001f) length = 1.0f;
                                const float reflectedSpeed = dashJustCounter ? kDashCounterBulletSpeed : kCounterBulletSpeed;
                                b.vx = toBossX / length * reflectedSpeed;
                                b.vy = toBossY / length * reflectedSpeed;
                                b.reflected = true;
                                b.dashReflected = dashJustCounter;
                                b.reflectLevel = dashJustCounter ? 3 : 2;
                                // 反射前の黄色い弾の軌跡は引き継がない
                                b.trailCount = 0;
                                // 1回の攻撃で複数の弾を反射しない
                                counterWindowTimer = 0;
                                swordSwingTimer = kSwordSwingFrames; // 成功時も剣を振る動きを強調
                                normalSwordActive = false; // カウンター成功後は通常攻撃扱いにしない
                                swordComboQueued = false;
                                swordComboStage = 1;
                                counterArmed = false;
                            }
                        }
                        // 通常パリィ：ジャスト受付終了後でも、剣を振っている間に
                        // 巨大魔力球が近くに来れば低速で押し返せる（強化演出なし）。
                        // 先にジャスト判定を行うため、ジャスト成功時はこちらには入らない。
                        if (b.active && b.giant && !b.reflected && !justWindow &&
                            swordSwingTimer > 0 && normalSwordActive &&
                            counterWindowTimer == 0) {
                            float px = player.x + kPlayerHalfWidth;
                            float py = player.y + kPlayerHalfHeight;
                            float dx = b.x - px, dy = b.y - py;
                            float range = kGiantRadius + 48.0f;
                            if (dx * player.direction >= 0.0f && dx * dx + dy * dy <= range * range) {
                                float bx = boss.x + kBossWidth * 0.5f - b.x;
                                float by = boss.y + kBossWireOffsetY - b.y;
                                float len = sqrtf(bx * bx + by * by);
                                if (len < 0.001f) len = 1.0f;
                                b.vx = bx / len * 6.0f;
                                b.vy = by / len * 6.0f;
                                b.reflected = true;
                                b.reflectLevel = 1;
                                normalSwordActive = false; // 1回の斬撃につき反射は1回
                                swordComboQueued = false;
                                swordComboStage = 1;
                                counterCooldown = 0;
                                b.trailCount = 0;
                                counterEffect = { b.x, b.y, 30, false };
                            }
                        }
                        // 出現時の画像の拡大率と当たり判定を一致させる。
                        const float appear = fminf(1.0f, (float)b.appearanceTimer / kGiantAppearFrames);
                        const float radius = b.giant ? kGiantRadius * (0.15f + 0.85f * appear * appear * (3.0f - 2.0f * appear)) : 8.0f;
                        const float margin = b.giant ? kGiantRadius : 20.0f;
                        if (b.x < -margin || b.x > kWidth + margin ||
                            b.y < -margin || b.y > kHeight + margin) {
                            b.active = false;
                            continue;
                        }
                        if (b.reflected && ((charge.phase == CHARGE_DOWN &&
                            CircleRect(b.x, b.y, radius, dragonDownX, dragonDownY, kDragonDownWidth, kDragonDownHeight)) ||
                            (charge.phase != CHARGE_LEAVE && charge.phase != CHARGE_RUSH &&
                                charge.phase != CHARGE_FALL && charge.phase != CHARGE_DOWN && charge.phase != CHARGE_GETUP &&
                                CircleRect(b.x, b.y, radius, kBossIdleDrawX, 0.0f, (charge.phase == CHARGE_WARNING && chargePrepTexture >= 0) ? 450.0f : kBossIdleFrameWidth * kBossIdleScaleX, (float)kBossIdleFrameHeight)))) {
                            b.active = false;
                            // 反射の強さに応じてHPを減らす
                            boss.hp -= b.reflectLevel == 3 ? 100 : b.reflectLevel == 2 ? 50 : 20;
                            if (boss.hp < 0) boss.hp = 0;
                            bossFlash = b.giant ? (b.reflectLevel == 3 ? 32 : b.reflectLevel == 2 ? 22 : 10) : 12; // 反射の強さに応じて演出
                            if (b.dashReflected) {
                                specialImpactX = b.x;
                                specialImpactY = b.y;
                                specialImpactTimer = kDashCounterImpactFrames;
                            }
                            continue;
                        }
                        if (!b.reflected && CircleRect(b.x, b.y, radius, player.x, player.y, kPlayerWidth, kPlayerHeight)) {
                            if (recordDashImage) {
                                dashDodgeEffect = 20;
                                b.active = false;
                                continue;
                            }
                            b.active = false;
                            // 反射・回避できなかった弾でダメージを受ける。
                            DamagePlayer(player, kOrbDamage[bossPhase - 1]);
                            continue;
                        }
                    }
                }
            } // デバッグ撃破時は通常の戦闘更新をスキップ
            // 龍のHPが0になったらクリア画面へ
            if (player.hp <= 0) {
                currentScene = SCENE_GAMEOVER;
            }
            else if (boss.hp <= 0 && currentScene == SCENE_BOSS) {
                if (bossPhase == 1) {
                    bossPhase = 2;
                    awakeningTimer = kAwakeningFrames;
                    // 第一形態の攻撃・入力予約・時間停止を解除する。
                    for (int i = 0; i < kMaxBullets; ++i) bullets[i] = {};
                    wire = {}; breath = {}; breathSecond = {}; breathThird = {}; charge = {};
                    for (int i = 0; i < kRushLightningCount; ++i) {
                        lightningTimer[i] = 0; lightningHit[i] = false;
                    }
                    rushLightningReady = false;
                    giantChargeTimer = orbComboTimer = orbWave = tailRemaining = 0;
                    attackInProgress = false; attackStreak = 0; lastAttack = -1;
                    nextAttackWait = 60;
                    hitStopTimer = slowTimer = shakeTimer = 0;
                    gameFrameAccumulator = 0.0f;
                    specialFlashTimer = specialImpactTimer = bossFlash = 0;
                    counterEffect = {}; counterText = {}; counterCooldown = 0;
                    swordSwingTimer = counterWindowTimer = swordHitFlashTimer = 0;
                    swordRequest = normalSwordRequest = normalSwordActive = false;
                    swordComboQueued = false;
                    swordComboStage = 1;
                    swordHitBoss = counterArmed = jumpRequest = dashRequest = false;
                    dashTimer = dashCooldown = dashDodgeEffect = wireEscapeEffect = 0;
                    dashWave = {};
                    kickWave = {};
                    for (int i = 0; i < kDashAfterimageCount; ++i) dashImages[i] = {};
                    playerAnimTimer = 0;
                    playerRunning = false;
                    // 安全な初期位置から第二形態を開始する。
                    player = { 210.0f, kGroundY - kPlayerHeight, 1, 0.0f, true, player.hp, 0, 0 };
                }
                else {
                    // 第二形態撃破：現在の突進・ダウン姿勢を保存してから攻撃を解除。
                    defeatTimer = 0;
                    boss.hp = 0;
                    defeatCharge = charge;
                    defeatRushImage = charge.phase == CHARGE_RUSH || charge.phase == CHARGE_FALL ||
                        charge.phase == CHARGE_DOWN || charge.phase == CHARGE_GETUP;
                    for (int i = 0; i < kMaxBullets; ++i) bullets[i] = {};
                    wire = {}; breath = {}; breathSecond = {}; breathThird = {}; charge = {};
                    for (int i = 0; i < kRushLightningCount; ++i) {
                        lightningTimer[i] = 0; lightningHit[i] = false;
                    }
                    rushLightningReady = false;
                    giantChargeTimer = orbComboTimer = orbWave = tailRemaining = 0;
                    attackInProgress = false;
                    hitStopTimer = slowTimer = shakeTimer = 0;
                    gameFrameAccumulator = 0.0f;
                    specialFlashTimer = specialImpactTimer = bossFlash = 0;
                    counterEffect = {}; counterText = {}; counterCooldown = 0;
                    swordSwingTimer = counterWindowTimer = swordHitFlashTimer = 0;
                    swordRequest = normalSwordRequest = normalSwordActive = swordComboQueued = false;
                    swordHitBoss = counterArmed = jumpRequest = dashRequest = false;
                    dashTimer = dashCooldown = dashDodgeEffect = wireEscapeEffect = 0;
                    dashWave = {};
                    kickWave = {};
                    for (int i = 0; i < kDashAfterimageCount; ++i) dashImages[i] = {};
                    playerRunning = false;
                    player.invincibleTimer = 0;
                }
            }
        }
        else if (enter) {
            switch (currentScene) {
            case SCENE_GAMEOVER: currentScene = SCENE_TITLE; titleSelection = 0; break;
            case SCENE_CLEAR:    currentScene = SCENE_TITLE; titleSelection = 0; break;
            case SCENE_CREDITS:  currentScene = SCENE_TITLE; titleSelection = 1; break;
            default: break;
            }
        }
        // 登場演出終了後に一度だけ再生。第二形態でも再生を継続する。
        const bool playBossBgm = currentScene == SCENE_BOSS &&
            bossIntroTimer >= kBossIntroFrames && defeatTimer < 0;
        if (playBossBgm && bossBgm >= 0 && bossBgmVoice < 0) {
            bossBgmVoice = Novice::PlayAudio(bossBgm, true, kBossBgmVolume);
        }
        else if (!playBossBgm && bossBgmVoice >= 0) {
            Novice::StopAudio(bossBgmVoice);
            bossBgmVoice = -1;
        }

        // ブレスが発射中かをまとめて確認し、同時発射でも効果音は1回だけ再生する。
        const bool breathFiring = currentScene == SCENE_BOSS &&
            bossIntroTimer >= kBossIntroFrames && defeatTimer < 0 && awakeningTimer <= 0 &&
            ((breath.waitTimer <= 0 && (breath.phase == BREATH_EXTEND || breath.phase == BREATH_HOLD)) ||
                (breathSecond.waitTimer <= 0 && (breathSecond.phase == BREATH_EXTEND || breathSecond.phase == BREATH_HOLD)) ||
                (breathThird.waitTimer <= 0 && (breathThird.phase == BREATH_EXTEND || breathThird.phase == BREATH_HOLD)));
        if (breathFiring && !wasBreathFiring && dragonBreathSE >= 0) {
            dragonBreathVoice = Novice::PlayAudio(dragonBreathSE, false, kDragonBreathVolume);
        }
        // ブレス終了・撃破・ゲームオーバー時は効果音を停止する。
        if (!breathFiring && dragonBreathVoice >= 0) {
            Novice::StopAudio(dragonBreathVoice);
            dragonBreathVoice = -1;
        }
        wasBreathFiring = breathFiring;

        // 突進中だけ効果音を再生し、パリィ成功や戦闘終了時には停止する。
        const bool dragonRushing = currentScene == SCENE_BOSS &&
            bossIntroTimer >= kBossIntroFrames && defeatTimer < 0 &&
            awakeningTimer <= 0 && charge.phase == CHARGE_RUSH;
        if (dragonRushing && !wasDragonRushing && dragonRushSE >= 0) {
            dragonRushVoice = Novice::PlayAudio(dragonRushSE, false, kDragonRushVolume);
        }
        if (!dragonRushing && dragonRushVoice >= 0) {
            Novice::StopAudio(dragonRushVoice);
            dragonRushVoice = -1;
        }
        wasDragonRushing = dragonRushing;

        // 薙ぎ払いから拘束・つばぜり合いまで同じ音を一度だけ再生する。
        const bool dragonBinding = currentScene == SCENE_BOSS &&
            bossIntroTimer >= kBossIntroFrames && defeatTimer < 0 && awakeningTimer <= 0 &&
            (wire.phase == WIRE_FLYING || wire.phase == WIRE_CLASH || wire.phase == WIRE_BOUND);
        if (dragonBinding && !wasDragonBinding && dragonBindSE >= 0) {
            dragonBindVoice = Novice::PlayAudio(dragonBindSE, false, kDragonBindVolume);
        }
        // 回避・脱出・攻撃終了・戦闘終了時に停止する。
        if (!dragonBinding && dragonBindVoice >= 0) {
            Novice::StopAudio(dragonBindVoice);
            dragonBindVoice = -1;
        }
        wasDragonBinding = dragonBinding;

        /// ↑更新処理ここまで
        ///

        ///
        /// ↓描画処理ここから
        ///

        // 描画位置だけを揺らす。プレイヤー・弾の座標や当たり判定は変更しない。
        shakeX = 0;
        shakeY = 0;
        if (currentScene == SCENE_BOSS && bossIntroTimer >= kBossIntroMoveEnd &&
            bossIntroTimer < kBossIntroMoveEnd + 24) {
            // 登場直後の減衰する画面シェイク。
            int elapsed = bossIntroTimer - kBossIntroMoveEnd;
            float power = 10.0f * (1.0f - elapsed / 24.0f);
            shakeX = (int)(sinf(elapsed * 2.1f) * power);
            shakeY = (int)(cosf(elapsed * 2.7f) * power);
        }
        if (currentScene == SCENE_BOSS && shakeTimer > 0) {
            float t = (float)shakeTimer / (float)shakeTotalFrames;
            float power = shakeMaxPower * t; // 強化カウンターでは20pxから減衰
            int step = shakeTotalFrames - shakeTimer;
            shakeX = (int)(sinf(step * 2.4f + 0.7f) * power);
            shakeY = (int)(cosf(step * 3.1f + 0.4f) * power);
        }

        // 龍がブレスを放っている間は、ダッシュジャストカウンターと同じ
        // 最大20pxの強い画面シェイクを持続させる。
        // 予告中・攻撃終了後は揺らさず、当たり判定の座標も変更しない。
        if (currentScene == SCENE_BOSS &&
            ((breath.phase == BREATH_EXTEND || breath.phase == BREATH_HOLD) ||
                (breathSecond.phase == BREATH_EXTEND || breathSecond.phase == BREATH_HOLD) ||
                (breathThird.phase == BREATH_EXTEND || breathThird.phase == BREATH_HOLD))) {
            const float breathShakePower = kDashCounterShakePower;
            const float tick = (float)(breath.phase == BREATH_EXTEND || breath.phase == BREATH_HOLD ? breath.timer : (breathSecond.phase == BREATH_EXTEND || breathSecond.phase == BREATH_HOLD ? breathSecond.timer : breathThird.timer));
            const int breathShakeX = (int)(sinf(tick * 2.4f + 0.7f) * breathShakePower);
            const int breathShakeY = (int)(cosf(tick * 3.1f + 0.4f) * breathShakePower);
            // 他のカウンター演出中はそのシェイクを優先する。
            if (shakeTimer <= 0) {
                shakeX = breathShakeX;
                shakeY = breathShakeY;
            }
        }

        // 突進中は小さく揺らす（カウンターのシェイクを優先）。
        if (currentScene == SCENE_BOSS && charge.phase == CHARGE_RUSH && shakeTimer <= 0) {
            shakeX = (int)(sinf((float)charge.timer * 2.4f) * 7.0f);
            shakeY = (int)(cosf((float)charge.timer * 3.0f) * 5.0f);
        }

        // 鍔迫り合い中だけ弱いシェイクを持続させる。強い演出を優先する。
        if (currentScene == SCENE_BOSS && wire.phase == WIRE_CLASH && shakeTimer <= 0) {
            const float kClashShakePower = 3.0f;
            shakeX = (int)roundf(sinf(giantGlowFrame * 2.1f) * kClashShakePower);
            shakeY = (int)roundf(cosf(giantGlowFrame * 2.7f) * kClashShakePower);
        }

        // 全シーン共通の単色背景を描画する
        DrawBackground();
        // ボス戦の背景は実フレームで動かす（ヒットストップ中も流れる）。
        if (currentScene == SCENE_BOSS) {
            backgroundTime += 0.0166667f;
            cloudScroll = fmodf(cloudScroll + 0.45f, 1920.0f);
            mistScroll = fmodf(mistScroll + 1.2f, 1024.0f);
            Novice::SetBlendMode(kBlendModeNormal);
            // 山と夜空：1920x1080の原寸で固定描画。
            Novice::DrawSprite(0, 0, bgTexture, 1.0f, 1.0f, 0.0f, 0xFFFFFFFFu);
            // 月：350x350。淡い加算発光を重ねる。
            Novice::DrawSprite(680, 85, moonTexture, 0.85f, 0.85f, 0.0f, 0xFFFFFFFFu);
            Novice::SetBlendMode(kBlendModeAdd);
            Novice::DrawSprite(680, 85, moonTexture, 0.85f, 0.85f, 0.0f,
                WithAlpha(0xA5CFFF00u, 24 + (int)(8.0f * sinf(backgroundTime))));
            Novice::SetBlendMode(kBlendModeNormal);

        }


        // ボスの待機アニメーションを毎フレーム進める。
        // 攻撃中の処理や当たり判定とは独立した描画用タイマー。
        if (currentScene == SCENE_BOSS) {
            ++bossIdleTimer;
            if (bossIdleTimer >= kBossIdleFrameDuration) {
                bossIdleTimer = 0;
                bossIdleFrame = (bossIdleFrame + 1) % kBossIdleFrameCount;
            }
        }

        // 現在のシーンに応じた画面を描画する
        switch (currentScene) {
        case SCENE_TITLE:
            Novice::ScreenPrintf(928, 330, "TITLE");
            DrawMenuButton(800, 430, "GAME START", titleSelection == 0);
            DrawMenuButton(800, 520, "CREDITS", titleSelection == 1);
            Novice::ScreenPrintf(810, 640, "W / S : SELECT    ENTER : OK");
            break;
        case SCENE_BOSS: {
            if (defeatTimer < 0) Novice::ScreenPrintf(870, 60, "BOSS BATTLE");
            // ジャンプ用の地面を描画する。
            // 画像の地面部分（896～1080px）を当たり判定の高さ930pxに合わせる。
            // 下端まで150pxに縮め、画面シェイクにも追従させる。
            Novice::DrawQuad(0, (int)kGroundY + shakeY,
                kWidth, (int)kGroundY + shakeY,
                0, kHeight + shakeY,
                kWidth, kHeight + shakeY,
                0, 896, 1920, 184, groundTexture, 0xFFFFFFFFu);
            // 背景の光は地面の上、プレイヤーや攻撃より後ろに描画する。
            DrawBackgroundParticles(giantGlowFrame);
            // 登場前の龍の影：4コマを繰り返しながら上空を左から右へ横断する。
            if (bossIntroTimer < kDragonFlyFrames && dragonFlyTexture >= 0) {
                const float t = (float)bossIntroTimer / (float)(kDragonFlyFrames - 1);
                const float width = kDragonFlyFrameWidth * kDragonFlyScale;
                const int x = (int)(-width + (kWidth + width) * t);
                const int y = kDragonFlyY + (int)(sinf(t * 6.2831853f) * 20.0f);
                const int frame = (bossIntroTimer / kDragonFlyFrameDuration) % 4;
                // 1コマの元サイズ（700x300）を描画先にも指定し、横伸びを防ぐ。
                const int drawWidth = (int)(kDragonFlyFrameWidth * kDragonFlyScale);
                const int drawHeight = (int)(kDragonFlyFrameHeight * kDragonFlyScale);
                Novice::DrawQuad(x, y, x + drawWidth, y,
                    x, y + drawHeight, x + drawWidth, y + drawHeight,
                    frame * kDragonFlyFrameWidth, 0,
                    kDragonFlyFrameWidth, kDragonFlyFrameHeight,
                    dragonFlyTexture, 0xFFFFFFFFu);
            }
            // ダッシュ残像：古いものほど薄く消える
            for (int i = 0; i < kDashAfterimageCount; ++i) {
                // リングバッファの古い残像から順番に描画する。
                const DashAfterimage& a = dashImages[(dashImageIndex + i) % kDashAfterimageCount];
                if (a.timer <= 0 || a.texture < 0) continue;
                int alpha = a.timer * 160 / kDashAfterimageFrames;
                const int height = (int)(kPlayerFrameSize * kPlayerDrawScale);
                const int width = (int)(a.sourceWidth * kPlayerDrawScale);
                const int x = (int)(a.x + kPlayerHalfWidth - a.anchorX * kPlayerDrawScale) + shakeX;
                const int y = (int)(a.y + kPlayerHeight - height) + shakeY;
                Novice::DrawQuad(x, y, x + width, y, x, y + height, x + width, y + height,
                    a.frame * a.sourceWidth, 0, a.sourceWidth, kPlayerFrameSize,
                    a.texture, WithAlpha(0x70CFFF00u, alpha));
            }
            // ダッシュ開始地点から広がる二重の衝撃波
            if (dashWave.timer > 0) {
                int elapsed = kDashWaveFrames - dashWave.timer;
                int cx = (int)dashWave.x + shakeX;
                int cy = (int)dashWave.y + shakeY;
                int alpha = (dashWave.timer * 190) / kDashWaveFrames;
                int radius = 12 + elapsed * 7;
                Novice::DrawEllipse(cx, cy, radius, radius, 0.0f,
                    WithAlpha(0x7DDFFF00u, alpha), kFillModeWireFrame);
                if (radius > 18) {
                    Novice::DrawEllipse(cx, cy, radius - 18, radius - 18, 0.0f,
                        WithAlpha(0xC5F7FF00u, alpha / 2), kFillModeWireFrame);
                }
                // 発動直後だけ白い閃光
                if (elapsed < 4) {
                    Novice::DrawEllipse(cx, cy, 22 + elapsed * 5, 22 + elapsed * 5,
                        0.0f, WithAlpha(0xFFFFFFFFu, 140 - elapsed * 35), kFillModeWireFrame);
                }
            }
            //////////////////////////////////////////////////////////////////////
            //////////////////////////////////////////////////////////////////////////
            ////bossの描画↓
            // 奥側のレイヤー：ボス本体を先に描画する。
            // 突進の移動・落下・ダウン・起き上がり中以外は待機アニメーションを表示。
            if (defeatTimer >= 0) {
                // 60～180Fで龍の透明度を滑らかに下げる。
                float t = fmaxf(0.0f, fminf(1.0f, (defeatTimer - 60) / 120.0f));
                float fade = 1.0f - t * t * (3.0f - 2.0f * t);
                int alpha = (int)(255.0f * fade);
                float cx = defeatRushImage ? defeatCharge.x + kChargeWidth * 0.5f : 1710.0f;
                float cy = defeatRushImage ? defeatCharge.y + kChargeHeight * 0.5f : 390.0f;
                if (alpha > 0) {
                    if (defeatCharge.phase == CHARGE_DOWN && dragonDownTexture >= 0) {
                        const int frame = (defeatCharge.timer / kDragonDownFrameDuration) % kDragonDownFrames;
                        const int x = (kWidth - kDragonDownWidth) / 2;
                        const int y = (int)kGroundY - kDragonDownHeight - kDragonDownGroundOffset;
                        Novice::DrawQuad(x, y, x + kDragonDownWidth, y,
                            x, y + kDragonDownHeight, x + kDragonDownWidth, y + kDragonDownHeight,
                            frame * kDragonDownWidth, 0, kDragonDownWidth, kDragonDownHeight,
                            dragonDownTexture, WithAlpha(0xFFFFFFFFu, alpha));
                    }
                    else if (defeatRushImage) {
                        DrawChargeImage(chargeTexture1, cx, cy, defeatCharge.angle,
                            WithAlpha(0xFF9090FFu, alpha));
                    }
                    else if (bossIdleTexture >= 0) {
                        Novice::DrawSpriteRect((int)kBossIdleDrawX, 0, bossIdleFrame * kBossIdleFrameWidth, 0,
                            kBossIdleFrameWidth, kBossIdleFrameHeight, bossIdleTexture,
                            kBossIdleScaleX, 1.0f, 0.0f, WithAlpha(0xFF9090FFu, alpha));
                    }
                }
                // 金色の光の粒を最大96個、時間差で放出する。描画専用乱数で位置を固定。
                Novice::SetBlendMode(kBlendModeAdd);
                for (int i = 0; i < 96; ++i) {
                    unsigned int seed = FireHash((unsigned int)i * 971u + 31u);
                    int age = defeatTimer - 18 - i * 142 / 96;
                    if (age < 0 || age >= 90) continue;
                    float u = age / 90.0f;
                    float ox = ((int)(seed % 401u) - 200) * (defeatRushImage ? 0.5f : 1.0f);
                    float oy = ((int)((seed >> 10) % 701u) - 350) * (defeatRushImage ? 0.13f : 1.0f);
                    if (defeatCharge.phase == CHARGE_DOWN && dragonDownTexture >= 0) {
                        ox = (float)(seed % (unsigned int)kWidth) - cx;
                        oy = kGroundY - kDragonDownGroundOffset - 40.0f - (float)((seed >> 10) % 160u) - cy;
                    }
                    float x = cx + ox + sinf(i * 2.4f) * age * 0.7f;
                    float y = cy + oy - age * (1.5f + (i % 5) * 0.4f);
                    int a = (int)(220.0f * fminf(1.0f, age / 8.0f) * (1.0f - u));
                    DrawBreathCircleSprite(maruTexture, x, y, (3.0f + i % 7) * (1.0f - u * 0.6f),
                        WithAlpha(0xFFE29AFFu, a));
                }
                Novice::SetBlendMode(kBlendModeNormal);
            }
            else if (charge.phase != CHARGE_LEAVE && charge.phase != CHARGE_RUSH &&
                charge.phase != CHARGE_FALL && charge.phase != CHARGE_DOWN &&
                charge.phase != CHARGE_GETUP) {
                // 7680x1080の横長画像から1920x1080を切り出す。
                // 0, 1920, 3840, 5760 の順で表示してループする。
                // ※ 0.25fでは480px幅になるため、1920px表示には1.0fを使う。
                if (bossIdleTexture >= 0 && bossIntroTimer >= kDragonFlyFrames &&
                    !(charge.phase == CHARGE_WARNING && chargePrepTexture >= 0)) {
                    // 画面右外からイーズアウトで登場する（当たり判定は変更しない）。
                    float introT = (float)(bossIntroTimer - kBossIntroDelay) /
                        (float)(kBossIntroMoveEnd - kBossIntroDelay);
                    if (introT < 0.0f) introT = 0.0f;
                    if (introT > 1.0f) introT = 1.0f;
                    float remaining = 1.0f - introT;
                    int introX = (int)(450.0f * remaining * remaining * remaining);
                    Novice::DrawSpriteRect(
                        (int)kBossIdleDrawX + introX + (bossIntroTimer < kBossIntroFrames ? shakeX : 0),
                        bossIntroTimer < kBossIntroFrames ? shakeY : 0,
                        bossIdleFrame * kBossIdleFrameWidth, 0,
                        kBossIdleFrameWidth, kBossIdleFrameHeight,
                        bossIdleTexture,
                        kBossIdleScaleX, 1.0f, 0.0f, bossPhase == 2 ? 0xFF9090FFu : 0xFFFFFFFFu); // 切り出した1920x1080を等倍描画
                }

            }

            // 突進予告中に龍の姿が消え、青い炎が右側の一点に集まる。
            if (charge.phase == CHARGE_WARNING || charge.phase == CHARGE_LEAVE) {
                const bool leaving = charge.phase == CHARGE_LEAVE;
                const float t = leaving ? 1.0f : (float)charge.timer / (kChargeWarningFrames - 1);
                const float fade = leaving ? 1.0f - (float)charge.timer / kChargeLeaveFrames : 1.0f;
                const float cx = 1710.0f + shakeX;
                const float cy = 390.0f + shakeY;
                if (!leaving && chargePrepTexture >= 0) {
                    int frame = (int)(t * kChargePrepFrames);
                    if (frame >= kChargePrepFrames) frame = kChargePrepFrames - 1;
                    Novice::DrawQuad(1490 + shakeX, shakeY, 1940 + shakeX, shakeY,
                        1490 + shakeX, 1080 + shakeY, 1940 + shakeX, 1080 + shakeY,
                        frame * 450, 0, 450, 1080, chargePrepTexture, 0xFFFFFFFFu);
                }
                // 加算合成で既存の炎・光素材を渦状に収束させる。乱数は使わない。
                Novice::SetBlendMode(kBlendModeAdd);
                for (int i = 0; i < kChargeGatherCount; ++i) {
                    const float angle = i * 2.399963f + t * 8.0f;
                    const float radius = (130.0f + (i % 9) * 58.0f) * (1.0f - t) * (1.0f - t);
                    const float x = cx + cosf(angle) * radius;
                    const float y = cy + sinf(angle) * radius * 1.35f;
                    const float size = 18.0f + (i % 5) * 8.0f;
                    if (maruTexture >= 0) {
                        Novice::DrawSprite((int)(x - size * 0.5f), (int)(y - size * 0.5f),
                            maruTexture, size / 32.0f, size / 32.0f, 0.0f,
                            WithAlpha(0x48BFFF00u, (int)(fade * (65.0f + 75.0f * t))));
                    }
                    if (i % 6 == 0 && chargeTexture2 >= 0) {
                        DrawChargeImage(chargeTexture2, x, y, atan2f(cy - y, cx - x),
                            WithAlpha(0x70CFFF00u, (int)(fade * 35.0f * (1.0f - t))));
                    }
                }
                if (maruTexture >= 0) {
                    const float size = (45.0f + 210.0f * t) * fade;
                    Novice::DrawSprite((int)(cx - size * 0.5f), (int)(cy - size * 0.5f),
                        maruTexture, size / 32.0f, size / 32.0f, 0.0f,
                        WithAlpha(0x48BFFF00u, (int)(fade * 180.0f * t)));
                }
                Novice::SetBlendMode(kBlendModeNormal);
            }

            // ダウン復帰：地面の青い炎を右側へ集め、突進前の消失画像を逆再生する。
            if (charge.phase == CHARGE_GETUP) {
                const float t = (float)charge.timer / kChargeGetupFrames;
                const float gather = fminf(1.0f, t * 2.0f);
                const float reform = fmaxf(0.0f, t * 2.0f - 1.0f);
                const float cx = 1710.0f + shakeX;
                const float cy = 390.0f + shakeY;
                if (t >= 0.5f && chargePrepTexture >= 0) {
                    int frame = (int)((1.0f - reform) * (kChargePrepFrames - 1));
                    Novice::DrawQuad(1490 + shakeX, shakeY, 1940 + shakeX, shakeY,
                        1490 + shakeX, 1080 + shakeY, 1940 + shakeX, 1080 + shakeY,
                        frame * 450, 0, 450, 1080, chargePrepTexture, 0xFFFFFFFFu);
                }
                Novice::SetBlendMode(kBlendModeAdd);
                for (int i = 0; i < kChargeGatherCount; ++i) {
                    const float startX = (i + 0.5f) * kWidth / kChargeGatherCount + shakeX;
                    const float startY = kGroundY - 25.0f - (i % 5) * 22.0f + shakeY;
                    const float angle = i * 2.399963f + gather * 8.0f;
                    const float arc = sinf(gather * 3.14159265f) * 100.0f;
                    const float x = startX + (cx - startX) * gather + cosf(angle) * arc;
                    const float y = startY + (cy - startY) * gather + sinf(angle) * arc;
                    const float size = 18.0f + (i % 5) * 8.0f;
                    const int alpha = (int)(150.0f * (1.0f - reform));
                    if (maruTexture >= 0) {
                        Novice::DrawSprite((int)(x - size * 0.5f), (int)(y - size * 0.5f),
                            maruTexture, size / 32.0f, size / 32.0f, 0.0f,
                            WithAlpha(0x48BFFF00u, alpha));
                    }
                    if (i % 6 == 0 && chargeTexture2 >= 0 && t < 0.5f) {
                        DrawChargeImage(chargeTexture2, x, y, atan2f(cy - y, cx - x),
                            WithAlpha(0x70CFFF00u, (int)(45.0f * (1.0f - gather))));
                    }
                }
                Novice::SetBlendMode(kBlendModeNormal);
            }

            // 第二形態の赤いオーラ（既存の発光素材を使用）。
            if (bossPhase == 2 && charge.phase == CHARGE_IDLE && maruTexture >= 0) {
                Novice::SetBlendMode(kBlendModeAdd);
                for (int i = 0; i < 5; ++i) {
                    float pulse = 1.0f + 0.12f * sinf(giantGlowFrame * 0.08f + i);
                    float size = 260.0f * pulse;
                    Novice::DrawSprite((int)(boss.x + 180 - size * 0.5f),
                        (int)(i * 210 + 80 - size * 0.5f), maruTexture,
                        size / 64.0f, size / 64.0f, 0.0f, 0xFF302044u);
                }
                Novice::SetBlendMode(kBlendModeNormal);
            }
            // 突進中の龍はボスの代わりに横長のシルエットとして画面を横断する。
            if (charge.phase == CHARGE_WARNING || charge.phase == CHARGE_LEAVE) {
                // 突進方向と一致する斜めの予告帯。
                float slope = charge.vy / charge.vx;
                float startCenterY = charge.y + kChargeHeight * 0.5f;
                float yLeft = startCenterY + (0.0f - charge.x) * slope;
                float yRight = startCenterY + ((float)kWidth - charge.x) * slope;
                int pulse = charge.timer % 16;
                for (int offset = -1; offset <= 1; ++offset) {
                    int lineOffset = offset * (int)(kChargeHeight * 0.5f);
                    Novice::DrawLine(0, (int)yLeft + lineOffset + shakeY,
                        kWidth, (int)yRight + lineOffset + shakeY,
                        offset == 0 ? WithAlpha(0x42BFFF00u, 80 + pulse * 5) : 0xA0E8FFFFu);
                }
                Novice::ScreenPrintf(500, 110, "DRAGON CHARGE WARNING!");
            }
            if (charge.phase == CHARGE_RUSH) {
                const float cx = charge.x + kChargeWidth * 0.5f + shakeX;
                const float cy = charge.y + kChargeHeight * 0.5f + shakeY;
                // 速度感のある残像（少数の画像で2000描画制限に配慮）。
                Novice::SetBlendMode(kBlendModeAdd);
                for (int i = 3; i >= 1; --i) {
                    DrawChargeImage(chargeTexture2,
                        cx - charge.vx / kChargeSpeed * i * 40.0f,
                        cy - charge.vy / kChargeSpeed * i * 40.0f,
                        charge.angle, WithAlpha(0xFFFFFF00u, 110 - i * 25));
                }
                // 本体は通常合成、発光画像は加算合成で同じ位置に重ねる。
                Novice::SetBlendMode(kBlendModeNormal);
                if (chargeTexture1 >= 0) {
                    DrawChargeImage(chargeTexture1, cx, cy, charge.angle, 0xFFFFFFFFu);
                }
                else {
                    Novice::DrawBox((int)charge.x + shakeX, (int)charge.y + shakeY,
                        (int)kChargeWidth, (int)kChargeHeight, charge.angle, 0x5FCDE4FFu, kFillModeSolid);
                }
                Novice::SetBlendMode(kBlendModeAdd);
                DrawChargeImage(chargeTexture2, cx, cy, charge.angle, 0xFFFFFFFFu);
                Novice::SetBlendMode(kBlendModeNormal);
            }
            // パリィ後の龍：回転落下 → 地面で240Fダウン → 起き上がり。
            if (charge.phase == CHARGE_FALL || charge.phase == CHARGE_DOWN ||
                charge.phase == CHARGE_GETUP) {
                const int cx = (int)charge.x + shakeX;
                const int cy = (int)charge.y + shakeY;
                float rotation = charge.phase == CHARGE_FALL ? charge.fallSpin : 0.0f;
                if (charge.phase == CHARGE_GETUP) {
                    // 起き上がるにつれて龍の姿が上へ持ち上がる。
                    rotation = 0.06f * sinf((float)charge.timer * 0.35f);
                }
                unsigned int dragonColor = (charge.downHitFlash > 0 || charge.hitFlash > 0)
                    ? 0xFFFFFFFFu : 0xAD3D4EFFu;
                if (charge.phase == CHARGE_FALL && maruTexture >= 0) {
                    // 墜落中の赤い矩形を青白い発光画像に置き換える。
                    const float lightX = cx + kChargeWidth * 0.5f;
                    const float lightY = cy + kChargeHeight * 0.5f;
                    const float kFallGlowSize = 220.0f;
                    const float pulse = 1.0f + 0.08f * sinf(charge.timer * 0.5f);
                    Novice::SetBlendMode(kBlendModeAdd);
                    // maru.png は32x32。中心を揃えて3層の光を描画する。
                    const float sizes[3] = { kFallGlowSize, kFallGlowSize * 0.65f, kFallGlowSize * 0.32f };
                    const unsigned int colors[3] = { 0x187BFF80u, 0x54CFFFF0u, 0xE8FAFFFFu };
                    for (int i = 0; i < 3; ++i) {
                        const float size = sizes[i] * pulse;
                        Novice::DrawSprite((int)(lightX - size * 0.5f), (int)(lightY - size * 0.5f),
                            maruTexture, size / 32.0f, size / 32.0f, 0.0f, colors[i]);
                    }
                    // 既存の回転角度を使い、中心の周囲に青い光の粒を旋回させる。
                    for (int i = 0; i < 12; ++i) {
                        const float angle = charge.fallSpin * 2.0f + i * 6.2831853f / 12.0f;
                        const float radius = 48.0f + (i % 3) * 15.0f;
                        const float size = 18.0f + (i % 4) * 5.0f;
                        const float x = lightX + cosf(angle) * radius;
                        const float y = lightY + sinf(angle) * radius;
                        Novice::DrawSprite((int)(x - size * 0.5f), (int)(y - size * 0.5f),
                            maruTexture, size / 32.0f, size / 32.0f, 0.0f, 0x65CFFFBBu);
                    }
                    Novice::SetBlendMode(kBlendModeNormal);
                }
                else if ((charge.phase == CHARGE_DOWN || charge.phase == CHARGE_GETUP) && dragonDownTexture >= 0) {
                    // 全画面幅のダウン画像をプレイヤーと同じ地面に固定する。
                    const int frame = (charge.timer / kDragonDownFrameDuration) % kDragonDownFrames;
                    const int drawX = dragonDownX + shakeX;
                    const float recoveryT = charge.phase == CHARGE_GETUP ? (float)charge.timer / kChargeGetupFrames : 0.0f;
                    const int downAlpha = (int)(255.0f * fmaxf(0.0f, 1.0f - recoveryT * 2.0f));
                    const int drawY = dragonDownY + shakeY;
                    Novice::DrawQuad(drawX, drawY, drawX + kDragonDownWidth, drawY,
                        drawX, drawY + kDragonDownHeight, drawX + kDragonDownWidth, drawY + kDragonDownHeight,
                        frame * kDragonDownWidth, 0, kDragonDownWidth, kDragonDownHeight,
                        dragonDownTexture, WithAlpha(0xFFFFFF00u, downAlpha));
                }
                else if (charge.phase != CHARGE_GETUP) {
                    Novice::DrawBox(cx, cy, (int)kChargeWidth, (int)kChargeHeight,
                        rotation, dragonColor, kFillModeSolid);
                    Novice::DrawBox(cx + 12, cy + 14, (int)kChargeWidth - 24,
                        (int)kChargeHeight - 28, rotation, 0xED7780FFu, kFillModeSolid);
                    if (charge.phase == CHARGE_DOWN) {
                        Novice::ScreenPrintf(cx + 65, cy - 28, "DOWN! %d", (kChargeDownFrames - charge.timer + 59) / 60);
                    }
                }
                // 着地の土煙：最大16個の楕円だけで描画負荷を抑える。
                if (charge.dustTimer > 0) {
                    float elapsed = (float)(36 - charge.dustTimer);
                    for (int i = 0; i < 16; ++i) {
                        float side = (i % 2 == 0 ? -1.0f : 1.0f);
                        float px = charge.x + kChargeWidth * 0.5f + side * (20.0f + elapsed * (2.0f + (i % 5)));
                        float py = kGroundY - 12.0f - sinf((float)i * 1.7f) * 13.0f - elapsed * (0.5f + (i % 3) * 0.3f);
                        int radius = 7 + i % 6 + (int)(elapsed * 0.3f);
                        Novice::DrawEllipse((int)px + shakeX, (int)py + shakeY,
                            radius, radius / 2 + 3, 0.0f,
                            WithAlpha(0xB6A69A00u, charge.dustTimer * 5), kFillModeSolid);
                    }
                }
            }
            if (charge.hitFlash > 0)
                Novice::ScreenPrintf(490, 235, "CHARGE HIT! (TEST INVINCIBLE)");
            if (swordHitFlashTimer > 0)
                Novice::ScreenPrintf(560, 190, "SWORD HIT!");

            // 龍のしっぽ：予告中は地面が金色に光り、飛翔中は地面から太い尾が伸びる。
            if (wire.phase == WIRE_WARNING) {
                int gx = (int)wire.groundX + shakeX;
                int gy = (int)kGroundY + shakeY;
                // 実際の拘束判定と同じ矩形を予告表示する。
                int areaX = (int)(wire.groundX - kWireAreaWidth * 0.5f) + shakeX;
                int areaY = (int)(kGroundY - kWireAreaHeight) + shakeY;
                Novice::DrawBox(areaX, areaY, (int)kWireAreaWidth, (int)kWireAreaHeight,
                    0.0f, WithAlpha(0xFFD34A00u, 35 + wire.timer * 65 / kWireWarningFrames), kFillModeSolid);
                Novice::DrawBox(areaX, areaY, (int)kWireAreaWidth, (int)kWireAreaHeight,
                    0.0f, 0xFFD34AFFu, kFillModeWireFrame);
                int pulse = (wire.timer % 12) * 2;
                Novice::DrawEllipse(gx, gy, 30 + pulse, 10 + pulse / 3,
                    0.0f, WithAlpha(0xFF9CD8FFu, 140), kFillModeSolid);
                Novice::DrawEllipse(gx, gy, 40 + pulse, 16 + pulse / 3,
                    0.0f, 0xFFCBD8FFu, kFillModeWireFrame);
                Novice::ScreenPrintf(540, 125, "TAIL WARNING!");
            }
            if (wire.phase == WIRE_WARNING || wire.phase == WIRE_FLYING ||
                (wire.phase == WIRE_BOUND && playerBoundTexture < 0) || wire.phase == WIRE_CLASH) {
                int ax = (int)wire.groundX + shakeX;
                int ay = (int)wire.groundY + shakeY;
                int wx = (int)wire.x + shakeX;
                int wy = (int)wire.y + shakeY;
                // 予告線と同時に地面から尾を伸ばす。予告中は描画のみ。
                if (wire.phase == WIRE_WARNING) {
                    float rise = (float)(wire.timer + 1) / kTailRiseFrames;
                    if (rise > 1.0f) rise = 1.0f;
                    wx = ax;
                    wy = ay + (int)((kGroundY - kWireAreaHeight - wire.groundY) * rise);
                }
                // 予告開始から4コマを一度だけ再生し、伸びきった状態を維持する。
                // 捕獲判定後に状態が変わっても、攻撃画像を最後まで再生する。
                int tailAttackElapsed = wire.phase == WIRE_FLYING ? wire.timer : wire.timer + kTailGrabFrame;
                if (tailAttackTexture >= 0 && wire.phase != WIRE_WARNING &&
                    (wire.phase == WIRE_FLYING || wire.phase == WIRE_CLASH ||
                        tailAttackElapsed < kTailAttackFrames * kTailAttackFrameDuration)) {
                    int frame = tailAttackElapsed / kTailAttackFrameDuration;
                    if (frame >= kTailAttackFrames) frame = kTailAttackFrames - 1;
                    // 根元を地面に固定。元画像は左へ振るため、右側の相手には左右反転する。
                    const bool flip = tailAttackFlip;
                    int left = ax - (flip ? kTailAttackWidth - 274 : 274);
                    int right = left + kTailAttackWidth;
                    int top = ay - kTailAttackHeight;
                    Novice::DrawQuad(flip ? right : left, top, flip ? left : right, top,
                        flip ? right : left, ay, flip ? left : right, ay,
                        frame * kTailAttackWidth, 0, kTailAttackWidth, kTailAttackHeight,
                        tailAttackTexture, 0xFFFFFFFFu);
                }
                else if (tailTexture >= 0 && (wire.phase == WIRE_WARNING || wire.phase == WIRE_FLYING)) {
                    int frame = wire.phase == WIRE_WARNING ? wire.timer / kTailSpriteFrameDuration : kTailSpriteFrames - 1;
                    if (frame >= kTailSpriteFrames) frame = kTailSpriteFrames - 1;
                    // 各コマの下端を地面に固定する。描画倍率は1.0。
                    int left = ax - kTailSpriteSize / 2;
                    int top = ay - kTailSpriteSize;
                    Novice::DrawQuad(left, top, left + kTailSpriteSize, top,
                        left, ay, left + kTailSpriteSize, ay,
                        frame * kTailSpriteSize, 0, kTailSpriteSize, kTailSpriteSize,
                        tailTexture, 0xFFFFFFFFu);
                }
                else {
                    // 拘束中、または攻撃画像が読み込めない場合は従来の曲線描画を使用する。
                    // 曲線に沿って鱗の節を描き、捕まえに来る尾を表現する。
                    float bend = wire.phase == WIRE_BOUND ? 48.0f : 65.0f;
                    float side = player.x + kPlayerHalfWidth < wire.groundX ? 1.0f : -1.0f;
                    for (int i = 0; i <= 24; ++i) {
                        float t = i / 24.0f;
                        float x = ax + (wx - ax) * t + side * bend * sinf(t * 3.14159265f);
                        float y = ay + (wy - ay) * t - 35.0f * sinf(t * 3.14159265f);
                        int r = 19 - (int)(t * 10.0f);
                        Novice::DrawEllipse((int)x, (int)y, r, r, 0.0f, 0xD9A64AFFu, kFillModeSolid);
                        Novice::DrawEllipse((int)x, (int)y, r - 3, r - 3, 0.0f, 0x39343EFFu, kFillModeSolid);
                    }
                }
                // 出現時の土煙。
                if (wire.phase == WIRE_WARNING && wire.timer < kTailRiseFrames) {
                    for (int i = 0; i < 12; ++i) {
                        int dx = (i - 6) * (5 + wire.timer * 2);
                        int dy = (i % 4 + 1) * wire.timer * 3;
                        Novice::DrawEllipse(ax + dx, (int)kGroundY + shakeY - dy,
                            5 + i % 4, 4, 0.0f, 0xBBA078AAu, kFillModeSolid);
                    }
                }
            }
            if (wire.phase == WIRE_BOUND) {
                // 捕まった後はカウンター不可。ワイヤーの接触前にHを押す。
                int cx = (int)(player.x + kPlayerHalfWidth) + shakeX;
                int cy = (int)(player.y + kPlayerHalfHeight) + shakeY;
                int r = 38;
                // 胴体に巻き付く尾を描画する。
                if (playerBoundTexture < 0) Novice::DrawEllipse(cx, cy, r, 15, 0.0f,
                    0xD9A64AFFu, kFillModeWireFrame);
                Novice::ScreenPrintf(470, 135, "BOUND! ATTACK BEFORE CONTACT NEXT TIME");
                Novice::ScreenPrintf(500, 160, "TAIL TIMER: %d", wire.timer);
            }
            if (wireEscapeEffect > 0) {
                int cx = (int)(player.x + kPlayerHalfWidth) + shakeX;
                int cy = (int)(player.y + kPlayerHalfHeight) + shakeY;
                int elapsed = 30 - wireEscapeEffect;
                int radius = 20 + elapsed * 9;
                Novice::DrawEllipse(cx, cy, radius, radius, 0.0f,
                    WithAlpha(0x9CEFFFFFu, wireEscapeEffect * 8), kFillModeWireFrame);
                Novice::ScreenPrintf(530, 200, "CLASH WIN!");
            }
            // 突進予告中と落雷前は着弾地点に金色の予告リングを表示する。
            if (rushLightningReady && (charge.phase == CHARGE_WARNING ||
                charge.phase == CHARGE_LEAVE || charge.phase == CHARGE_RUSH)) {
                for (int i = 0; i < (bossPhase == 2 ? kRushLightningCount : kPhase1LightningCount); ++i) {
                    const bool pending = charge.phase != CHARGE_RUSH ||
                        charge.timer < 1 + i * kRushLightningInterval;
                    if (pending) {
                        int cx = (int)lightningX[i] + shakeX;
                        int cy = (int)kGroundY + shakeY;
                        int alpha = 110 + (int)(65.0f * sinf((float)charge.timer * 0.2f));
                        Novice::DrawEllipse(cx, cy, 48, 12, 0.0f,
                            WithAlpha(0xFF9CD800u, alpha), kFillModeWireFrame);
                    }
                }
            }
            // 2枚の画像を通常合成＋加算合成で重ね、最大4本の雷を描画する。
            for (int i = 0; i < kRushLightningCount; ++i) {
                DrawImageLightning(lightningTexture1, lightningTexture2,
                    lightningX[i] + shakeX, kGroundY + shakeY, lightningTimer[i]);
            }

            // 龍のブレス：予告時は口元に炎を集め、発射中はうねる炎・火の粉・着弾炎を描画。
            // 見た目だけを変更。DragonBreathの長さ、方向、当たり判定には触れない。
            DrawDragonFireBreath(breath, breathCircleTexture, shakeX, shakeY, bossPhase == 2);
            DrawDragonFireBreath(breathSecond, breathCircleTexture, shakeX, shakeY, bossPhase == 2);
            DrawDragonFireBreath(breathThird, breathCircleTexture, shakeX, shakeY, bossPhase == 2);
            // maru.pngを加算合成で重ねて、炎に光の層を追加する。
            DrawBreathGlow(breath, maruTexture, shakeX, shakeY, bossPhase == 2);
            DrawBreathGlow(breathSecond, maruTexture, shakeX, shakeY, bossPhase == 2);
            DrawBreathGlow(breathThird, maruTexture, shakeX, shakeY, bossPhase == 2);
            if (breath.hitFlash > 0 || breathSecond.hitFlash > 0 || breathThird.hitFlash > 0) {
                Novice::ScreenPrintf(475, 215, "BREATH HIT! (TEST INVINCIBLE)");
            }

            if (dashDodgeEffect > 0) {
                Novice::ScreenPrintf(520, 240, "DASH DODGE!");
                Novice::DrawEllipse((int)(player.x + kPlayerHalfWidth) + shakeX,
                    (int)(player.y + kPlayerHalfHeight) + shakeY, 40, 48, 0.0f,
                    WithAlpha(0x78EFFFFFu, dashDodgeEffect * 11), kFillModeWireFrame);
            }

            // 反射弾の残像を弾本体より先に描く（青い光の軌跡）。
            // 新しい残像ほど大きく明るく、古い残像ほど小さく透明にする。
            for (int i = 0; i < kMaxBullets; ++i) {
                const Bullet& b = bullets[i];
                if (!b.active || !b.reflected) continue;
                for (int j = b.trailCount - 1; j >= 0; --j) {
                    float fade = (float)(kTrailLength - j) / (float)kTrailLength;
                    int radius = 2 + (int)((b.dashReflected ? 8.0f : 5.0f) * fade);
                    int alpha = (int)((b.dashReflected ? 235.0f : 160.0f) * fade);
                    int x = (int)b.trail[j].x + shakeX;
                    int y = (int)b.trail[j].y + shakeY;
                    // 外側の淡い光と中心の明るい光を重ねる
                    Novice::DrawEllipse(x, y, radius + 3, radius + 3, 0.0f,
                        WithAlpha(b.dashReflected ? 0xB2F5FF00u : 0x379BFF00u, alpha / 3), kFillModeSolid);
                    Novice::DrawEllipse(x, y, radius, radius, 0.0f,
                        WithAlpha(b.dashReflected ? 0xE5FFFFFFu : 0x86E9FF00u, alpha), kFillModeSolid);
                }
            }
            // 巨大魔力球のチャージ中は、龍の口元に金色の光が集まる。
            if (giantChargeTimer > 0) {
                float t = (float)giantChargeTimer / (float)kGiantChargeFrames;
                float cx = boss.x + kDragonMouthOffsetX + shakeX;
                float cy = boss.y + kDragonMouthY + shakeY;
                int r = (int)(16.0f + 52.0f * t);
                Novice::SetBlendMode(kBlendModeAdd);
                // チャージ中も maru.png の光が徐々に大きくなる。
                DrawGiantOrbGlow(cx, cy, (float)r, maruTexture,
                    (float)giantChargeTimer, false);
                if (giantOrbTexture >= 0) {
                    const float size = (float)r * 2.0f;
                    Novice::DrawSprite((int)(cx - r), (int)(cy - r), giantOrbTexture,
                        size / 256.0f, size / 256.0f, 0.0f,
                        WithAlpha(0xFFD34AFFu, 205));
                }
                else {
                    Novice::DrawEllipse((int)cx, (int)cy, r, r, 0.0f,
                        WithAlpha(0xFFD34AFFu, 185), kFillModeSolid);
                }
                Novice::SetBlendMode(kBlendModeNormal);
                Novice::ScreenPrintf(850, 120, "GIANT MAGIC CHARGE!");
            }
            // ボスの弾（巨大魔力球は金色、反射後は青い加算発光）
            for (int i = 0; i < kMaxBullets; ++i) {
                if (bullets[i].active && bullets[i].giant) {
                    const Bullet& b = bullets[i];
                    int x = (int)b.x + shakeX, y = (int)b.y + shakeY;
                    unsigned int outerColor = b.reflected ? (b.reflectLevel == 3 ? 0xB2F5FF00u : 0x247DFF00u) : 0xFFAA2200u;
                    // 出現時は小さく、24Fで一回転しながら元のサイズまで大きくなる。
                    // 位置・追尾速度は変更せず、当たり判定は本体の拡大に合わせる。
                    float appearT = (float)b.appearanceTimer / (float)kGiantAppearFrames;
                    if (appearT > 1.0f) appearT = 1.0f;
                    const float easedT = appearT * appearT * (3.0f - 2.0f * appearT);
                    const float appearScale = 0.15f + 0.85f * easedT;
                    const float spinAngle = (1.0f - easedT) * -6.2831853f +
                        (float)giantGlowFrame * 0.018f; // 登場後もゆっくり回転
                    const float visibleRadius = kGiantRadius * appearScale;
                    Novice::SetBlendMode(kBlendModeAdd);
                    // ブレス用 maru.png の発光も本体の拡大に合わせる。
                    DrawGiantOrbGlow((float)x, (float)y, visibleRadius,
                        maruTexture, (float)giantGlowFrame + (float)i * 3.0f,
                        b.reflectLevel >= 2, b.reflected);
                    Novice::DrawEllipse(x, y, (int)(90.0f * appearScale),
                        (int)(90.0f * appearScale), 0.0f,
                        WithAlpha(outerColor, 35), kFillModeSolid);
                    // kougeki1.png を中心基準で回転・拡大描画する。
                    if (giantOrbTexture >= 0) {
                        const float drawSize = visibleRadius * 2.0f;
                        const unsigned int orbColor = b.reflectLevel == 3 ? 0xE5FFFFFFu :
                            (b.reflectLevel == 2 ? 0xB2F5FFFFu : (b.reflected ? 0x6FDFFFFFu : 0xFFD34AFFu));
                        // DrawSpriteの回転基準による位置ずれを防ぐため、
                        // 魔法陣の4頂点を弾の中心座標を基準に回転させて描画する。
                        const float half = drawSize * 0.5f;
                        const float cs = cosf(spinAngle);
                        const float sn = sinf(spinAngle);
                        const float centerX = b.x + (float)shakeX;
                        const float centerY = b.y + (float)shakeY;
                        const float localX[4] = { -half, half, -half, half };
                        const float localY[4] = { -half, -half, half, half };
                        int px[4], py[4];
                        for (int v = 0; v < 4; ++v) {
                            px[v] = (int)roundf(centerX + localX[v] * cs - localY[v] * sn);
                            py[v] = (int)roundf(centerY + localX[v] * sn + localY[v] * cs);
                        }
                        Novice::DrawQuad(px[0], py[0], px[1], py[1],
                            px[2], py[2], px[3], py[3],
                            0, 0, 256, 256, giantOrbTexture, orbColor);
                    }
                    else {
                        // 読み込みに失敗した場合も攻撃が見えるよう円で代替する。
                        Novice::DrawEllipse(x, y, (int)(65.0f * appearScale),
                            (int)(65.0f * appearScale), 0.0f,
                            WithAlpha(b.reflected ? 0x2EAFFF00u : 0xFFB52A00u, 125), kFillModeSolid);
                        Novice::DrawEllipse(x, y, (int)(46.0f * appearScale),
                            (int)(46.0f * appearScale), 0.0f,
                            WithAlpha(b.reflected ? 0x87E5FF00u : 0xFFE88A00u, 185), kFillModeSolid);
                    }
                    Novice::SetBlendMode(kBlendModeNormal);
                }
                else if (bullets[i].active) {
                    Novice::DrawEllipse((int)bullets[i].x + shakeX, (int)bullets[i].y + shakeY,
                        bullets[i].dashReflected ? 11 : 8, bullets[i].dashReflected ? 11 : 8, 0.0f,
                        bullets[i].dashReflected ? 0xE5FFFFFFu : (bullets[i].reflected ? 0x70DFFFFFu : 0xFFD16AFFu), kFillModeSolid);
                }
            }
            // ボスと弾より手前にカウンターの光を描画
            DrawCounterEffect(counterEffect, shakeX, shakeY);
            // 強化反射弾がボスに当たった際の青白い爆発
            if (specialImpactTimer > 0) {
                int elapsed = kDashCounterImpactFrames - specialImpactTimer;
                int cx = (int)specialImpactX + shakeX;
                int cy = (int)specialImpactY + shakeY;
                int alpha = 255 * specialImpactTimer / kDashCounterImpactFrames;
                for (int i = 0; i < 3; ++i) {
                    int radius = 15 + elapsed * 9 - i * 20;
                    if (radius > 0) Novice::DrawEllipse(cx, cy, radius, radius, 0.0f,
                        WithAlpha(0xA8EFFFFFu, alpha - i * 30), kFillModeWireFrame);
                }
                if (elapsed < 6) {
                    int len = 100 - elapsed * 12;
                    Novice::DrawLine(cx - len, cy, cx + len, cy, WithAlpha(0xFFFFFFFFu, alpha));
                    Novice::DrawLine(cx, cy - len, cx, cy + len, WithAlpha(0xFFFFFFFFu, alpha));
                }
            }
            // 最前面のキャラクターレイヤー：ボス・しっぽ・ブレス・弾より後に描画する。
            // プレイヤー（青い矩形）
            // 画像の足元を当たり判定の下端に合わせる。空中・拘束中は待機画像を使用。
            const bool run = playerRunning && player.onGround && dashTimer == 0 &&
                wire.phase != WIRE_BOUND && wire.phase != WIRE_CLASH && awakeningTimer == 0;
            // 攻撃を優先し、既存の斬撃タイマーに合わせて4コマを一度だけ再生する。
            const int attackTexture = swordComboStage == 3
                ? (player.direction == 1 ? playerAttack3R : playerAttack3L)
                : swordComboStage == 2
                ? (player.direction == 1 ? playerAttack2R : playerAttack2L)
                : (player.direction == 1 ? playerAttackR : playerAttackL);
            const bool clashing = wire.phase == WIRE_CLASH;
            const bool attacking = (swordSwingTimer > 0 || clashing) && attackTexture >= 0;
            const bool clashSprite = clashing && playerClashTexture >= 0;
            const int texture = clashSprite ? playerClashTexture : attacking ? attackTexture : (run ? (player.direction == 1 ? playerRunR : playerRunL)
                : (player.direction == 1 ? playerIdleR : playerIdleL));
            int frame = run ? (playerAnimTimer / kPlayerRunDuration) % kPlayerRunFrames
                : (playerAnimTimer / kPlayerIdleDuration) % kPlayerIdleFrames;
            if (attacking) {
                // 鍔迫り合い中は攻撃画像を4Fごとに繰り返す（描画のみ）。
                frame = clashing ? (wire.timer / 4) % kPlayerAttackFrames
                    : (kSwordSwingFrames - swordSwingTimer) * kPlayerAttackFrames / kSwordSwingFrames;
                if (frame < 0) frame = 0;
                if (frame >= kPlayerAttackFrames) frame = kPlayerAttackFrames - 1;
            }
            const int size = (int)(kPlayerFrameSize * kPlayerDrawScale);
            if (clashSprite) frame = 0; // 専用画像は1コマ固定
            const int sourceWidth = (attacking || clashSprite) ? kPlayerAttackWidth : kPlayerFrameSize;
            const int drawWidth = (int)(sourceWidth * kPlayerDrawScale);
            // 攻撃画像の本体は右向きでx=140付近、左向きでx=116付近。
            // 待機画像と本体位置を合わせ、斬撃の余白で位置がずれないようにする。
            const float anchorX = clashSprite ? 128.0f
                : attacking ? (swordComboStage == 3 ? (player.direction == 1 ? 100.0f : 156.0f) : swordComboStage == 2 ? (player.direction == 1 ? 106.0f : 150.0f) : (player.direction == 1 ? 140.0f : 116.0f)) : 64.0f;
            const int px = (int)(player.x + kPlayerHalfWidth - anchorX * kPlayerDrawScale) + shakeX;
            const int py = (int)(player.y + kPlayerHeight - size) + shakeY;
            const bool boundSprite = wire.phase == WIRE_BOUND && playerBoundTexture >= 0;
            if (boundSprite) {
                // 拘束画像は等倍で描画し、下端をプレイヤーの足元に合わせる。
                const int boundFrame = (wire.timer / kBoundSpriteDuration) % kBoundSpriteFrames;
                const int bx = (int)(player.x + kPlayerHalfWidth - 128.0f) + shakeX;
                const int by = (int)(player.y + kPlayerHeight - kBoundSpriteSize) + shakeY;
                Novice::DrawQuad(bx, by, bx + kBoundSpriteSize, by,
                    bx, by + kBoundSpriteSize, bx + kBoundSpriteSize, by + kBoundSpriteSize,
                    boundFrame * kBoundSpriteSize, 0, kBoundSpriteSize, kBoundSpriteSize,
                    playerBoundTexture, 0xFFFFFFFFu);
            }
            else if (texture >= 0) {
                // 専用画像は右向き。左向きでは描画頂点を反転する。
                const bool flipClash = clashSprite && player.direction == -1;
                const int left = flipClash ? px + drawWidth : px;
                const int right = flipClash ? px : px + drawWidth;
                Novice::DrawQuad(left, py, right, py, left, py + size, right, py + size,
                    frame * sourceWidth, 0, sourceWidth, kPlayerFrameSize,
                    texture, player.invincibleTimer > 0 && (player.invincibleTimer / 4) % 2 ? 0xFF777780u : 0xFFFFFFFFu);
            }
            else {
                Novice::DrawBox((int)player.x + shakeX, (int)player.y + shakeY, (int)kPlayerWidth, (int)kPlayerHeight,
                    0.0f, 0x66BFFFFF, kFillModeSolid);
            }
            // 蹴りの衝撃波：前方へ移動しながら三日月状に拡大・消滅する。
            // 当たり判定は持たない。発生時の向きと座標を保持する。
            if (kickWave.timer > 0) {
                const int elapsed = kKickWaveFrames - kickWave.timer;
                const float t = (float)elapsed / kKickWaveFrames;
                const float cx = kickWave.x + kickWaveDirection * elapsed * kKickWaveSpeed + shakeX;
                const float cy = kickWave.y + shakeY;
                const float rx = 18.0f + 28.0f * t;
                const float ry = 30.0f + 65.0f * t;
                const int alpha = (int)(230.0f * (1.0f - t));
                Novice::SetBlendMode(kBlendModeAdd);
                for (int layer = 0; layer < 3; ++layer) {
                    const float offset = (float)layer * 5.0f;
                    const unsigned int color = WithAlpha(layer == 0 ? 0xC5F4FF00u : 0x247BFF00u,
                        layer == 0 ? alpha : alpha / 2);
                    for (int i = 0; i < 24; ++i) {
                        const float a = -1.35f + 2.7f * i / 24.0f;
                        const float b = -1.35f + 2.7f * (i + 1) / 24.0f;
                        Novice::DrawLine(
                            (int)(cx + kickWaveDirection * (cosf(a) * rx - offset)), (int)(cy + sinf(a) * ry),
                            (int)(cx + kickWaveDirection * (cosf(b) * rx - offset)), (int)(cy + sinf(b) * ry), color);
                    }
                }
                Novice::SetBlendMode(kBlendModeNormal);
            }
            // 拘束中はプレイヤーの手前にも尾を描き、巻き付きを表現する。
            if (wire.phase == WIRE_BOUND && !boundSprite) {
                for (int i = 0; i <= 16; ++i) {
                    float a = 3.14159265f * i / 16.0f;
                    int x = (int)(player.x + kPlayerHalfWidth + cosf(a) * 30.0f) + shakeX;
                    int y = (int)(player.y + 20.0f + sinf(a) * 12.0f) + shakeY;
                    Novice::DrawEllipse(x, y, 9, 8, 0.0f, 0xD9A64AFFu, kFillModeSolid);
                    Novice::DrawEllipse(x, y, 6, 5, 0.0f, 0x39343EFFu, kFillModeSolid);
                }
            }
            // プレイヤーの前側に剣を描画（左右反転・ダッシュ追従・画面シェイク対応）
            // 画像に刀が含まれるため、試作の剣は攻撃中だけ表示する。
            if (!boundSprite && !clashing && ((!attacking && swordSwingTimer > 0) || texture < 0)) DrawSword(player, swordSwingTimer, shakeX, shakeY);
            // 鍔迫り合い中は刀としっぽの接点に火花を描画する。
            if (wire.phase == WIRE_CLASH) {
                // 攻撃画像がない場合だけ試作の剣を表示する。
                if (!attacking && !clashSprite) DrawSword(player, 0, shakeX, shakeY);
                int cx = (int)wire.x + shakeX, cy = (int)wire.y + shakeY;
                for (int i = 0; i < 12; ++i) {
                    float angle = i * 0.523599f + wire.timer * 0.13f;
                    int r = 15 + (i * 7 + wire.timer * 3) % 30;
                    Novice::DrawLine(cx, cy, cx + (int)(cosf(angle) * r), cy + (int)(sinf(angle) * r), 0xFFE9A0FFu);
                }
                Novice::DrawBox(760, 400, 400, 24, 0.0f, 0x252535FFu, kFillModeSolid);
                Novice::DrawBox(760, 400, 400 * wire.clashPower / kClashGoal, 24, 0.0f, 0x55CFFFFFu, kFillModeSolid);
                Novice::ScreenPrintf(760, 365, "CLASH! PRESS H / R2 REPEATEDLY");
                Novice::ScreenPrintf(760, 430, "TIME %.1f", (kClashFrames - wire.timer) / 60.0f);
            }
            // F1：プレイヤー・敵弾・拘束・落雷・突進の判定を可視化。
            if (showHitboxes) {
                Novice::DrawBox((int)player.x + shakeX, (int)player.y + shakeY,
                    (int)kPlayerWidth, (int)kPlayerHeight, 0.0f, 0x55FF88FFu, kFillModeWireFrame);
                for (int i = 0; i < kMaxBullets; ++i) {
                    const Bullet& b = bullets[i];
                    if (!b.active) continue;
                    float t = fminf(1.0f, (float)b.appearanceTimer / kGiantAppearFrames);
                    int r = (int)(b.giant ? kGiantRadius * (0.15f + 0.85f * t * t * (3.0f - 2.0f * t)) : 8.0f);
                    Novice::DrawEllipse((int)b.x + shakeX, (int)b.y + shakeY, r, r, 0.0f, 0xFF5555FFu, kFillModeWireFrame);
                }
                if (wire.phase == WIRE_WARNING || wire.phase == WIRE_FLYING)
                    Novice::DrawBox((int)(wire.groundX - kWireAreaWidth * 0.5f) + shakeX, (int)(kGroundY - kWireAreaHeight) + shakeY,
                        (int)kWireAreaWidth, (int)kWireAreaHeight, 0.0f, 0xFFAA55FFu, kFillModeWireFrame);
                if (charge.phase == CHARGE_RUSH)
                    Novice::DrawBox((int)charge.x + shakeX, (int)charge.y + shakeY, (int)kChargeWidth, (int)kChargeHeight, charge.angle, 0xFF5555FFu, kFillModeWireFrame);
                // 通常時の龍の被攻撃判定も可視化する。
                if (defeatTimer < 0 && bossIntroTimer >= kBossIntroFrames &&
                    charge.phase != CHARGE_LEAVE && charge.phase != CHARGE_RUSH &&
                    charge.phase != CHARGE_FALL && charge.phase != CHARGE_DOWN &&
                    charge.phase != CHARGE_GETUP) {
                    const bool warningImage = charge.phase == CHARGE_WARNING && chargePrepTexture >= 0;
                    Novice::DrawBox((int)kBossIdleDrawX + (warningImage ? shakeX : 0),
                        0 + (warningImage ? shakeY : 0),
                        warningImage ? 450 : (int)(kBossIdleFrameWidth * kBossIdleScaleX), kBossIdleFrameHeight, 0.0f, 0xFF5555FFu, kFillModeWireFrame);
                }
                // ダウン中は画像と同じ範囲を表示する。
                if (charge.phase == CHARGE_DOWN)
                    Novice::DrawBox(dragonDownX + shakeX, dragonDownY + shakeY,
                        kDragonDownWidth, kDragonDownHeight, 0.0f, 0xFF5555FFu, kFillModeWireFrame);
                Novice::ScreenPrintf(30, 230, "F1 HITBOX ON");
            }
            // 通常攻撃の判定をデバッグ表示（当たり判定と見た目の調整用）
            if (showHitboxes && normalSwordActive && swordSwingTimer <= kSwordHitStart &&
                swordSwingTimer >= kSwordHitEnd) {
                float hitX = player.direction == 1
                    ? player.x + kPlayerHalfWidth : player.x + kPlayerHalfWidth - kSwordHitWidth;
                float hitY = player.y + kPlayerHalfHeight - kSwordHitHeight * 0.5f;
                Novice::DrawBox((int)hitX + shakeX, (int)hitY + shakeY,
                    (int)kSwordHitWidth, (int)kSwordHitHeight, 0.0f,
                    0x66EFFFFFu, kFillModeWireFrame);
            }
            // 全画面フラッシュは最前面。徐々に透明にして視界を戻す。
            if (specialFlashTimer > 0) {
                int alpha = 165 * specialFlashTimer / kDashCounterFlashFrames;
                Novice::DrawBox(0, 0, kWidth, kHeight, 0.0f,
                    WithAlpha(0xE8FFFFFFu, alpha), kFillModeSolid);
            }
            if (defeatTimer < 0) {
                Novice::ScreenPrintf(30, 30, "A/D : MOVE  SPACE : JUMP  SHIFT : DASH  H : ATTACK / COUNTER");
                Novice::ScreenPrintf(30, 55, "H PRESS : 8F COUNTER WINDOW");
                if (justWindow) Novice::ScreenPrintf(30, 105, "JUST COUNTER WINDOW");
                Novice::ScreenPrintf(30, 155, "AIR DASH: HOLD W (UP) / S (DOWN) + SHIFT");
                Novice::ScreenPrintf(30, 180, "WIRE: PRESS H WHEN THE RING TURNS BLUE!");
                Novice::ScreenPrintf(30, 205, "DASH: INVINCIBLE VS BREATH / WIRE / BULLETS");
                if (dashCooldown > 0) Novice::ScreenPrintf(30, 130, "DASH COOLDOWN: %d", dashCooldown);
                else Novice::ScreenPrintf(30, 130, "DASH READY");
                if (counterEffect.timer > 0 && counterEffect.enhanced)
                    Novice::ScreenPrintf(475, 100, "DASH JUST COUNTER!");
                // カウンター文字は画面演出・プレイヤーより前面に描画する。
                DrawCounterText(counterText, parryTexture, perfectTexture, breakTexture);
                // プレイヤーHPゲージ（画面左下に固定）
                Novice::DrawBox(30, 990, 406, 30, 0.0f, 0xB9D8E8FFu, kFillModeSolid);
                Novice::DrawBox(33, 993, 400, 24, 0.0f, 0x292331FFu, kFillModeSolid);
                if (player.hp > 0) {
                    Novice::DrawBox(33, 993, 400 * player.hp / kPlayerMaxHP, 24,
                        0.0f, player.hp <= 25 ? 0xEF5050FFu : 0x45BCEAFFu, kFillModeSolid);
                }
                Novice::ScreenPrintf(33, 965, "PLAYER HP %d / %d", player.hp, kPlayerMaxHP);
            } // 撃破中は戦闘UIを非表示
            // ボスHPゲージ：画面上部に固定し、画面シェイクの影響を受けない。
            if (bossIntroTimer >= kBossIntroMoveEnd && defeatTimer < 0) {
                const int hpBarX = 560;
                const int hpBarY = 22;
                const int hpBarWidth = 800;
                const int hpBarHeight = 24;
                float introHp = (float)(bossIntroTimer - kBossIntroMoveEnd) /
                    (float)(kBossIntroFrames - kBossIntroMoveEnd);
                if (introHp > 1.0f) introHp = 1.0f;
                const int maxHP = bossPhase == 2 ? kBossPhase2MaxHP : kBossMaxHP;
                const float hpRatio = (float)boss.hp / (float)maxHP * introHp;
                Novice::DrawBox(hpBarX - 3, hpBarY - 3, hpBarWidth + 6,
                    hpBarHeight + 6, 0.0f, 0xB9D8E8FFu, kFillModeSolid);
                Novice::DrawBox(hpBarX, hpBarY, hpBarWidth, hpBarHeight,
                    0.0f, 0x292331FFu, kFillModeSolid);
                if (boss.hp > 0) {
                    Novice::DrawBox(hpBarX, hpBarY, (int)(hpBarWidth * hpRatio),
                        hpBarHeight, 0.0f, 0xD83C52FFu, kFillModeSolid);
                }
                Novice::ScreenPrintf(hpBarX + 330, hpBarY + 4,
                    "HP %d / %d", boss.hp, maxHP);
                Novice::ScreenPrintf(hpBarX, hpBarY + 32, "PHASE %d / 2", bossPhase);
            } // 登場後にHPゲージを表示

            if (defeatTimer >= 0) {
                // 最後の閃光は一度だけ。終盤は暗転してクリア画面につなぐ。
                if (defeatTimer < 18) {
                    Novice::DrawBox(0, 0, kWidth, kHeight, 0.0f,
                        WithAlpha(0xFFF4D8FFu, 150 * (18 - defeatTimer) / 18), kFillModeSolid);
                }
                if (defeatTimer >= 240) {
                    int a = (defeatTimer - 240) * 255 / 60;
                    Novice::DrawBox(0, 0, kWidth, kHeight, 0.0f,
                        WithAlpha(0x151826FFu, a), kFillModeSolid);
                    // ScreenPrintfは透明度を指定できないため文字は固定表示。
                    Novice::ScreenPrintf(920, 510, "CLEAR");
                }
            }
            if (awakeningTimer > 0) {
                // 覚醒の暗転と赤い閃光。最後に視界を戻す。
                int elapsed = kAwakeningFrames - awakeningTimer;
                int alpha = elapsed < 30 ? elapsed * 4 : awakeningTimer < 30 ? awakeningTimer * 4 : 120;
                Novice::DrawBox(0, 0, kWidth, kHeight, 0.0f, WithAlpha(0x30000800u, alpha), kFillModeSolid);
                if (elapsed >= 55 && elapsed < 70) {
                    Novice::DrawBox(0, 0, kWidth, kHeight, 0.0f,
                        WithAlpha(0xFFB0A000u, (70 - elapsed) * 12), kFillModeSolid);
                }
                Novice::ScreenPrintf(850, 510, "DRAGON AWAKENING");
                Novice::ScreenPrintf(890, 540, "PHASE 2");
            }
            if (hitStopTimer > 0) Novice::ScreenPrintf(30, 80, "HIT STOP");
            else if (slowTimer > 0) Novice::ScreenPrintf(30, 80, "SLOW MOTION 25%%");
            break;
        }
        case SCENE_GAMEOVER:
            Novice::ScreenPrintf(860, 510, "GAME OVER");
            break;
        case SCENE_CLEAR:
            Novice::ScreenPrintf(860, 510, "GAME CLEAR");
            break;
        case SCENE_CREDITS:
            Novice::ScreenPrintf(910, 400, "CREDITS");
            // ここに制作者名・素材提供元
            Novice::ScreenPrintf(810, 530, "Created by: (your name)");
            Novice::ScreenPrintf(800, 650, "Press ENTER to return to TITLE");
            break;
        }
        if (currentScene == SCENE_GAMEOVER || currentScene == SCENE_CLEAR) {
            Novice::ScreenPrintf(810, 590, "Press ENTER to change scene");
        }

        // ===== コントローラー入力デバッグ（全シーン共通） =====
        // 全シーンの描画後に表示し、背景に隠れないようにする。
        if (!(currentScene == SCENE_BOSS && defeatTimer >= 0)) {
            Novice::ScreenPrintf(20, 20, "DEBUG TEST");
            Novice::ScreenPrintf(20, 50, "Controller: %d", Controller::IsConnected() ? 1 : 0);
            Novice::ScreenPrintf(20, 80, "A Down: %d", Controller::IsDown(kPadButton10) ? 1 : 0);
            Novice::ScreenPrintf(20, 110, "A Pressed: %d", Controller::IsPressed(kPadButton10) ? 1 : 0);
            Novice::ScreenPrintf(20, 140, "Scene: %d", (int)currentScene);
            Novice::ScreenPrintf(20, 170, "Enter Key: %d", keys[DIK_RETURN] != 0);

        }
        /// ↑描画処理ここまで
        ///

        // フレームの終了
        Novice::EndFrame();

        // ESCキーが押されたらループを抜ける
        if (preKeys[DIK_ESCAPE] == 0 && keys[DIK_ESCAPE] != 0) {
            break;
        }
    }

    // ライブラリの終了
    // ゲーム終了時にもBGMを停止する。
    if (bossBgmVoice >= 0) {
        Novice::StopAudio(bossBgmVoice);
    }
    if (dragonBreathVoice >= 0) {
        Novice::StopAudio(dragonBreathVoice);
    }
    if (dragonRushVoice >= 0) {
        Novice::StopAudio(dragonRushVoice);
    }
    if (dragonBindVoice >= 0) {
        Novice::StopAudio(dragonBindVoice);
    }
    Novice::Finalize();
    return 0;
}
