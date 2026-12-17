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
#define KNOCK_DURATION     0.8f   // 擊飛飛行總時間（秒）
#define KNOCKBACK_DIST   100.0f   // 擊飛水平距離
#define KNOCK_ANGLE_DEG   15.0f   // 擊飛拋射角度（離地仰角）
#define FINAL_PHASE_HP    0.20f   // 敵方基地血量低於 20% 時停止出怪（最終階段，避免死結）
#define SPAWN_BEHIND_BASE 50.0f   // 出生點：自家基地「後方」50 處（基地背對戰場那一側）

static void game_on_victory(Game *g); // 前置宣告：勝利結算（發獎勵、標記通關）

// 陣營判斷：敵方類型（基礎 + 強敵）視為同一陣營
static bool is_enemy_type(UnitType t)
{
    return t == UNIT_ENEMY || t == UNIT_ENEMY_STRONG;
}

// 同陣營：兩者皆為敵方，或皆為我方
static bool same_faction(UnitType a, UnitType b)
{
    return is_enemy_type(a) == is_enemy_type(b);
}

// 給未接存檔的呼叫端（如模擬器）使用的 meta 預設值：
// 錢包 1 級、罐頭 0、全解鎖、難度全未通關。
void game_meta_defaults(Game *g)
{
    g->walletLevel = 1;
    g->tokens = 0;
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
        g->catUnlocked[i] = true;
    for (int i = 0; i < NUM_DIFFICULTIES; i++)
        g->diffCleared[i] = false;
    g->rewardTokens = 0;
    g->rewardCat = -1;
    g->rewardExp = 0;
    g->exp = 0;
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
        g->catLevel[i] = 1;
    g->workerLevel = 1;
    g->gachaLast = -3; // -3=還沒抽過（-1=罐頭不足, -2=全解鎖, >=0=解鎖索引）
}

// 初始化遊戲狀態（依指定難度）
void game_init(Game *g, Difficulty diff)
{
    const DifficultyConfig *cfg = difficulty_config(diff);

    g->state = STATE_PLAYING;
    g->difficulty = diff;
    g->specialStage = SPECIAL_NONE; // 預設非特殊關卡（由 main.c 在特殊關卡時覆寫）
    g->elapsedTime = 0.0f;
    g->money = cfg->startMoney;
    g->maxMoney = 9999;
    g->unitCount = 0;
    g->incomeAccrue = 0.0f;
    g->denyTimer = 0.0f;
    g->enemySpawnTimer = -GRACE_TIME;  // 開場緩衝
    g->enemySpawnInterval = difficulty_next_interval(diff, 0.0f);
    g->enemySpawningStopped = false;

    // 特殊事件排程（B）
    g->eventTimer = 0.0f;
    g->eventInterval = difficulty_next_event_interval(diff);
    g->activeEvent = -1;
    g->eventBannerTime = 0.0f;

    // 注意：meta 欄位（walletLevel/tokens/catUnlocked/diffCleared/exp/catLevel）
    // 不在這裡重設，由 save_load() 於啟動時載入、game_meta_defaults() 提供預設值，
    // 避免同場次內重新 game_init（重來）時把解鎖進度與等級洗掉。
    g->rewardTokens = 0;
    g->rewardCat = -1;
    g->rewardExp = 0;
    g->gachaLast = -3; // 還沒抽過
    g->catDetail = -1; // 角色選擇詳細面板：關閉
    g->catScroll = 0;  // 角色選擇卡片捲動：歸零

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
    // 裸奔關：只能帶 1 隻貓（取第一隻選到的）
    int maxLoadout = (g->specialStage == SPECIAL_NAKED) ? 1 : NUM_SPAWN_BUTTONS;

    g->loadoutCount = 0;
    for (int i = 0; i < NUM_PLAYER_CATS && g->loadoutCount < maxLoadout; i++)
    {
        if (g->catPicked[i])
            g->loadout[g->loadoutCount++] = (UnitType)i; // 枚舉值與索引一致
    }
    if (g->loadoutCount == 0)
    {
        g->loadout[0] = UNIT_CAT_BASIC;
        g->loadoutCount = 1;
        if (g->specialStage != SPECIAL_NAKED)
        {
            g->loadout[1] = UNIT_CAT_TANK;
            g->loadout[2] = UNIT_CAT_RANGED;
            g->loadoutCount = 3;
        }
    }
}

