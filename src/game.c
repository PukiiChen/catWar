// game.c - 遊戲邏輯實作
// 負責：初始化、主更新迴圈（被動收入、敵方出怪、單位移動與戰鬥、勝負判定）、出擊單位。
#include "game.h"
#include "difficulty.h"
#include <math.h>
#include <stddef.h>
#include <stdlib.h>

#define INCOME_RATE        10.0f  // 被動收入基準（工人貓/秒），實際依難度倍率縮放
#define BASE_DAMAGE_MONEY  0.5f   // 對敵方基地每點傷害獲得的金錢
#define GRACE_TIME         2.0f   // 開場緩衝：前 2 秒不出怪，讓玩家準備
#define HEALER_HOLD_DIST  70.0f   // 補血單位與前線友軍保持的後方距離
#define HEALER_STOP_EPS    8.0f   // 補血單位接近期望位置時的停止閾值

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
    g->denyTimer = 0.0f;
    g->enemySpawnTimer = -GRACE_TIME;  // 開場緩衝
    g->enemySpawnInterval = difficulty_next_interval(diff, 0.0f);

    // 特殊事件排程（B）
    g->eventTimer = 0.0f;
    g->eventInterval = difficulty_next_event_interval(diff);
    g->activeEvent = -1;
    g->eventBannerTime = 0.0f;

    base_init(&g->playerBase, true);
    base_init(&g->enemyBase, false);

    for (int i = 0; i < MAX_UNITS; i++)
        g->units[i].alive = false;

    // 由目前選擇的貓咪建立本場出擊列（catPicked 不在此重設，保留選單選擇）
    game_apply_loadout(g);
}

// 由 catPicked 建立本場 loadout（最多 NUM_SPAWN_BUTTONS 隻）。
// 若一隻都沒選，退回預設（基本/坦克/遠程）。
void game_apply_loadout(Game *g)
{
    g->loadoutCount = 0;
    for (int i = 0; i < NUM_PLAYER_CATS && g->loadoutCount < NUM_SPAWN_BUTTONS; i++)
    {
        if (g->catPicked[i])
            g->loadout[g->loadoutCount++] = (UnitType)i; // 枚舉值與索引一致
    }
    if (g->loadoutCount == 0)
    {
        g->loadout[0] = UNIT_CAT_BASIC;
        g->loadout[1] = UNIT_CAT_TANK;
        g->loadout[2] = UNIT_CAT_RANGED;
        g->loadoutCount = NUM_SPAWN_BUTTONS;
    }
}

// 依強度分級生成敵方單位（套用難度倍率 + 隨機行為）
void game_spawnEnemy(Game *g, EnemyTier tier)
{
    // C：依難度機率指派行為（戰鬥/補血/突進）
    UnitBehavior beh = difficulty_assign_behavior(g->difficulty);
    game_spawnEnemyBehavior(g, tier, beh);
}

// 生成指定行為的敵方單位（供事件與自動出怪使用）
void game_spawnEnemyBehavior(Game *g, EnemyTier tier, UnitBehavior beh)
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

    // 套用行為（C：補血/突進修正）
    unit_apply_behavior(u, beh);
    // 補血貓的補量隨強度與難度提升
    if (beh == BEHAVIOR_HEALER)
        u->healPower = (int)((10.0f + tier * 6.0f) * cfg->enemyHpMul);

    u->hp = u->maxHp;
}

