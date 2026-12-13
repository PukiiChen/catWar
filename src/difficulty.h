// difficulty.h - 難度系統（difficulties 分支）
// 定義五種難度的平衡參數與出怪排程邏輯。
// 出怪時間「不固定」：以威脅值（時間推進）+ 隨機擾動決定敵人強度與間隔。
#ifndef DIFFICULTY_H
#define DIFFICULTY_H

#include "game.h"

// 單一難度的平衡配置
typedef struct {
    const char *name;          // 難度中文名（選單顯示）
    float enemyHpMul;          // 敵人血量倍率
    float enemyAtkMul;         // 敵人攻擊倍率
    float enemySpeedMul;       // 敵人速度倍率
    float baseSpawnInterval;   // 基礎出怪間隔（秒）
    float spawnJitter;         // 出怪間隔隨機擾動（±秒）
    float incomeMul;           // 玩家被動收入倍率
    int   startMoney;          // 初始金錢
    float threatRamp;          // 威脅值隨時間上升速率（每秒）
} DifficultyConfig;

// 取得某難度的配置
const DifficultyConfig* difficulty_config(Difficulty d);

// 取得難度中文名（供選單／HUD）
const char* difficulty_name(Difficulty d);

// 出怪排程：依難度與已進行時間，決定這次要出的敵人強度分級
EnemyTier difficulty_pick_tier(Difficulty d, float elapsed);

// 出怪排程：計算下一次出怪的間隔（含隨機擾動，不固定）
float difficulty_next_interval(Difficulty d, float elapsed);

#endif // DIFFICULTY_H