// 依強度分級生成敵方單位（套用難度倍率 + 隨機行為）
void game_spawnEnemy(Game *g, EnemyTier tier)
{
    // C：依難度機率指派行為（戰鬥/補血/突進）
    UnitBehavior beh = difficulty_assign_behavior(g->difficulty);
    game_spawnEnemyBehavior(g, UNIT_ENEMY, tier, beh);
}

// 生成指定類型/強度/行為的敵方單位（供事件與自動出怪使用）
void game_spawnEnemyBehavior(Game *g, UnitType type, EnemyTier tier, UnitBehavior beh)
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
    // 出生點加微小隨機偏移：避免同一幀生成多隻（如突襲波次）時全部疊在同一座標，
    // 導致排隊邏輯（只擋「嚴格在前」的友軍）無法拉開、整團黏住。
    float x = g->enemyBase.x - SPAWN_BEHIND_BASE + (float)(rand() % 17 - 8);
    unit_init(u, type, 1, x, GROUND_Y);  // 往右移動

    // 只有基礎敵人才套用強度分級與難度倍率；
    // UNIT_ENEMY_STRONG 自帶固定數值（血厚、攻高），不另行縮放
    if (type == UNIT_ENEMY)
    {
        // 套用強度分級基礎屬性
        unit_apply_enemy_tier(u, tier);

        // 套用難度倍率
        const DifficultyConfig *cfg = difficulty_config(g->difficulty);
        u->maxHp  = (int)(u->maxHp * cfg->enemyHpMul);
        u->attack = (int)(u->attack * cfg->enemyAtkMul);
        u->speed *= cfg->enemySpeedMul;

        // 有錢人的遊戲：敵人血 x3
        if (g->specialStage == SPECIAL_RICH)
            u->maxHp = (int)(u->maxHp * 3.0f);
    }

    // 套用行為（C：補血/突進修正）
    unit_apply_behavior(u, beh);
    // 補血貓的補量隨強度與難度提升（僅基礎敵人的補血單位）
    if (beh == BEHAVIOR_HEALER && type == UNIT_ENEMY)
    {
        const DifficultyConfig *cfg = difficulty_config(g->difficulty);
        u->healPower = (int)((10.0f + tier * 6.0f) * cfg->enemyHpMul);
    }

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
            // 精英來襲：生成一隻強敵（UNIT_ENEMY_STRONG 固定數值，不受難度縮放）
            UnitBehavior beh = difficulty_assign_behavior(g->difficulty);
            game_spawnEnemyBehavior(g, UNIT_ENEMY_STRONG, ENEMY_TIER_2, beh);
            break;
        }
        case EVENT_HEAL_WAVE:
        {
            // 補血增援：生成補血貓掩護敵方
            int n = 2 + rand() % 2;
            for (int i = 0; i < n; i++)
                game_spawnEnemyBehavior(g, UNIT_ENEMY, ENEMY_TIER_2, BEHAVIOR_HEALER);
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
        audio_play_denied();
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
    // 我方基地在右側→從基地後方(更右)生成、往左走；敵方基地在左側→從基地後方(更左)生成、往右走
    float x, dir;
    // 出生點加微小隨機偏移：避免同一幀生成多隻時全部疊在同一座標，
    // 導致排隊邏輯（只擋「嚴格在前」的友軍）無法拉開、整團黏住。
    if (side == 1) { x = g->playerBase.x + SPAWN_BEHIND_BASE + (float)(rand() % 17 - 8); dir = -1; }
    else           { x = g->enemyBase.x - SPAWN_BEHIND_BASE + (float)(rand() % 17 - 8);  dir = 1; }
    unit_init(u, type, dir, x, GROUND_Y);

    // 玩家方：套用該貓的等級加成（HP／攻擊固定成長，見 unit.c）
    if (side == 1 && type >= 0 && type < NUM_PLAYER_CATS)
    {
        unit_apply_level(u, g->catLevel[type]);

        // 裸奔關：該貓全屬性 x2（HP、攻擊）
        if (g->specialStage == SPECIAL_NAKED)
        {
            u->maxHp *= 2;
            u->hp *= 2;
            u->attack *= 2;
        }
    }

    // 玩家方扣除金錢（費用在建立單位後已確認支付得起）
    // 註：敵方出怪已改由 game_update 的難度排程（game_spawnEnemy）處理，
    //     此函式僅供玩家方出擊使用。
    if (side == 1)
    {
        g->money -= u->cost;
        audio_play_spawn();   // 玩家出擊音效（敵方出擊無聲）
    }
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

// 攻擊命中一個目標：扣血、套用特殊效果（緩速/停止/擊飛）、處理擊殺與金錢。
// 單體攻擊與範圍攻擊都會呼叫這個函式。
// 我方基地在右、往左打（direction -1）；敵方基地在左、往右打。
static void hit_unit(Game *g, Unit *attacker, Unit *target)
{
    target->hp -= attacker->attack;

    // 特殊效果：依攻擊者的機率判定（rand() 取 0～999，換算成千分比）
    if (attacker->slowChance > 0.0f &&
        rand() % 1000 < (int)(attacker->slowChance * 1000.0f))
        target->slowTimer = attacker->slowDuration;
    if (attacker->freezeChance > 0.0f &&
        rand() % 1000 < (int)(attacker->freezeChance * 1000.0f))
        target->freezeTimer = attacker->freezeDuration;
    if (attacker->knockChance > 0.0f &&
        rand() % 1000 < (int)(attacker->knockChance * 1000.0f))
    {
        // 擊飛：沿攻擊方向朝上 15 度拋出，0.8 秒內飛到落點
        // （main 幾何為鏡像：玩家基地在右、敵方基地在左，落點限制在兩基地附近）
        float nx = target->x + attacker->direction * KNOCKBACK_DIST;
        if (nx < BASE_X_ENEMY - 40.0f) nx = BASE_X_ENEMY - 40.0f;
        if (nx > BASE_X_PLAYER + 40.0f) nx = BASE_X_PLAYER + 40.0f;
        target->knockTimer  = KNOCK_DURATION;
        target->knockStartX = target->x;
        target->knockDist   = nx - target->x;  // 帶正負號的實際距離
    }

    // 處理擊殺
    if (target->hp <= 0.0f)
    {
        target->alive = false;
        audio_play_death();
        // 玩家方單位擊殺敵方單位：獲得目標身上的金錢（main 玩家單位 direction 為 -1）
        if (attacker->direction == -1)
        {
            g->money += target->money;
            if (g->money > g->maxMoney) g->money = g->maxMoney;
        }
    }
}

// 更新單一單位：依行為（戰鬥/補血/突進）尋找目標、攻擊、治療或移動
static void update_unit(Game *g, Unit *u, float dt)
{
    // 以「單位類型」判斷陣營（不依賴 direction 正負，對調後仍正確）
    bool isPlayer = !is_enemy_type(u->type);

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

    // 特殊效果計時遞減
    if (u->slowTimer > 0.0f)   u->slowTimer -= dt;
    if (u->freezeTimer > 0.0f) u->freezeTimer -= dt;

    // 停止中：完全無法行動——不能移動、不能攻擊（補血/突進也一併停用），
    // 直接跳過本幀所有行動（Cooldown 暫停計時；兩段攻擊的第二段延到解除後才打）
    if (u->freezeTimer > 0.0f)
    {
        u->isAttacking = false;
        return;
    }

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
                if (t2->alive && !same_faction(t2->type, u->type) &&
                    t2->knockTimer <= 0.0f)
                    hit_unit(g, u, t2);
            }
            else
            {
                // 第二段打基地
                Base *b = isPlayer ? &g->enemyBase : &g->playerBase;
                b->hp -= u->attack;
                if (isPlayer)
                {
                    g->money += (int)(u->attack * BASE_DAMAGE_MONEY);
                    if (g->money > g->maxMoney) g->money = g->maxMoney;
                }
            }
            audio_play_hit();
        }
    }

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
            if (!same_faction(a->type, u->type)) continue; // 只找同陣營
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
        if (same_faction(e->type, u->type)) continue; // 同陣營跳過
        if (e->knockTimer > 0.0f) continue; // 擊飛中的單位被無視，其他人繼續前進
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

    // 未交戰則前進（受緩速/停止效果影響）
    if (!engaged)
    {
        float spd = u->speed;
        if (u->slowTimer > 0.0f)   spd = 1.0f; // 緩速中：速度強制變為 1
        // （停止效果已在前面提前 return，不會走到這裡）
        
        // 檢查是否已在攻擊範圍內（如果是，停止移動）
        bool inRange = (target && bestDist <= u->range);
        
        // 不再檢查友軍擋路，讓所有單位都能前進到攻擊範圍
        if (!inRange && spd > 0.0f)
            u->x += spd * u->direction * dt;
    }
}

