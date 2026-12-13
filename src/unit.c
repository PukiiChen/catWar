// unit.c - 單位物件實作（物件設計）
// 依單位類型設定屬性數值，並初始化單位。
#include "game.h"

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
            u->maxHp = 300;  u->attack = 2; u->speed = 40.0f;
            u->range = 30.0f;  u->cooldown = 1.2f; u->cost = 100; u->money = 0;
            break;
        case UNIT_CAT_RANGED:  // 遠程貓：遠距離輸出
            u->maxHp = 80;   u->attack = 8;  u->speed = 50.0f;
            u->range = 200.0f; u->cooldown = 1.5f; u->cost = 75; u->money = 0;
            break;
        case UNIT_CAT_Battle:  // 戰鬥貓：近距離輸出
            u->maxHp = 200;   u->attack = 12;  u->speed = 70.0f;
            u->range = 60.0f; u->cooldown = 0.8f; u->cost = 200; u->money = 0;
            break;
        case UNIT_CAT_SLOW:    // 冰凍貓：50% 機率緩速（速度變 1，持續 3 秒）
            u->maxHp = 120;   u->attack = 8;   u->speed = 55.0f;
            u->range = 50.0f; u->cooldown = 1.0f; u->cost = 100; u->money = 0;
            u->slowChance = 0.5f; u->slowDuration = 3.0f;
            break;
        case UNIT_CAT_FREEZE:  // 雷擊貓：30% 機率停止動作（持續 2 秒）
            u->maxHp = 100;   u->attack = 6;   u->speed = 60.0f;
            u->range = 50.0f; u->cooldown = 1.2f; u->cost = 120; u->money = 0;
            u->freezeChance = 0.3f; u->freezeDuration = 2.0f;
            break;
        case UNIT_CAT_KNOCK:   // 擊飛貓：40% 機率把敵人擊飛 100 距離
            u->maxHp = 150;   u->attack = 10;  u->speed = 50.0f;
            u->range = 50.0f; u->cooldown = 1.0f; u->cost = 120; u->money = 0;
            u->knockChance = 0.4f;
            break;
        case UNIT_CAT_HEAVY:   // 巨無霸貓：血厚攻擊高，但很慢
            u->maxHp = 600;   u->attack = 30;  u->speed = 35.0f;
            u->range = 40.0f; u->cooldown = 1.2f; u->cost = 250; u->money = 0;
            break;
        case UNIT_CAT_AOE:     // 砲擊貓：範圍攻擊（一次打範圍內所有敵人）
            u->maxHp = 150;   u->attack = 12;  u->speed = 45.0f;
            u->range = 120.0f; u->cooldown = 1.5f; u->cost = 200; u->money = 0;
            u->isAoe = true;
            break;
        case UNIT_CAT_WIND:    // 風暴貓：範圍攻擊＋50% 機率擊飛
            u->maxHp = 200;   u->attack = 15;  u->speed = 45.0f;
            u->range = 120.0f; u->cooldown = 1.6f; u->cost = 300; u->money = 0;
            u->isAoe = true; u->knockChance = 0.5f;
            break;
        case UNIT_CAT_DOUBLE:  // 連擊貓：2 段攻擊（0 秒與 0.15 秒），每段 15% 擊飛
            u->maxHp = 150;   u->attack = 8;   u->speed = 50.0f;
            u->range = 50.0f; u->cooldown = 1.2f; u->cost = 150; u->money = 0;
            u->knockChance = 0.15f; u->hit2Delay = 0.15f;
            break;
        case UNIT_ENEMY:       // 敵方單位
            u->maxHp = 120;  u->attack = 12; u->speed = 55.0f;
            u->range = 50.0f;  u->cooldown = 1.0f; u->cost = 0; u->money = 100;
            break;
        case UNIT_ENEMY_STRONG: // 強敵：血厚、攻高、稍慢（數值保留，目前不會自動出現，留給難度系統觸發）
            u->maxHp = 400;  u->attack = 20; u->speed = 45.0f;
            u->range = 50.0f;  u->cooldown = 1.0f; u->cost = 0; u->money = 250;
            break;
    }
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

// 取得某類型的出擊費用（供 UI 按鈕顯示，不需建立單位）
int unit_cost(UnitType type)
{
    Unit tmp;
    unit_set_stats(&tmp, type);
    return tmp.cost;
}
