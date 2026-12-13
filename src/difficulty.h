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
    float accelFloor;          // 出怪加速下限：speedup 的最低值（越小→後期出怪越快）
    float incomeMul;           // 玩家被動收入倍率
    int   startMoney;          // 初始金錢
    float threatRamp;          // 威脅值隨時間上升速率（每秒）

    // --- B/C：敵人組成與事件 ---
    int   minTier;             // 可出現的最低敵人強度（0~4）
    int   maxTier;             // 可出現的最高敵人強度（0~4）
    float healerChance;        // 每隻敵人是「補血貓」的機率（0~1）
    float rusherChance;        // 每隻敵人是「突進兵」的機率（0~1）
    float eventInterval;       // 特殊事件基礎間隔（秒；0=不觸發事件）
    float eventJitter;         // 事件間隔隨機擾動（±秒）
} DifficultyConfig;

// 取得某難度的配置
const DifficultyConfig* difficulty_config(Difficulty d);

// 取得難度中文名（供選單／HUD）
const char* difficulty_name(Difficulty d);

// 出怪排程：依難度與已進行時間，決定這次要出的敵人強度分級
EnemyTier difficulty_pick_tier(Difficulty d, float elapsed);

// 出怪排程：計算下一次出怪的間隔（含隨機擾動，不固定）
float difficulty_next_interval(Difficulty d, float elapsed);

// 行為指派：依難度機率決定這隻敵人的行為（戰鬥/補血/突進）
UnitBehavior difficulty_assign_behavior(Difficulty d);

// 事件排程：計算下一次特殊事件的間隔（含隨機擾動）
float difficulty_next_event_interval(Difficulty d);

// 取得某難度會出現在選單預覽的「敵人貓」描述（寫入 buf，供關卡選擇頁顯示）
void difficulty_enemy_preview(Difficulty d, char *buf, int bufSize);

#endif // DIFFICULTY_H