// unit.c - 單位物件實作（物件設計）
// 依單位類型設定屬性數值，並初始化單位。
#include "game.h"
#include <string.h>

// 依類型設定單位的战斗屬性（血量、攻擊、速度、費用等）
static void unit_set_stats(Unit *u, UnitType type)
{
    switch (type)
    {
        case UNIT_CAT_BASIC:   // 基本貓：便宜、均衡
            u->maxHp = 100;  u->attack = 10; u->speed = 60.0f;
            u->range = 50.0f;  u->cooldown = 1.0f; u->cost = 50; u->money = 0;
            break;
        case UNIT_CAT_TANK:    // 坦克貓：貴、血厚、慢
            u->maxHp = 600;  u->attack = 2; u->speed = 40.0f;
            u->range = 25.0f;  u->cooldown = 1.2f; u->cost = 100; u->money = 0;
            break;
        case UNIT_CAT_RANGED:  // 遠程貓：遠距離輸出
            u->maxHp = 80;   u->attack = 20;  u->speed = 50.0f;
            u->range = 200.0f; u->cooldown = 1.5f; u->cost = 75; u->money = 0;
            break;
        case UNIT_CAT_BATTLE:  // 戰鬥貓：近距離輸出
            u->maxHp = 200;   u->attack = 18;  u->speed = 70.0f;
            u->range = 60.0f; u->cooldown = 0.5f; u->cost = 200; u->money = 0;
            break;
        case UNIT_CAT_SLOW:    // 冰凍貓：50% 機率緩速（速度變 1，持續 3 秒）
            u->maxHp = 120;   u->attack = 8;   u->speed = 55.0f;
            u->range = 125.0f; u->cooldown = 0.7f; u->cost = 100; u->money = 0;
            u->slowChance = 0.5f; u->slowDuration = 3.0f;
            break;
        case UNIT_CAT_FREEZE:  // 雷擊貓：30% 機率停止動作（無法移動與攻擊，持續 2 秒）
            u->maxHp = 100;   u->attack = 6;   u->speed = 60.0f;
            u->range = 100.0f; u->cooldown = 1.2f; u->cost = 120; u->money = 0;
            u->freezeChance = 0.3f; u->freezeDuration = 2.0f;
            break;
        case UNIT_CAT_KNOCK:   // 擊飛貓：40% 機率把敵人擊飛 100 距離
            u->maxHp = 150;   u->attack = 10;  u->speed = 50.0f;
            u->range = 70.0f; u->cooldown = 1.0f; u->cost = 120; u->money = 0;
            u->knockChance = 0.6f;
            break;
        case UNIT_CAT_HEAVY:   // 巨無霸貓：血厚攻擊高，但很慢
            u->maxHp = 1000;   u->attack = 90;  u->speed = 45.0f;
            u->range = 40.0f; u->cooldown = 1.8f; u->cost = 600; u->money = 0;
            u->isAoe = true;
            break;
        case UNIT_CAT_AOE:     // 砲擊貓：範圍攻擊（一次打範圍內所有敵人）
            u->maxHp = 150;   u->attack = 18;  u->speed = 45.0f;
            u->range = 120.0f; u->cooldown = 1.5f; u->cost = 200; u->money = 0;
            u->isAoe = true;
            break;
        case UNIT_CAT_WIND:    // 風暴貓：範圍攻擊＋50% 機率擊飛
            u->maxHp = 200;   u->attack = 15;  u->speed = 45.0f;
            u->range = 120.0f; u->cooldown = 1.6f; u->cost = 300; u->money = 0;
            u->isAoe = true; u->knockChance = 0.5f;
            break;
        case UNIT_CAT_DOUBLE:  // 連擊貓：2 段攻擊（0 秒與 0.15 秒），每段 15% 擊飛
            u->maxHp = 250;   u->attack = 8;   u->speed = 50.0f;
            u->range = 50.0f; u->cooldown = 1.2f; u->cost = 150; u->money = 0;
            u->knockChance = 0.15f; u->hit2Delay = 0.15f;
            break;
        case UNIT_CAT_HEALER:  // 補血貓：不攻擊、治療友軍（C：行為多樣化）
            u->maxHp = 90;   u->attack = 0;  u->speed = 45.0f;
            u->range = 150.0f; u->cooldown = 1.5f; u->cost = 100;
            u->healPower = 10;  // 每次治療量（改為後方支援後生存力大增，調降以維持平衡）
            break;
        case UNIT_ENEMY:       // 敵方單位（基礎值，實際由 tier 覆蓋）
            // 掉金 100 只是預設值：實際出怪的敵人會被 unit_apply_enemy_tier()
            // 依 tier 覆蓋成各級自己的掉金數值。
            u->maxHp = 120;  u->attack = 12; u->speed = 55.0f;
            u->range = 50.0f;  u->cooldown = 1.0f; u->cost = 0; u->money = 100;
            break;
        case UNIT_ENEMY_STRONG: // 強敵：血厚、攻高、稍慢（第二關起出現）
            // 強敵不走 tier 分級，掉金固定 250。
            u->maxHp = 400;  u->attack = 20; u->speed = 45.0f;
            u->range = 50.0f;  u->cooldown = 1.0f; u->cost = 0; u->money = 250;
            break;
    }
}

