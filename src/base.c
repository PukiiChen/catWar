// base.c - 基地物件實作（物件設計）
// 初始化玩家/敵方基地的位置與血量。
#include "game.h"

void base_init(Base *b, bool isPlayerBase)
{
    b->isPlayerBase = isPlayerBase;
    b->x = isPlayerBase ? BASE_X_PLAYER : BASE_X_ENEMY;
    b->y = GROUND_Y;
    b->maxHp = 1000;
    b->hp = b->maxHp;
}