// 主更新迴圈
void game_update(Game *g, float dt)
{
    if (g->state != STATE_PLAYING) return;

    g->elapsedTime += dt;
    if (g->denyTimer > 0.0f) g->denyTimer -= dt;

    const DifficultyConfig *cfg = difficulty_config(g->difficulty);

    // 被動收入（依難度倍率縮放 × 錢包等級加成 × 工人貓等級加成）
    float walletMul = 1.0f + WALLET_INCOME_BONUS * (float)(g->walletLevel - 1);
    float workerMul = 1.0f + WORKER_INCOME_BONUS * (float)(g->workerLevel - 1);
    float incomeMul = cfg->incomeMul;
    // 有錢人的遊戲：收入 x5
    if (g->specialStage == SPECIAL_RICH) incomeMul *= 5.0f;
    g->incomeAccrue += INCOME_RATE * incomeMul * walletMul * workerMul * dt;
    if (g->incomeAccrue >= 1.0f)
    {
        int add = (int)g->incomeAccrue;
        g->money += add;
        g->incomeAccrue -= add;
        if (g->money > g->maxMoney) g->money = g->maxMoney;
    }

    // 敵方自動出怪（依難度排程：強度與間隔隨時間變化，不固定）
    // 最終階段：敵方基地血量低於閾值時停止出怪，讓玩家能收尾、避免死結
    if (!g->enemySpawningStopped &&
        g->enemyBase.hp <= g->enemyBase.maxHp * FINAL_PHASE_HP)
    {
        g->enemySpawningStopped = true;
        g->activeEvent = EVENT_FINAL_PHASE;   // 借用事件橫幅顯示「最終階段」提示
        g->eventBannerTime = 3.0f;
    }

    g->enemySpawnTimer += dt;
    if (!g->enemySpawningStopped && g->enemySpawnTimer >= g->enemySpawnInterval)
    {
        g->enemySpawnTimer = 0.0f;

        // 統計目前敵方單位數，達上限則跳過（保留槽位給玩家）
        int enemyCount = 0;
        for (int i = 0; i < MAX_UNITS; i++)
            if (g->units[i].alive && is_enemy_type(g->units[i].type))
                enemyCount++;

        if (enemyCount < MAX_ENEMY_UNITS)
        {
            EnemyTier tier = difficulty_pick_tier(g->difficulty, g->elapsedTime);
            game_spawnEnemy(g, tier);
        }
        // 計算下一次出怪間隔（含隨機擾動）
        g->enemySpawnInterval = difficulty_next_interval(g->difficulty, g->elapsedTime);
        // 快節奏：出怪間隔減半
        if (g->specialStage == SPECIAL_FAST)
            g->enemySpawnInterval *= 0.5f;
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
        if (g->units[i].alive && !is_enemy_type(g->units[i].type)) count++;
    g->unitCount = count;

    // 勝負判定：同幀兩座基地都被摧毀時判玩家勝（玩家為攻擊方）
    if (g->enemyBase.hp <= 0)
    {
        g->state = STATE_WIN;
        audio_play_win();
        game_on_victory(g);
        g->walletLevel = 1; // 每場比賽後重置錢包等級
    }
    else if (g->playerBase.hp <= 0)
    {
        g->state = STATE_LOSE;
        audio_play_lose();
        g->walletLevel = 1; // 每場比賽後重置錢包等級
    }
    // 快節奏：生存 90 秒即勝利
    else if (g->specialStage == SPECIAL_FAST && g->elapsedTime >= 90.0f)
    {
        g->state = STATE_WIN;
        audio_play_win();
        game_on_victory(g);
        g->walletLevel = 1;
    }
}

// ===== Meta 進度 =====

// ===== 特殊關卡資訊 =====

const char* special_stage_name(SpecialStage s)
{
    switch (s)
    {
        case SPECIAL_RICH:  return "有錢人的遊戲";
        case SPECIAL_NAKED: return "裸奔關";
        case SPECIAL_FAST:  return "快節奏";
        default:            return "";
    }
}

const char* special_stage_rules(SpecialStage s)
{
    switch (s)
    {
        case SPECIAL_RICH:  return "收入 x5、敵人血 x3";
        case SPECIAL_NAKED: return "只能帶 1 隻貓，該貓全屬性 x2";
        case SPECIAL_FAST:  return "出怪間隔減半、90 秒生存即勝利";
        default:            return "";
    }
}

// 該難度是否已解鎖：Easy 直接解鎖；其餘需通關前一個難度
bool game_difficulty_unlocked(const Game *g, Difficulty d)
{
    if (d == DIFF_EASY) return true;
    return g->diffCleared[d - 1];
}

// 該難度勝利必得的貓罐頭數（難度越高給越多）
int game_token_reward(Difficulty d)
{
    switch (d)
    {
        case DIFF_EASY:      return 3;
        case DIFF_NORMAL:    return 5;
        case DIFF_HARD:      return 8;
        case DIFF_EXTREME:   return 12;
        case DIFF_NIGHTMARE: return 18;
        default:             return 3;
    }
}

// 該難度勝利必得的經驗值（存入共用經驗池，難度越高給越多）
int game_exp_reward(Difficulty d)
{
    switch (d)
    {
        case DIFF_EASY:      return 50;
        case DIFF_NORMAL:    return 70;
        case DIFF_HARD:      return 100;
        case DIFF_EXTREME:   return 150;
        case DIFF_NIGHTMARE: return 500;
        default:             return 50;
    }
}

// 升到下一級的花費 = CAT_LEVEL_BASE_COST × 目前等級；已滿級回傳 -1
int game_cat_upgrade_cost(const Game *g, int catIndex)
{
    if (catIndex < 0 || catIndex >= NUM_PLAYER_CATS) return -1;
    if (g->catLevel[catIndex] >= CAT_MAX_LEVEL) return -1;
    return CAT_LEVEL_BASE_COST * g->catLevel[catIndex];
}

// 花共用經驗幫指定貓升級：成功扣經驗、等級 +1 並回傳 true；
// 未解鎖／已滿級／經驗不足回傳 false。呼叫端負責 save_save() 持久化。
bool game_upgrade_cat(Game *g, int catIndex)
{
    if (catIndex < 0 || catIndex >= NUM_PLAYER_CATS) return false;
    if (!g->catUnlocked[catIndex]) return false;
    int cost = game_cat_upgrade_cost(g, catIndex);
    if (cost < 0) return false;          // 已滿級
    if (g->exp < cost) return false;     // 經驗不足
    g->exp -= cost;
    g->catLevel[catIndex]++;
    return true;
}

// 工人貓升到下一級的花費 = WORKER_LEVEL_BASE_COST × 目前等級；已滿級回傳 -1
int game_worker_upgrade_cost(const Game *g)
{
    if (g->workerLevel >= WORKER_MAX_LEVEL) return -1;
    return WORKER_LEVEL_BASE_COST * g->workerLevel;
}

// 花共用經驗幫工人貓升級（永久，提升被動收入基礎速度）：
// 成功扣經驗、等級 +1 並回傳 true；已滿級／經驗不足回傳 false。
// 呼叫端負責 save_save() 持久化。
bool game_upgrade_worker(Game *g)
{
    int cost = game_worker_upgrade_cost(g);
    if (cost < 0) return false;          // 已滿級
    if (g->exp < cost) return false;     // 經驗不足
    g->exp -= cost;
    g->workerLevel++;
    return true;
}

// 戰鬥中升錢包等級：成功扣錢並回傳 true；已滿級或錢不夠回傳 false
bool game_upgrade_wallet(Game *g)
{
    if (g->walletLevel >= WALLET_MAX_LEVEL) return false;
    int cost = WALLET_BASE_COST * g->walletLevel;
    if (g->money < cost) return false;
    g->money -= cost;
    g->walletLevel++;
    return true;
}

// 升下一級錢包所需金額（已滿級回傳 -1）
int game_wallet_next_cost(const Game *g)
{
    if (g->walletLevel >= WALLET_MAX_LEVEL) return -1;
    return WALLET_BASE_COST * g->walletLevel;
}

// 抽蛋：花 GACHA_COST 罐頭隨機解鎖一隻未解鎖的貓。
// 回傳 >=0 解鎖的貓索引；-1 罐頭不足；-2 已全部解鎖
int game_gacha(Game *g)
{
    // 收集未解鎖的貓
    int locked[NUM_PLAYER_CATS];
    int n = 0;
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
        if (!g->catUnlocked[i]) locked[n++] = i;
    if (n == 0) { g->gachaLast = -2; return -2; }
    if (g->tokens < GACHA_COST) { g->gachaLast = -1; return -1; }

    g->tokens -= GACHA_COST;
    int pick = locked[rand() % n];
    g->catUnlocked[pick] = true;
    g->gachaLast = pick;
    return pick;
}

// 勝利結算：發貓罐頭、發經驗、極低機率直接掉貓、標記難度通關。
// 特殊關卡罐頭掉落加倍（獎勵更丰富）。
// 呼叫端負責 save_save() 持久化。
static void game_on_victory(Game *g)
{
    int tokenBase = game_token_reward(g->difficulty);
    int expBase = game_exp_reward(g->difficulty);

    // 特殊關卡：罐頭掉落 x2（額外獎勵）
    if (g->specialStage != SPECIAL_NONE)
    {
        tokenBase *= 2;
    }

    g->rewardTokens = tokenBase;
    g->tokens += g->rewardTokens;

    // 勝利獲得經驗存入共用經驗池（供角色選擇畫面「升級」花用）
    g->rewardExp = expBase;
    g->exp += g->rewardExp;

    // 極低機率直接掉落一隻未解鎖的貓（普通關 5% 機率）
    g->rewardCat = -1;
    if (((float)(rand() % 10000)) < CAT_DROP_CHANCE * 10000.0f)
    {
        int locked[NUM_PLAYER_CATS];
        int n = 0;
        for (int i = 0; i < NUM_PLAYER_CATS; i++)
            if (!g->catUnlocked[i]) locked[n++] = i;
        if (n > 0)
        {
            int pick = locked[rand() % n];
            g->catUnlocked[pick] = true;
            g->rewardCat = pick;
        }
    }

    // 標記通關（解鎖下一難度）；特殊關卡不影響難度解鎖進度
    if (g->specialStage == SPECIAL_NONE &&
        g->difficulty >= 0 && g->difficulty < NUM_DIFFICULTIES)
        g->diffCleared[g->difficulty] = true;
}