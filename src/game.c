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

#define ENEMY_SPAWN_INTERVAL 3.0f // 敵方出怪間隔（秒）：固定 3 秒一隻、無上限
#define WORKER_UPGRADE_BASE_COST 40  // 工作貓升級基礎費用（40、80、120...）

// ===== 固定出擊按鈕的貓咪類型表 =====
// 10 個按鈕＝預設編隊順序（快捷鍵 1～0 也對應這張表）。
// 連擊貓不在表上：等編隊 UI 上線後由玩家自行挑選替換。
static const UnitType spawn_types[NUM_SPAWN_BUTTONS] = {
    UNIT_CAT_BASIC, UNIT_CAT_TANK, UNIT_CAT_RANGED, UNIT_CAT_Battle,
    UNIT_CAT_SLOW,  UNIT_CAT_FREEZE, UNIT_CAT_KNOCK, UNIT_CAT_HEAVY,
    UNIT_CAT_AOE,   UNIT_CAT_WIND,
};

// 第 slot 個出擊按鈕的固定出擊類型（0～9；非法索引回傳 UNIT_ENEMY 當防呆）
UnitType game_spawn_type(int slot)
{
    if (slot < 0 || slot >= NUM_SPAWN_BUTTONS) return UNIT_ENEMY;
    return spawn_types[slot];
}

// 初始化：直接開打（本分支無關卡選擇畫面）
void game_init(Game *g)
{
    srand((unsigned int)time(NULL)); // 隨機種子（緩速/停止/擊飛的機率判定用）

    g->state = STATE_PLAYING;
    g->money = 200;
    g->maxMoney = 9999;
    g->unitCount = 0;
    g->incomeAccrue = 0.0f;
    g->enemySpawnTimer = 0.0f;
    g->enemySpawnInterval = ENEMY_SPAWN_INTERVAL;
    g->workerLevel = 0;

    base_init(&g->playerBase, true);
    base_init(&g->enemyBase, false);

    for (int i = 0; i < MAX_UNITS; i++)
        g->units[i].alive = false;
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

    // 敵方自動出怪：固定 3 秒一隻、無上限（強敵留給難度系統觸發）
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

    // 勝負判定
    if (g->playerBase.hp <= 0)
        g->state = STATE_LOSE;
    else if (g->enemyBase.hp <= 0)
        g->state = STATE_WIN;
}