// 依強度分級設定敵方屬性（placeholder）。
// ★ character 分支請在此細化各級敵人的實際設計（可改成不同兵種/技能）。
// 以基礎敵人（HP120 / ATK12 / SPD55）為基準，依 tier 縮放。
// 各 tier 的「擊殺掉金」也在这里設定（u->money），想調整直接改各 case 的數值。
void unit_apply_enemy_tier(Unit *u, EnemyTier tier)
{
    u->tier = (int)tier;
    switch (tier)
    {
        case ENEMY_TIER_1:  // 嘍嘍：血少、速度快
            u->maxHp = 70;   u->attack = 7;  u->speed = 65.0f;
            u->range = 45.0f; u->cooldown = 0.9f;
            u->money = 60;   // 擊殺掉金
            break;
        case ENEMY_TIER_2:  // 普通：基準
            u->maxHp = 120;  u->attack = 12; u->speed = 55.0f;
            u->range = 50.0f; u->cooldown = 1.0f;
            u->money = 100;  // 擊殺掉金
            break;
        case ENEMY_TIER_3:  // 強：血厚
            u->maxHp = 200;  u->attack = 16; u->speed = 50.0f;
            u->range = 50.0f; u->cooldown = 1.1f;
            u->money = 150;  // 擊殺掉金
            break;
        case ENEMY_TIER_4:  // 精英：高攻高血
            u->maxHp = 320;  u->attack = 24; u->speed = 45.0f;
            u->range = 55.0f; u->cooldown = 1.2f;
            u->money = 220;  // 擊殺掉金
            break;
        case ENEMY_TIER_5:  // 王(BOSS)：極厚血、慢
            u->maxHp = 560;  u->attack = 36; u->speed = 35.0f;
            u->range = 60.0f; u->cooldown = 1.4f;
            u->money = 350;  // 擊殺掉金
            break;
    }
    u->hp = u->maxHp;
}

void unit_init(Unit *u, UnitType type, int direction, float x, float y)
{
    u->type = type;
    u->x = x;
    u->y = y;
    u->direction = direction;
    u->cooldownTimer = 0.0f;
    u->isAttacking = false;
    u->alive = true;
    u->tier = 0;  // 預設無分級（敵方由 unit_apply_enemy_tier 覆蓋）
    u->healPower = 0;
    // 依類型預設行為：補血貓為補血，其餘為戰鬥（敵方行為另行指派）
    u->behavior = (type == UNIT_CAT_HEALER) ? BEHAVIOR_HEALER : BEHAVIOR_FIGHTER;
    // 特殊效果預設為「無」，再由 unit_set_stats 依類型覆寫
    u->slowChance = 0.0f;    u->slowDuration = 0.0f;
    u->freezeChance = 0.0f;  u->freezeDuration = 0.0f;
    u->knockChance = 0.0f;   u->isAoe = false;
    u->hit2Delay = 0.0f;     u->hit2Timer = 0.0f; u->hit2Target = -1;
    u->slowTimer = 0.0f;     u->freezeTimer = 0.0f;
    u->knockTimer = 0.0f;    u->knockStartX = x; u->knockDist = 0.0f;
    unit_set_stats(u, type);
    u->hp = u->maxHp;
}

// 套用行為對屬性的修正（C：敵人行為多樣化）。
// 補血：不攻擊、治療範圍大、間隔固定；突進：更快但血更少。
// healPower 由呼叫端（game.c）依難度/強度設定，這裡只給內建預設。
void unit_apply_behavior(Unit *u, UnitBehavior beh)
{
    u->behavior = beh;
    switch (beh)
    {
        case BEHAVIOR_HEALER:
            u->attack = 0;            // 補血貓不攻擊
            u->range = 150.0f;        // 治療範圍
            u->cooldown = 1.5f;       // 治療間隔
            if (u->healPower <= 0) u->healPower = 20; // 預設補量（可被呼叫端覆蓋）
            break;
        case BEHAVIOR_RUSHER:
            u->speed *= 1.6f;                    // 速度更快
            u->maxHp = (int)(u->maxHp * 0.6f);   // 血量更少
            u->hp = u->maxHp;
            break;
        case BEHAVIOR_FIGHTER:
        default:
            break;
    }
}

