// game.c - 遊戲邏輯實作
// 負責：初始化、主更新迴圈（被動收入、敵方出怪、單位移動與戰鬥、勝負判定）、出擊單位。
#include "game.h"
#include <math.h>
#include <stddef.h>
#include <stdlib.h>  // rand()：特殊效果的機率判定用
#include <time.h>    // time()：給隨機數開頭，每次開局結果不同

#define INCOME_RATE        10.0f  // 被動收入（工人貓/秒）
#define BASE_DAMAGE_MONEY  0.5f   // 對敵方基地每點傷害獲得的金錢
#define KNOCKBACK_DIST     100.0f // 擊飛距離（像素）
#define KNOCK_DURATION     0.8f   // 擊飛飛行時間（秒）
#define KNOCK_ANGLE_DEG    15.0f  // 擊飛拋射角度（沿移動方向朝上 15 度）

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

// ===== 貓咪類型表 =====
// 11 隻可出擊的貓（編隊選擇池），編隊選擇與出擊按鈕共用。
// 編隊只有 10 格：玩家從這裡挑 10 隻上場（連擊貓排在最後，要自己挑取代）。
#define NUM_CAT_TYPES 11
static const UnitType cat_types[NUM_CAT_TYPES] = {
    UNIT_CAT_BASIC, UNIT_CAT_TANK, UNIT_CAT_RANGED, UNIT_CAT_Battle,
    UNIT_CAT_SLOW,  UNIT_CAT_FREEZE, UNIT_CAT_KNOCK, UNIT_CAT_HEAVY,
    UNIT_CAT_AOE,   UNIT_CAT_WIND,  UNIT_CAT_DOUBLE,
};

UnitType game_cat_type(int i)
{
    if (i < 0 || i >= NUM_CAT_TYPES) return UNIT_ENEMY;
    return cat_types[i];
}

int game_num_cats(void)
{
    return NUM_CAT_TYPES;
}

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
    srand((unsigned int)time(NULL)); // 隨機種子（緩速/停止/擊飛的機率判定用）
    game_init_level(g, 0);

    // 編隊預設：10 隻貓全部上場（依按鈕順序）
    game_squad_reset(g);
}

// 回到關卡選擇畫面
void game_goto_level_select(Game *g)
{
    g->state = STATE_LEVEL_SELECT;
}

// ===== 編隊 =====

// 重設為預設編隊：10 隻貓依順序全部上場
void game_squad_reset(Game *g)
{
    for (int i = 0; i < NUM_SPAWN_BUTTONS; i++)
        g->squad[i] = (i < NUM_CAT_TYPES) ? (int)cat_types[i] : -1;
    g->squadBrowse = 0;
    g->squadSlot = 0;
}

// 進入編隊選擇畫面
void game_goto_squad(Game *g)
{
    g->state = STATE_SQUAD;
}

// 選取上半部要替換的編隊位置
void game_squad_select_slot(Game *g, int slot)
{
    if (slot < 0 || slot >= NUM_SPAWN_BUTTONS) return;
    g->squadSlot = slot;
}

// 把目前瀏覽的貓放入選取的編隊位置，並自動跳到下一個空位
void game_squad_add(Game *g, UnitType type)
{
    if (g->squadSlot < 0 || g->squadSlot >= NUM_SPAWN_BUTTONS) return;
    g->squad[g->squadSlot] = type;
    // 自動跳到下一個空位（沒有空位就維持原選取）
    for (int k = 1; k <= NUM_SPAWN_BUTTONS; k++)
    {
        int s = (g->squadSlot + k) % NUM_SPAWN_BUTTONS;
        if (g->squad[s] < 0) { g->squadSlot = s; break; }
    }
}

// 左右切換下半部瀏覽的貓咪（delta: -1 往上一隻、+1 往下一隻）
void game_squad_browse_move(Game *g, int delta)
{
    g->squadBrowse += delta;
    if (g->squadBrowse < 0) g->squadBrowse = 0;
    if (g->squadBrowse >= NUM_CAT_TYPES) g->squadBrowse = NUM_CAT_TYPES - 1;
}