// 觸發特殊事件（B）：設定橫幅並依事件種類生成對應波次。
void game_trigger_event(Game *g, int eventId)
{
    if (g->state != STATE_PLAYING) return;

    g->activeEvent = eventId;
    g->eventBannerTime = 3.0f; // 橫幅顯示 3 秒

    switch (eventId)
    {
        case EVENT_RAID:
        {
            // 突襲波次：短時間生成一波敵人（5~8 隻）
            int n = 5 + rand() % 4;
            for (int i = 0; i < n; i++)
            {
                EnemyTier t = difficulty_pick_tier(g->difficulty, g->elapsedTime);
                game_spawnEnemy(g, t);
            }
            break;
        }
        case EVENT_ELITE:
        {
            // 精英來襲：生成一隻高強度敵人（至少「強」級，隨難度提升）
            const DifficultyConfig *cfg = difficulty_config(g->difficulty);
            int t = cfg->maxTier;
            if (t < 2) t = 2; // 至少「普通」級，讓事件有意義
            game_spawnEnemy(g, (EnemyTier)t);
            break;
        }
        case EVENT_HEAL_WAVE:
        {
            // 補血增援：生成補血貓掩護敵方
            int n = 2 + rand() % 2;
            for (int i = 0; i < n; i++)
                game_spawnEnemyBehavior(g, ENEMY_TIER_2, BEHAVIOR_HEALER);
            break;
        }
    }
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
    // 我方基地在右側→往前(左)生成、往左走；敵方基地在左側→往前(右)生成、往右走
    float x, dir;
    if (side == 1) { x = g->playerBase.x - 60.0f; dir = -1; }
    else           { x = g->enemyBase.x + 60.0f;  dir = 1; }
    unit_init(u, type, dir, x, GROUND_Y);

    // 玩家方扣除金錢（費用在建立單位後已確認支付得起）
    // 註：敵方出怪已改由 game_update 的難度排程（game_spawnEnemy）處理，
    //     此函式僅供玩家方出擊使用。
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

// 更新單一單位：依行為（戰鬥/補血/突進）尋找目標、攻擊、治療或移動
static void update_unit(Game *g, Unit *u, float dt)
{
    // 以「單位類型」判斷陣營（不依賴 direction 正負，對調後仍正確）
    bool isPlayer = (u->type != UNIT_ENEMY);

    // 冷卻計時（先扣，供所有行為共用）
    if (u->cooldownTimer > 0.0f)
        u->cooldownTimer -= dt;

    // ===== 補血行為：後方支援，不攻擊，治療範圍內血量比例最低的友軍 =====
    if (u->behavior == BEHAVIOR_HEALER)
    {
        // 1) 尋找範圍內最需要治療的友軍
        Unit *ally = NULL;
        float worstRatio = 1.0f;
        for (int i = 0; i < MAX_UNITS; i++)
        {
            Unit *a = &g->units[i];
            if (!a->alive || a == u) continue;
            if ((a->type != UNIT_ENEMY) != isPlayer) continue; // 只找同陣營
            if (fabsf(a->x - u->x) > u->range) continue;       // 超出治療範圍
            float ratio = (float)a->hp / a->maxHp;
            if (ratio < worstRatio) { worstRatio = ratio; ally = a; }
        }

        bool stop = false;
        if (ally && worstRatio < 1.0f && u->cooldownTimer <= 0.0f)
        {
            ally->hp += u->healPower;
            if (ally->hp > ally->maxHp) ally->hp = ally->maxHp;
            u->cooldownTimer = u->cooldown;
            stop = true; // 正在治療：暫停下
        }
        u->isAttacking = false;

        // 2) 後方站位：跟在最前面的前線友軍後方，不盲目往前衝
        if (!stop)
        {
            Unit *front = NULL;
            float bestProgress = -1e9f;
            for (int i = 0; i < MAX_UNITS; i++)
            {
                Unit *a = &g->units[i];
                if (!a->alive || a == u) continue;
                if ((a->type != UNIT_ENEMY) != isPlayer) continue;
                // 不跟隨突進兵（會直衝送頭）與其他補血單位
                if (a->behavior == BEHAVIOR_RUSHER || a->behavior == BEHAVIOR_HEALER) continue;
                float progress = isPlayer ? -a->x : a->x; // 越大 = 越接近敵方
                if (progress > bestProgress) { bestProgress = progress; front = a; }
            }

            if (front)
            {
                // 期望位置：前線友軍後方 HEALER_HOLD_DIST 處（可前進也可後退）
                float desired = front->x - (float)u->direction * HEALER_HOLD_DIST;
                float diff = desired - u->x;
                if (fabsf(diff) > HEALER_STOP_EPS)
                {
                    // 追趕機制：前線超出治療範圍的 70% 時加速趕隊，
                    // 確保補血貓不會因速度較慢而掉出治療範圍。
                    float spd = (fabsf(front->x - u->x) > u->range * 0.7f)
                              ? u->speed * 1.5f : u->speed;
                    u->x += (diff > 0.0f ? 1.0f : -1.0f) * spd * dt;
                }
            }
            // 沒有前線友軍時：原地待命，等友軍出現再跟隨
        }
        return;
    }

    // ===== 突進行為：無視敵方小兵，直衝對方基地 =====
    if (u->behavior == BEHAVIOR_RUSHER)
    {
        Base *rushBase = isPlayer ? &g->enemyBase : &g->playerBase;
        float baseDist = fabsf(rushBase->x - u->x);
        bool engaged = false;
        if (baseDist <= u->range)
        {
            engaged = true;
            if (u->cooldownTimer <= 0.0f)
            {
                rushBase->hp -= u->attack;
                u->cooldownTimer = u->cooldown;
                audio_play_hit();
                if (isPlayer)
                {
                    g->money += (int)(u->attack * BASE_DAMAGE_MONEY);
                    if (g->money > g->maxMoney) g->money = g->maxMoney;
                }
            }
        }
        u->isAttacking = engaged;
        if (!engaged)
            u->x += u->speed * u->direction * dt;
        return;
    }

    // ===== 一般戰鬥行為 =====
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
            // 我方損傷敵方基地可獲得金錢
            if (isPlayer)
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
}

// 主更新迴圈
void game_update(Game *g, float dt)
{
    if (g->state != STATE_PLAYING) return;

    g->elapsedTime += dt;
    if (g->denyTimer > 0.0f) g->denyTimer -= dt;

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

        // 統計目前敵方單位數，達上限則跳過（保留槽位給玩家）
        int enemyCount = 0;
        for (int i = 0; i < MAX_UNITS; i++)
            if (g->units[i].alive && g->units[i].type == UNIT_ENEMY)
                enemyCount++;

        if (enemyCount < MAX_ENEMY_UNITS)
        {
            EnemyTier tier = difficulty_pick_tier(g->difficulty, g->elapsedTime);
            game_spawnEnemy(g, tier);
        }
        // 計算下一次出怪間隔（含隨機擾動）
        g->enemySpawnInterval = difficulty_next_interval(g->difficulty, g->elapsedTime);
    }

    // 特殊波次／事件排程（B）：間隔到就隨機觸發一個事件
    if (g->eventInterval > 0.0f)
    {
        g->eventTimer += dt;
        if (g->eventTimer >= g->eventInterval)
        {
            g->eventTimer = 0.0f;
            game_trigger_event(g, rand() % NUM_EVENTS);
            g->eventInterval = difficulty_next_event_interval(g->difficulty);
        }
    }
    if (g->eventBannerTime > 0.0f)
        g->eventBannerTime -= dt;

    // 更新所有存活單位
    for (int i = 0; i < MAX_UNITS; i++)
    {
        if (g->units[i].alive)
            update_unit(g, &g->units[i], dt);
    }

    // 重新計算「我方」存活單位數（只算玩家方，供 UI 顯示；用類型判斷較 direction 穩健）
    int count = 0;
    for (int i = 0; i < MAX_UNITS; i++)
        if (g->units[i].alive && g->units[i].type != UNIT_ENEMY) count++;
    g->unitCount = count;

    // 勝負判定：同幀兩座基地都被摧毀時判玩家勝（玩家為攻擊方）
    if (g->enemyBase.hp <= 0)
        g->state = STATE_WIN;
    else if (g->playerBase.hp <= 0)
        g->state = STATE_LOSE;
}