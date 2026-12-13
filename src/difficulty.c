// difficulty.c - 難度系統實作（difficulties 分支）
// 五種難度的平衡配置 + 出怪排程（威脅值時間軸 + 隨機擾動）。
#include "difficulty.h"
#include <stdlib.h>

// 0~1 的隨機數
static float rand01(void)
{
    return (float)rand() / (float)RAND_MAX;
}

// ===== 五種難度配置 =====
// 平衡設計：
//  - 難度越高：敵人血/攻越厚、出怪越快、玩家收入越少、起始金錢越少。
//  - threatRamp 控制「時間推進→敵人變強」的速度。
static const DifficultyConfig configs[NUM_DIFFICULTIES] = {
    // name          hp   atk  spd  interval jitter income start threatRamp
    { "簡單",        0.7f, 0.7f, 0.90f, 4.5f, 1.0f, 1.20f, 250, 0.004f },
    { "普通",        1.0f, 1.0f, 1.00f, 3.5f, 0.8f, 1.00f, 200, 0.006f },
    { "困難",        1.4f, 1.3f, 1.05f, 2.8f, 0.7f, 0.90f, 180, 0.008f },
    { "極限",        1.8f, 1.6f, 1.10f, 2.2f, 0.6f, 0.85f, 160, 0.010f },
    { "噩夢",        2.4f, 2.0f, 1.15f, 1.6f, 0.5f, 0.80f, 150, 0.013f },
};

const DifficultyConfig* difficulty_config(Difficulty d)
{
    if (d < 0 || d >= NUM_DIFFICULTIES) d = DIFF_NORMAL;
    return &configs[d];
}

const char* difficulty_name(Difficulty d)
{
    if (d < 0 || d >= NUM_DIFFICULTIES) d = DIFF_NORMAL;
    return configs[d].name;
}

// ===== 出怪排程 =====

// 依難度與已進行時間決定敵人強度分級。
// 概念：「威脅值」隨時間上升（越晚越強），疊加難度基線與隨機擾動，
//       映射到五級強度。因此出怪強度「不固定」且隨過程escalate。
EnemyTier difficulty_pick_tier(Difficulty d, float elapsed)
{
    const DifficultyConfig *cfg = difficulty_config(d);

    // 威脅值：時間推進，上限 1.0
    float threat = elapsed * cfg->threatRamp;
    if (threat > 1.0f) threat = 1.0f;

    // 難度基線：高難度一開始就偏向較強的敵人
    float baseline = (float)d * 0.08f;

    // 綜合抽樣值（含隨機，避免每次都一樣）
    float roll = threat * 0.75f + baseline + rand01() * 0.25f;

    // 映射到五級強度
    if (roll < 0.20f) return ENEMY_TIER_1;
    if (roll < 0.45f) return ENEMY_TIER_2;
    if (roll < 0.68f) return ENEMY_TIER_3;
    if (roll < 0.88f) return ENEMY_TIER_4;
    return ENEMY_TIER_5;
}

// 計算下一次出怪間隔（不固定）。
// 概念：時間越晚出怪越快（最多加快 40%），再疊加隨機擾動，
//       並設下限避免後期疯狂連發。
float difficulty_next_interval(Difficulty d, float elapsed)
{
    const DifficultyConfig *cfg = difficulty_config(d);

    // 時間壓縮：180 秒後最多加快 40%
    float speedup = 1.0f - (elapsed / 180.0f);
    if (speedup < 0.6f) speedup = 0.6f;

    float interval = cfg->baseSpawnInterval * speedup;

    // 隨機擾動（±spawnJitter），讓出怪時間不固定
    interval += (rand01() * 2.0f - 1.0f) * cfg->spawnJitter;

    // 下限，避免後期间隔過短導致單位塞爆
    if (interval < 0.8f) interval = 0.8f;
    return interval;
}