// 出擊編隊中第 slot 格的貓（空位或非法索引則忽略）
void game_spawn_squad_slot(Game *g, int slot)
{
    if (slot < 0 || slot >= NUM_SPAWN_BUTTONS) return;
    if (g->squad[slot] < 0) return; // 空位
    game_spawnUnit(g, (UnitType)g->squad[slot], 1);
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

// 攻擊命中一個目標：扣血、套用特殊效果（緩速/停止/擊飛）、處理擊殺與金錢。
// 單體攻擊與範圍攻擊都會呼叫這個函式。
static void hit_unit(Game *g, Unit *attacker, Unit *target)
{
    target->hp -= attacker->attack;

    // 特殊效果：依攻擊者的機率判定（rand() 取 0～999，換算成千分比）
    if (attacker->slowChance > 0.0f &&
        rand() % 1000 < (int)(attacker->slowChance * 1000.0f))
        target->slowTimer = attacker->slowDuration;   // 緩速：速度變 1

    if (attacker->freezeChance > 0.0f &&
        rand() % 1000 < (int)(attacker->freezeChance * 1000.0f))
        target->freezeTimer = attacker->freezeDuration; // 停止：無法移動

    if (attacker->knockChance > 0.0f &&
        rand() % 1000 < (int)(attacker->knockChance * 1000.0f))
    {
        // 擊飛：沿攻擊方向朝上 15 度拋出，0.8 秒內飛到落點
        // （落點限制在兩基地之間，不會飛出畫面）
        float nx = target->x + attacker->direction * KNOCKBACK_DIST;
        if (nx < BASE_X_PLAYER + 40.0f) nx = BASE_X_PLAYER + 40.0f;
        if (nx > BASE_X_ENEMY - 40.0f)  nx = BASE_X_ENEMY - 40.0f;
        target->knockTimer  = KNOCK_DURATION;
        target->knockStartX = target->x;
        target->knockDist   = nx - target->x;  // 帶正負號的實際距離
    }

    if (target->hp <= 0)
    {
        target->alive = false;
        // 玩家單位擊殺敵方單位：獲得目標身上的金錢
        if (attacker->direction == 1)
        {
            g->money += target->money;
            if (g->money > g->maxMoney) g->money = g->maxMoney;
        }
    }
}

// 更新單一單位：尋找目標、攻擊或移動
static void update_unit(Game *g, Unit *u, float dt)
{
    // --- 擊飛中：沿拋物線飛行（朝上 15 度），期間無法攻擊、也不參與一般行動 ---
    if (u->knockTimer > 0.0f)
    {
        u->knockTimer -= dt;
        u->isAttacking = false;
        if (u->knockTimer <= 0.0f)
        {
            // 落地：回到地面、停在落點上
            u->x = u->knockStartX + u->knockDist;
            u->y = GROUND_Y;
            u->knockTimer = 0.0f;
            return;
        }
        float t = KNOCK_DURATION - u->knockTimer; // 已飛行的時間（0～0.8 秒）
        // 水平速度＝距離÷時間；垂直初速＝水平速度×tan(15°)（朝上）
        float vx  = u->knockDist / KNOCK_DURATION;
        float vy0 = fabsf(vx) * tanf(KNOCK_ANGLE_DEG * 3.14159265f / 180.0f);
        u->x = u->knockStartX + vx * t;
        // 高度＝vy0×t－½×重力×t²（重力調整為 0.8 秒後恰好回到原高度）
        u->y = GROUND_Y - (vy0 * t - vy0 / KNOCK_DURATION * t * t);
        return; // 擊飛期間：無法攻擊、不會被一般移動邏輯影響
    }

    // 寻找最近的敵方單位（相反 direction）
    Unit *target = NULL;
    float bestDist = 1e9f;
    for (int i = 0; i < MAX_UNITS; i++)
    {
        Unit *e = &g->units[i];
        if (!e->alive || e->direction == u->direction) continue;
        if (e->knockTimer > 0.0f) continue; // 擊飛中的單位被無視，其他人繼續前進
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
            if (u->isAoe)
            {
                // 範圍攻擊：一次攻擊「範圍內所有」敵方單位
                for (int i = 0; i < MAX_UNITS; i++)
                {
                    Unit *e = &g->units[i];
                    if (!e->alive || e->direction == u->direction) continue;
                    if (e->knockTimer > 0.0f) continue; // 擊飛中的單位被無視
                    if (fabsf(e->x - u->x) > u->range) continue;
                    hit_unit(g, u, e);
                }
            }
            else
            {
                hit_unit(g, u, target);
                // 2 段攻擊：登記 0.15 秒後的第二段命中（記住目標索引）
                if (u->hit2Delay > 0.0f)
                {
                    u->hit2Timer  = u->hit2Delay;
                    u->hit2Target = (int)(target - g->units);
                }
            }
            u->cooldownTimer = u->cooldown;
            audio_play_hit();
        }
    }
    else if (baseDist <= u->range)
    {
        // 攻擊敵方基地
        engaged = true;
        if (u->cooldownTimer <= 0.0f)
        {
            enemyBase->hp -= u->attack;
            // 2 段攻擊：登記 0.15 秒後的第二段（打基地，目標索引 -1）
            if (u->hit2Delay > 0.0f)
            {
                u->hit2Timer  = u->hit2Delay;
                u->hit2Target = -1;
            }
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

    // 未交戰則前進（受緩速/停止效果影響）
    if (!engaged)
    {
        float spd = u->speed;
        if (u->slowTimer > 0.0f)   spd = 1.0f; // 緩速中：速度強制變為 1
        if (u->freezeTimer > 0.0f) spd = 0.0f; // 停止中：無法移動
        u->x += spd * u->direction * dt;
    }

    // 冷卻計時
    if (u->cooldownTimer > 0.0f)
        u->cooldownTimer -= dt;

    // 特殊效果計時遞減
    if (u->slowTimer > 0.0f)   u->slowTimer -= dt;
    if (u->freezeTimer > 0.0f) u->freezeTimer -= dt;

    // 2 段攻擊：第二段計時，時間到就打出第二下
    if (u->hit2Timer > 0.0f)
    {
        u->hit2Timer -= dt;
        if (u->hit2Timer <= 0.0f)
        {
            u->hit2Timer = 0.0f;
            if (u->hit2Target >= 0)
            {
                // 第二段打單位：目標若已死亡、是友軍、或被擊飛中，就跳過
                Unit *t2 = &g->units[u->hit2Target];
                if (t2->alive && t2->direction != u->direction &&
                    t2->knockTimer <= 0.0f)
                    hit_unit(g, u, t2);
            }
            else
            {
                // 第二段打基地
                Base *b = (u->direction == 1) ? &g->enemyBase : &g->playerBase;
                b->hp -= u->attack;
                if (u->direction == 1)
                {
                    g->money += (int)(u->attack * BASE_DAMAGE_MONEY);
                    if (g->money > g->maxMoney) g->money = g->maxMoney;
                }
            }
            audio_play_hit();
        }
    }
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