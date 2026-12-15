// difficulty.c - 難度系統實作（difficulties 分支）
// 五種難度的平衡配置 + 出怪排程（威脅值時間軸 + 隨機擾動）。
#include "difficulty.h"
#include <stdlib.h>
#include <stdio.h>

// 0~1 的隨機數
static float rand01(void)
{
    return (float)rand() / (float)RAND_MAX;
}

// ===== 五種難度配置 =====
// 平衡設計：
//  - 難度越高：敵人血/攻越厚、出怪越快、玩家收入越少、起始金錢越少。
//  - threatRamp 控制「時間推進→敵人變強」的速度。
//  - minTier/maxTier 限制敵人強度範圍；healer/rusherChance 控制特殊行為出現率。
//  - eventInterval 控制特殊波次頻率（0=不觸發）。
static const DifficultyConfig configs[NUM_DIFFICULTIES] = {
    // name       hp   atk  spd  intv  jit  floor inc  start ramp   min max  heal  rush evInt evJit
    { "簡單",    0.4f, 0.3f, 0.70f, 7.0f, 1.0f, 0.90f, 1.50f, 400, 0.002f, 0, 1, 0.00f, 0.00f, 0.0f, 0.0f },
    { "普通",    1.0f,  1.0f,  1.00f, 3.5f, 0.8f, 0.65f, 1.00f, 250, 0.006f, 0, 2, 0.04f, 0.01f, 55.0f, 10.0f },
    { "困難",    1.3f, 1.25f, 1.00f, 3.0f, 0.7f, 0.60f, 0.95f, 250, 0.008f, 1, 3, 0.06f, 0.05f, 45.0f, 8.0f },
    { "極限",    1.55f, 1.45f, 1.02f, 2.7f, 0.6f, 0.62f, 0.95f, 250, 0.008f, 2, 4, 0.07f, 0.06f, 42.0f, 7.0f },
    { "噩夢",    1.8f, 1.6f, 1.05f, 2.3f, 0.5f, 0.60f, 0.95f, 250, 0.009f, 2, 4, 0.08f, 0.08f, 35.0f, 6.0f },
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
//       映射到五級強度，再限縮到該難度的 minTier~maxTier 範圍。
//       因此出怪強度「不固定」且隨過程escalate。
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
    int tier;
    if (roll < 0.20f)      tier = 0;
    else if (roll < 0.45f) tier = 1;
    else if (roll < 0.68f) tier = 2;
    else if (roll < 0.88f) tier = 3;
    else                   tier = 4;

    // 限縮到該難度的強度範圍
    if (tier < cfg->minTier) tier = cfg->minTier;
    if (tier > cfg->maxTier) tier = cfg->maxTier;
    return (EnemyTier)tier;
}

// 計算下一次出怪間隔（不固定）。
// 概念：時間越晚出怪越快（最多加快 40%），再疊加隨機擾動，
//       並設下限避免後期疯狂連發。
float difficulty_next_interval(Difficulty d, float elapsed)
{
    const DifficultyConfig *cfg = difficulty_config(d);

    // 時間壓縮：依難度下限決定後期最多加快多少
    float speedup = 1.0f - (elapsed / 180.0f);
    if (speedup < cfg->accelFloor) speedup = cfg->accelFloor;

    float interval = cfg->baseSpawnInterval * speedup;

    // 隨機擾動（±spawnJitter），讓出怪時間不固定
    interval += (rand01() * 2.0f - 1.0f) * cfg->spawnJitter;

    // 下限，避免後期出怪間隔過短導致單位塞爆
    if (interval < 1.5f) interval = 1.5f;
    return interval;
}

// ===== C：敵人行為指派 =====
// 依難度的 healerChance / rusherChance 決定這隻敵人的行為。
// 其餘為一般戰鬥。補血優先於突進（避免同時成立）。
UnitBehavior difficulty_assign_behavior(Difficulty d)
{
    const DifficultyConfig *cfg = difficulty_config(d);
    float r = rand01();
    if (r < cfg->healerChance)   return BEHAVIOR_HEALER;
    if (r < cfg->healerChance + cfg->rusherChance) return BEHAVIOR_RUSHER;
    return BEHAVIOR_FIGHTER;
}

// ===== B：特殊事件排程 =====
// 計算下一次特殊事件的間隔（含隨機擾動）。若 eventInterval<=0 回傳 0（不觸發）。
float difficulty_next_event_interval(Difficulty d)
{
    const DifficultyConfig *cfg = difficulty_config(d);
    if (cfg->eventInterval <= 0.0f) return 0.0f;
    float interval = cfg->eventInterval + (rand01() * 2.0f - 1.0f) * cfg->eventJitter;
    if (interval < 10.0f) interval = 10.0f; // 下限，避免事件連發
    return interval;
}

// ===== 關卡預覽：該難度會出現哪些敵人貓 =====
// 依 minTier~maxTier 與行為機率組出簡短描述，寫入 buf。
void difficulty_enemy_preview(Difficulty d, char *buf, int bufSize)
{
    const DifficultyConfig *cfg = difficulty_config(d);
    static const char *const tierNames[NUM_ENEMY_TIERS] = {
        "嘍嘍", "普通", "強", "精英", "王"
    };

    int pos = 0;
    pos += snprintf(buf + pos, bufSize - pos, "敵人：%s~%s",
                    tierNames[cfg->minTier], tierNames[cfg->maxTier]);
    if (cfg->healerChance > 0.0f)
        pos += snprintf(buf + pos, bufSize - pos, "、補血貓");
    if (cfg->rusherChance > 0.0f)
        pos += snprintf(buf + pos, bufSize - pos, "、突進兵");
    if (cfg->eventInterval > 0.0f)
        snprintf(buf + pos, bufSize - pos, "、特殊波次");
}