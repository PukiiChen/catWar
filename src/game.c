// game.c - 遊戲邏輯實作
// 負責：初始化、主更新迴圈（被動收入、敵方出怪、單位移動與戰鬥、勝負判定）、出擊單位。
#include "game.h"
#include <math.h>
#include <stddef.h>

#define INCOME_RATE        10.0f  // 被動收入（工人貓/秒）
#define BASE_DAMAGE_MONEY  0.5f   // 對敵方基地每點傷害獲得的金錢
#define ENEMY_SPAWN_INTERVAL 3.0f // 敵方出怪間隔（秒）

// 初始化遊戲狀態（停在標題畫面，等待玩家開始）
void game_init(Game *g)
{
    g->state = STATE_TITLE;
    g->money = 200;
    g->maxMoney = 9999;
    g->unitCount = 0;
    g->incomeAccrue = 0.0f;
    g->elapsedTime = 0.0f;
    g->denyTimer = 0.0f;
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

    // 玩家方：先檢查金錢，不足則直接拒絕（不建立單位）並給反饋
    if (side == 1 && g->money < unit_cost(type))
    {
        audio_play_deny();
        g->denyTimer = 1.0f;   // 觸發「錢不夠！」視覺提示
        return;
    }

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

    // 敵方單位：依已進行時間隨難度遞增（每 30 秒強度 +15%）
    if (side == -1)
    {
        int tier = (int)(g->elapsedTime / 30.0f);
        float mult = 1.0f + tier * 0.15f;
        u->maxHp   = (int)(u->maxHp   * mult);
        u->hp      = u->maxHp;
        u->attack  = (int)(u->attack  * mult);
    }

    // 玩家方扣除金錢（費用在建立單位後已確認支付得起）
    if (side == 1)
        g->money -= u->cost;
}

// 計算「前方最近的同陣營單位」距離（沿移動方向）。
// 回傳 -1 表示前方沒有友軍。用於排隊碰撞，避免單位完全重疊。
static float nearest_friendly_ahead(const Game *g, const Unit *u)
{
    float best = -1.0f;
    for (int i = 0; i < MAX_UNITS; i++)
    {
        const Unit *f = &g->units[i];
        if (!f->alive || f == u) continue;
        if (f->direction != u->direction) continue;

        float d;
        if (u->direction == 1) {           // 向右移動：只看右側友軍
            if (f->x <= u->x) continue;
            d = f->x - u->x;
        } else {                           // 向左移動：只看左側友軍
            if (f->x >= u->x) continue;
            d = u->x - f->x;
        }
        if (best < 0.0f || d < best) best = d;
    }
    return best;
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
            // 玩家損傷敵方基地可獲得金錢
            if (u->direction == 1)
            {
                g->money += (int)(u->attack * BASE_DAMAGE_MONEY);
                if (g->money > g->maxMoney) g->money = g->maxMoney;
            }
        }
    }

    u->isAttacking = engaged;

    // 未交戰則前進；若前方有友軍擋路（間距內）則停下排隊
    if (!engaged)
    {
        float d = nearest_friendly_ahead(g, u);
        bool blocked = (d >= 0.0f && d <= UNIT_SPACING);
        if (!blocked)
            u->x += u->speed * u->direction * dt;
    }

    // 冷卻計時
    if (u->cooldownTimer > 0.0f)
        u->cooldownTimer -= dt;
}

// 主更新迴圈
void game_update(Game *g, float dt)
{
    if (g->state != STATE_PLAYING) return;

    g->elapsedTime += dt;
    if (g->denyTimer > 0.0f) g->denyTimer -= dt;

    // 被動收入
    g->incomeAccrue += INCOME_RATE * dt;
    if (g->incomeAccrue >= 1.0f)
    {
        int add = (int)g->incomeAccrue;
        g->money += add;
        g->incomeAccrue -= add;
        if (g->money > g->maxMoney) g->money = g->maxMoney;
    }

    // 敵方自動出怪：間隔隨時間縮短（最快 1.2 秒），且受數量上限約束
    float interval = g->enemySpawnInterval - g->elapsedTime * 0.02f;
    if (interval < 1.2f) interval = 1.2f;

    g->enemySpawnTimer += dt;
    if (g->enemySpawnTimer >= interval)
    {
        g->enemySpawnTimer = 0.0f;

        // 統計目前敵方單位數，達上限則跳過（保留槽位給玩家）
        int enemyCount = 0;
        for (int i = 0; i < MAX_UNITS; i++)
            if (g->units[i].alive && g->units[i].direction == -1)
                enemyCount++;

        if (enemyCount < MAX_ENEMY_UNITS)
            game_spawnUnit(g, UNIT_ENEMY, -1);
    }

    // 更新所有存活單位
    for (int i = 0; i < MAX_UNITS; i++)
    {
        if (g->units[i].alive)
            update_unit(g, &g->units[i], dt);
    }

    // 重新計算「我方」存活單位數（只算玩家方，供 UI 顯示）
    int count = 0;
    for (int i = 0; i < MAX_UNITS; i++)
        if (g->units[i].alive && g->units[i].direction == 1) count++;
    g->unitCount = count;

    // 勝負判定：同幀兩座基地都被摧毀時判玩家勝（玩家為攻擊方）
    if (g->enemyBase.hp <= 0)
        g->state = STATE_WIN;
    else if (g->playerBase.hp <= 0)
        g->state = STATE_LOSE;
}