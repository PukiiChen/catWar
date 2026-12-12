// game.c - 遊戲邏輯實作
// 負責：初始化、主更新迴圈（被動收入、敵方出怪、單位移動與戰鬥、勝負判定）、出擊單位。
#include "game.h"
#include <math.h>
#include <stddef.h>

#define INCOME_RATE        10.0f  // 被動收入（工人貓/秒）
#define BASE_DAMAGE_MONEY  0.5f   // 對敵方基地每點傷害獲得的金錢

// ===== 關卡定義 =====
// 每關差別：敵方出怪間隔（越小越快）、存活敵人上限、強敵出現頻率。
#define NUM_LEVELS 3
#define WORKER_UPGRADE_BASE_COST 40  // 工作貓升級基礎費用（40、80、120...）

typedef struct {
    float enemySpawnInterval;  // 敵方出怪間隔（秒）
    int   maxEnemies;          // 本關存活的敵方單位上限
    int   strongEnemyEvery;    // 每 N 隻出一隻強敵（0 = 不出現）
    const char *desc;          // 關卡選擇畫面的說明文字
} LevelDef;

static const LevelDef level_defs[NUM_LEVELS] = {
    { 3.0f,  5, 0, "出怪間隔 3 秒" },                    // 第一關：正常速度、無強敵
    { 2.0f,  8, 3, "出怪間隔 2 秒、出現強敵" },           // 第二關：出怪更快、每 3 隻一隻強敵
    { 1.2f, 12, 2, "出怪間隔 1.2 秒、強敵頻繁" },         // 第三關：出怪非常快、每 2 隻一隻強敵
};

int game_num_levels(void)
{
    return NUM_LEVELS;
}

const char* game_level_desc(int level)
{
    if (level < 0 || level >= NUM_LEVELS) return "";
    return level_defs[level].desc;
}

// 以指定關卡初始化並開始遊戲。level: 0 起算
void game_init_level(Game *g, int level)
{
    if (level < 0 || level >= NUM_LEVELS) level = 0;
    g->level = level;
    g->state = STATE_PLAYING;
    g->money = 200;
    g->maxMoney = 9999;
    g->unitCount = 0;
    g->incomeAccrue = 0.0f;
    g->enemySpawnTimer = 0.0f;
    g->enemySpawnInterval = level_defs[level].enemySpawnInterval;
    g->maxEnemies = level_defs[level].maxEnemies;
    g->workerLevel = 0;
    g->enemySpawnCount = 0;

    base_init(&g->playerBase, true);
    base_init(&g->enemyBase, false);

    for (int i = 0; i < MAX_UNITS; i++)
        g->units[i].alive = false;
}

// 初始化（預設第一關；啟動時會再導向關卡選擇畫面）
void game_init(Game *g)
{
    game_init_level(g, 0);
}

// 回到關卡選擇畫面
void game_goto_level_select(Game *g)
{
    g->state = STATE_LEVEL_SELECT;
}

// ===== 工作貓升級 =====

// 下次升級費用：40、80、120...（基礎費用 ×（目前等級 + 1））
int game_worker_upgrade_cost(const Game *g)
{
    return WORKER_UPGRADE_BASE_COST * (g->workerLevel + 1);
}

// 目前被動收入（金錢/秒）：每升一級增加基礎收入的 50%
float game_income_rate(const Game *g)
{
    return INCOME_RATE * (1.0f + 0.5f * g->workerLevel);
}

// 嘗試升級工作貓：錢夠就扣錢並升級，回傳 true；否則回傳 false
bool game_upgrade_worker(Game *g)
{
    if (g->state != STATE_PLAYING) return false;
    int cost = game_worker_upgrade_cost(g);
    if (g->money < cost) return false; // 錢不夠
    g->money -= cost;
    g->workerLevel++;
    return true;
}

// 存活的敵方單位數（供出怪上限檢查與 UI 顯示）
int game_enemy_count(const Game *g)
{
    int n = 0;
    for (int i = 0; i < MAX_UNITS; i++)
        if (g->units[i].alive && g->units[i].direction == -1)
            n++;
    return n;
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
        if (g->money < u->cost) { u->alive = false; return; } // 錢不夠
        g->money -= u->cost;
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
            if (target->hp <= 0)
            {
                target->alive = false;
                // 玩家單位擊殺敵方單位：獲得目標身上的金錢
                if (u->direction == 1)
                {
                    g->money += target->money;
                    if (g->money > g->maxMoney) g->money = g->maxMoney;
                }
            }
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

    // 被動收入（速度隨工作貓升級等級加快）
    g->incomeAccrue += game_income_rate(g) * dt;
    if (g->incomeAccrue >= 1.0f)
    {
        int add = (int)g->incomeAccrue;
        g->money += add;
        g->incomeAccrue -= add;
        if (g->money > g->maxMoney) g->money = g->maxMoney;
    }

    // 敵方自動出怪（受本關「存活敵人上限」限制）
    g->enemySpawnTimer += dt;
    if (g->enemySpawnTimer >= g->enemySpawnInterval)
    {
        if (game_enemy_count(g) < g->maxEnemies)
        {
            g->enemySpawnTimer = 0.0f;
            g->enemySpawnCount++;

            // 第二關起：每 N 隻輪替出一隻強敵
            UnitType type = UNIT_ENEMY;
            int every = level_defs[g->level].strongEnemyEvery;
            if (every > 0 && g->enemySpawnCount % every == 0)
                type = UNIT_ENEMY_STRONG;

            game_spawnUnit(g, type, -1);
        }
        // 已達上限：不重置計時器，空出位置後下一幀立刻補上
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