// 取得某類型的出擊費用（供 UI 按鈕顯示，不需建立單位）
int unit_cost(UnitType type)
{
    Unit tmp;
    unit_set_stats(&tmp, type);
    return tmp.cost;
}

// 取得某類型的完整數值樣本（供角色選擇詳細面板顯示，含特殊效果欄位）。
// 會套用等級加成（HP／攻擊），讓面板顯示的數值＝實際出戰的數值。
// 回傳的 Unit 只含屬性數值，不具戰場狀態（alive/x/y 等未初始化）。
Unit unit_stats_preview(UnitType type, int level)
{
    Unit tmp;
    memset(&tmp, 0, sizeof(tmp));
    tmp.type = type;
    unit_set_stats(&tmp, type);
    unit_apply_level(&tmp, level);   // 套用等級加成（內部會把 hp 補滿）
    return tmp;
}

// ===== 貓咪等級加成（固定數值，每隻貓不同）=====
// 每升 1 級「固定增加」的數值，想調整平衡直接改這裡。
// 索引＝UnitType（用列舉值當索引，不怕順序寫錯）。
// 原則：血厚的貓 HP 加得多、輸出貓攻擊加得多；補血貓攻擊加 0（本來就不攻擊）。
static const int healthPerLevel[NUM_PLAYER_CATS] = {
    [UNIT_CAT_BASIC]  = 20,    // 基本貓：均衡
    [UNIT_CAT_TANK]   = 60,   // 坦克貓：血厚，HP 加最多
    [UNIT_CAT_RANGED] = 8,    // 遠程貓：血薄，HP 加少
    [UNIT_CAT_HEALER] = 8,    // 補血貓：只吃 HP 加成
    [UNIT_CAT_BATTLE] = 30,   // 戰鬥貓：中量
    [UNIT_CAT_SLOW]   = 15,   // 冰凍貓
    [UNIT_CAT_FREEZE] = 12,    // 雷擊貓
    [UNIT_CAT_KNOCK]  = 15,   // 擊飛貓
    [UNIT_CAT_HEAVY]  = 50,   // 巨無霸貓：HP 加最多
    [UNIT_CAT_AOE]    = 12,   // 砲擊貓
    [UNIT_CAT_WIND]   = 15,   // 風暴貓
    [UNIT_CAT_DOUBLE] = 24,   // 連擊貓
};

static const int attackPerLevel[NUM_PLAYER_CATS] = {
    [UNIT_CAT_BASIC]  = 3,    // 基本貓
    [UNIT_CAT_TANK]   = 0.5f,    // 坦克貓：本來攻擊就低，加少
    [UNIT_CAT_RANGED] = 2,    // 遠程貓
    [UNIT_CAT_HEALER] = 0,    // 補血貓：不攻擊，加 0
    [UNIT_CAT_BATTLE] = 4,    // 戰鬥貓：攻擊加最多之一
    [UNIT_CAT_SLOW]   = 2,    // 冰凍貓
    [UNIT_CAT_FREEZE] = 2,    // 雷擊貓
    [UNIT_CAT_KNOCK]  = 2,    // 擊飛貓
    [UNIT_CAT_HEAVY]  = 6,    // 巨無霸貓：攻擊加最多
    [UNIT_CAT_AOE]    = 3,    // 砲擊貓
    [UNIT_CAT_WIND]   = 3,    // 風暴貓
    [UNIT_CAT_DOUBLE] = 2,    // 連擊貓（每段都吃加成，實際輸出 ×2）
};

// 取得某隻貓「每級固定加成」的 HP／攻擊（供升級畫面預覽顯示）
void unit_level_bonus(UnitType type, int *hpPer, int *atkPer)
{
    *hpPer = healthPerLevel[type];
    *atkPer = attackPerLevel[type];
}

// 依等級增加 HP 與攻擊（固定數值）：1 級＝原始數值，之後每級 +healthPerLevel／attackPerLevel。
// 例：基本貓 3 級 = HP 100 + 2×8 = 116、攻擊 10 + 2×2 = 14。
// 補血貓攻擊加 0，所以只吃到 HP 加成。
// 注意：呼叫端要在 unit_init() 之後才呼叫，否則會被 unit_init 內的 hp 重設蓋掉。
void unit_apply_level(Unit *u, int level)
{
    if (level < 1) level = 1;
    if (level > CAT_MAX_LEVEL) level = CAT_MAX_LEVEL;

    int steps = level - 1;   // 升了幾級（1 級＝0 級加成）
    u->maxHp  += steps * healthPerLevel[u->type];
    u->attack += steps * attackPerLevel[u->type];
    u->hp = u->maxHp;   // 升級後以滿血出生
}
