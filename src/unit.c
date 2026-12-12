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
        case UNIT_ENEMY:       // 敵方單位
            u->maxHp = 120;  u->attack = 12; u->speed = 55.0f;
            u->range = 50.0f;  u->cooldown = 1.0f; u->cost = 0; u->money = 100;
            break;
        case UNIT_ENEMY_STRONG: // 強敵：血厚、攻高、稍慢（第二關起出現）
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