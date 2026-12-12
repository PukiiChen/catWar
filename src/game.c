// game.c - 遊戲邏輯實作
// 負責：初始化、主更新迴圈（被動收入、敵方出怪、單位移動與戰鬥、勝負判定）、出擊單位。
#include "game.h"
#include <math.h>
#include <stddef.h>

#define INCOME_RATE        10.0f  // 被動收入（工人貓/秒）
#define BASE_DAMAGE_MONEY  0.5f   // 對敵方基地每點傷害獲得的金錢
#define ENEMY_SPAWN_INTERVAL 3.0f // 敵方出怪間隔（秒）

// 初始化遊戲狀態
void game_init(Game *g)
{
    g->state = STATE_PLAYING;
    g->money = 200;
    g->maxMoney = 9999;
    g->unitCount = 0;
    g->incomeAccrue = 0.0f;
    g->enemySpawnTimer = 0.0f;
    g->enemySpawnInterval = ENEMY_SPAWN_INTERVAL;

    base_init(&g->playerBase, true);
    base_init(&g->enemyBase, false);

    for (int i = 0; i < MAX_UNITS; i++)
        g->units[i].alive = false;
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
    float x = (side == 1) ? g->playerBase.x + 60.0f
                          : g->enemyBase.x - 60.0f;
    unit_init(u, type, side, x, GROUND_Y);

    // 玩家方需檢查並扣除金錢
    if (side == 1)
    {
        if (g->money < u->cost) { u->alive = false; audio_play_denied(); return; } // 錢不夠
        g->money -= u->cost;
        audio_play_spawn();   // 玩家出擊音效（敵方出擊無聲）
    }
}

// 更新單一單位：尋找目標、攻擊或移動
static void update_unit(Game *g, Unit *u, float dt)
{
    // 寻找最近的敵方單位（相反 direction）
    Unit *target = NULL;
    float bestDist = 1e9f;
    for (int i = 0; i < MAX_UNITS; i++)
    {
        Unit *e = &g->units[i];
        if (!e->alive || e->direction == u->direction) continue;
        float dist = fabsf(e->x - u->x);
        if (dist < bestDist) { bestDist = dist; target = e; }
    }

    // 敵方基地
    Base *enemyBase = (u->direction == 1) ? &g->enemyBase : &g->playerBase;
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
            if (target->hp <= 0) { target->alive = false; audio_play_death(); }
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
            // 玩家損傷敵方基地可獲得金錢
            if (u->direction == 1)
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

    // 被動收入
    g->incomeAccrue += INCOME_RATE * dt;
    if (g->incomeAccrue >= 1.0f)
    {
        int add = (int)g->incomeAccrue;
        g->money += add;
        g->incomeAccrue -= add;
        if (g->money > g->maxMoney) g->money = g->maxMoney;
    }

    // 敵方自動出怪
    g->enemySpawnTimer += dt;
    if (g->enemySpawnTimer >= g->enemySpawnInterval)
    {
        g->enemySpawnTimer = 0.0f;
        game_spawnUnit(g, UNIT_ENEMY, -1);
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

    // 勝負判定（狀態切換的瞬間播一次音效）
    if (g->playerBase.hp <= 0)
    {
        g->state = STATE_LOSE;
        audio_play_lose();
    }
    else if (g->enemyBase.hp <= 0)
    {
        g->state = STATE_WIN;
        audio_play_win();
    }
}