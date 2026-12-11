// game.c - 遊戲邏輯實作
// 負責：初始化、主更新迴圈（被動收入、敵方出怪、單位移動與戰鬥、勝負判定）、出擊單位。
#include "game.h"
#include "difficulty.h"
#include <math.h>
#include <stddef.h>

#define INCOME_RATE        10.0f  // 被動收入基準（工人貓/秒），實際依難度倍率縮放
#define BASE_DAMAGE_MONEY  0.5f   // 對敵方基地每點傷害獲得的金錢
#define GRACE_TIME         2.0f   // 開場緩衝：前 2 秒不出怪，讓玩家準備

// 初始化遊戲狀態（依指定難度）
void game_init(Game *g, Difficulty diff)
{
    const DifficultyConfig *cfg = difficulty_config(diff);

    g->state = STATE_PLAYING;
    g->difficulty = diff;
    g->elapsedTime = 0.0f;
    g->money = cfg->startMoney;
    g->maxMoney = 9999;
    g->unitCount = 0;
    g->incomeAccrue = 0.0f;
    g->enemySpawnTimer = -GRACE_TIME;  // 開場緩衝
    g->enemySpawnInterval = difficulty_next_interval(diff, 0.0f);

    base_init(&g->playerBase, true);
    base_init(&g->enemyBase, false);

    for (int i = 0; i < MAX_UNITS; i++)
        g->units[i].alive = false;
}

// 依強度分級生成敵方單位（套用難度倍率）
void game_spawnEnemy(Game *g, EnemyTier tier)
{
    if (g->state != STATE_PLAYING) return;

    // 找一個空槽位
    int slot = -1;
    for (int i = 0; i < MAX_UNITS; i++)
    {
        if (!g->units[i].alive) { slot = i; break; }
    }
    if (slot < 0) return; // 已達單位上限

    Unit *u = &g->units[slot];
    float x = g->enemyBase.x + 60.0f;  // 敵方基地在左側，往前(右)生成
    unit_init(u, UNIT_ENEMY, 1, x, GROUND_Y);  // 往右移動

    // 套用強度分級基礎屬性（character 分支可細化）
    unit_apply_enemy_tier(u, tier);

    // 套用難度倍率
    const DifficultyConfig *cfg = difficulty_config(g->difficulty);
    u->maxHp  = (int)(u->maxHp * cfg->enemyHpMul);
    u->attack = (int)(u->attack * cfg->enemyAtkMul);
    u->speed *= cfg->enemySpeedMul;
    u->hp = u->maxHp;
}

// 出擊一個單位。side: 1=玩家方, -1=敵方
void game_spawnUnit(Game *g, UnitType type, int side)
{
    if (g->state != STATE_PLAYING) return;

    // 找一個空槽位
    int slot = -1;
    for (int i = 0; i < MAX_UNITS; i++)
    {
        if (!g->units[i].alive) { slot = i; break; }
    }
    if (slot < 0) return; // 已達單位上限

    Unit *u = &g->units[slot];
    // 我方基地在右側→往前(左)生成、往左走；敵方基地在左側→往前(右)生成、往右走
    float x, dir;
    if (side == 1) { x = g->playerBase.x - 60.0f; dir = -1; }
    else           { x = g->enemyBase.x + 60.0f;  dir = 1; }
    unit_init(u, type, dir, x, GROUND_Y);

    // 玩家方需檢查並扣除金錢
    if (side == 1)
    {
        if (g->money < u->cost) { u->alive = false; return; } // 錢不夠
        g->money -= u->cost;
    }
}

// 更新單一單位：尋找目標、攻擊或移動
static void update_unit(Game *g, Unit *u, float dt)
{
    // 以「單位類型」判斷陣營（不依賴 direction 正負，對調後仍正確）
    bool isPlayer = (u->type != UNIT_ENEMY);

    // 寻找最近的敵方單位（不同陣營）
    Unit *target = NULL;
    float bestDist = 1e9f;
    for (int i = 0; i < MAX_UNITS; i++)
    {
        Unit *e = &g->units[i];
        if (!e->alive) continue;
        if ((e->type != UNIT_ENEMY) == isPlayer) continue; // 同陣營跳過
        float dist = fabsf(e->x - u->x);
        if (dist < bestDist) { bestDist = dist; target = e; }
    }

    // 對方基地（我方打敵方基地，敵方打我方基地）
    Base *enemyBase = isPlayer ? &g->enemyBase : &g->playerBase;
    float baseDist = fabsf(enemyBase->x - u->x);

    bool engaged = false; // 是否交战中（在攻击范围内）

    if (target && bestDist <= u->range)
    {
        // 攻擊敵方單位
        engaged = true;
        if (u->cooldownTimer <= 0.0f)
        {
            target->hp -= u->attack;
            u->cooldownTimer = u->cooldown;
            audio_play_hit();
            if (target->hp <= 0) target->alive = false;
        }
    }
    else if (baseDist <= u->range)
    {
        // 攻擊敵方基地
        engaged = true;
        if (u->cooldownTimer <= 0.0f)
        {
            enemyBase->hp -= u->attack;
            u->cooldownTimer = u->cooldown;
            audio_play_hit();
            // 我方損傷敵方基地可獲得金錢
            if (isPlayer)
            {
                g->money += (int)(u->attack * BASE_DAMAGE_MONEY);
                if (g->money > g->maxMoney) g->money = g->maxMoney;
            }
        }
    }

    u->isAttacking = engaged;

    // 未交戰則前進
    if (!engaged)
        u->x += u->speed * u->direction * dt;

    // 冷卻計時
    if (u->cooldownTimer > 0.0f)
        u->cooldownTimer -= dt;
}

// 主更新迴圈
void game_update(Game *g, float dt)
{
    if (g->state != STATE_PLAYING) return;

    g->elapsedTime += dt;
    const DifficultyConfig *cfg = difficulty_config(g->difficulty);

    // 被動收入（依難度倍率縮放）
    g->incomeAccrue += INCOME_RATE * cfg->incomeMul * dt;
    if (g->incomeAccrue >= 1.0f)
    {
        int add = (int)g->incomeAccrue;
        g->money += add;
        g->incomeAccrue -= add;
        if (g->money > g->maxMoney) g->money = g->maxMoney;
    }

    // 敵方自動出怪（依難度排程：強度與間隔隨時間變化，不固定）
    g->enemySpawnTimer += dt;
    if (g->enemySpawnTimer >= g->enemySpawnInterval)
    {
        g->enemySpawnTimer = 0.0f;
        EnemyTier tier = difficulty_pick_tier(g->difficulty, g->elapsedTime);
        game_spawnEnemy(g, tier);
        // 計算下一次出怪間隔（含隨機擾動）
        g->enemySpawnInterval = difficulty_next_interval(g->difficulty, g->elapsedTime);
    }

    // 更新所有存活單位
    for (int i = 0; i < MAX_UNITS; i++)
    {
        if (g->units[i].alive)
            update_unit(g, &g->units[i], dt);
    }

    // 重新計算存活單位數
    int count = 0;
    for (int i = 0; i < MAX_UNITS; i++)
        if (g->units[i].alive) count++;
    g->unitCount = count;

    // 勝負判定
    if (g->playerBase.hp <= 0)
        g->state = STATE_LOSE;
    else if (g->enemyBase.hp <= 0)
        g->state = STATE_WIN;
}