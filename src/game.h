// game.h - Cat War 核心資料結構（物件設計）
// 定義遊戲中所有物件：單位（貓咪/敵人）、基地、遊戲狀態。
// 這是遊戲logic與art-audio分支的共用基礎。
#ifndef GAME_H
#define GAME_H

#include <stdbool.h>

// ===== 常數 =====
#define SCREEN_WIDTH   1280
#define SCREEN_HEIGHT  720
#define MAX_UNITS      64
#define GROUND_Y       560.0f   // 單位行走的地面 Y 座標
#define BASE_X_PLAYER  1180.0f  // 玩家基地 X（右側）
#define BASE_X_ENEMY    100.0f  // 敵方基地 X（左側）

// ===== UI 出擊按鈕（下方選擇角色）=====
#define NUM_SPAWN_BUTTONS 3
#define BUTTON_W 170
#define BUTTON_H 70
#define BUTTON_GAP 30
#define BUTTON_Y (SCREEN_HEIGHT - BUTTON_H - 20)

// ===== 枚舉 =====
typedef enum {
    STATE_MENU,      // 難度選單（遊戲開始畫面）
    STATE_TITLE,
    STATE_PLAYING,
    STATE_WIN,
    STATE_LOSE
} GameState;

typedef enum {
    UNIT_CAT_BASIC,   // 基本貓：便宜、均衡
    UNIT_CAT_TANK,    // 坦克貓：較貴、血厚慢速
    UNIT_CAT_RANGED,  // 遠程貓：遠距離攻擊
    UNIT_ENEMY        // 敵方單位
} UnitType;

// ===== 難度（五關，選單可選）=====
// 每個難度使用不同的敵人組合與出怪節奏（見 difficulty.c）。
#define NUM_DIFFICULTIES 5
typedef enum {
    DIFF_EASY,       // 簡單
    DIFF_NORMAL,     // 普通
    DIFF_HARD,       // 困難
    DIFF_EXTREME,    // 極限
    DIFF_NIGHTMARE,  // 噩夢
} Difficulty;

// ===== 敵人強度分級（五級）=====
// 由 character 分支設計各級實際數值；difficulties 分支負責分類與出怪排程。
#define NUM_ENEMY_TIERS 5
typedef enum {
    ENEMY_TIER_1,   // 嘍嘍：血少、速度快
    ENEMY_TIER_2,   // 普通：基準強度
    ENEMY_TIER_3,   // 強：血厚
    ENEMY_TIER_4,   // 精英：高攻高血
    ENEMY_TIER_5,   // 王(BOSS)：極厚血、慢、體型大
} EnemyTier;

// ===== 結構 =====

// 單位（貓咪或敵人都用同一結構，用 direction 區分陣營）
typedef struct {
    UnitType type;
    float x, y;            // 位置
    float speed;           // 移動速度（像素/秒）
    int hp, maxHp;         // 血量
    int attack;            // 攻擊力
    float range;           // 攻擊距離
    float cooldown;        // 攻擊間隔（秒）
    float cooldownTimer;   // 攻擊冷卻計時器
    int direction;         // 移動方向：1=向右, -1=向左（我方往左、敵方往右）
    int cost;              // 出擊費用（工人貓）
    int tier;              // 敵人強度分級（僅敵方使用；貓咪為 0）
    bool isAttacking;      // 目前是否處於攻擊狀態
    bool alive;            // 是否存活
} Unit;

// 基地
typedef struct {
    float x, y;            // 位置
    int hp, maxHp;         // 血量
    bool isPlayerBase;     // 是否為玩家基地
} Base;

// 遊戲整體狀態
typedef struct {
    GameState state;
    int money;                 // 工人貓（出擊資源）
    int maxMoney;
    Unit  units[MAX_UNITS];    // 所有單位
    int   unitCount;           // 目前存活單位數
    Base  playerBase;
    Base  enemyBase;
    float enemySpawnTimer;     // 敵方出怪計時器
    float enemySpawnInterval;  // 敵方出怪間隔（秒）
    float incomeAccrue;        // 金錢累積器（被動收入用）
    Difficulty difficulty;     // 目前難度
    float elapsedTime;         // 遊戲已進行時間（秒），供出怪時間軸使用
} Game;

// ===== 函式原型 =====

// --- 物件設計（unit.c / base.c）---
void unit_init(Unit *u, UnitType type, int direction, float x, float y);
void base_init(Base *b, bool isPlayerBase);
int  unit_cost(UnitType type);   // 取得某類型的出擊費用（供 UI 顯示）
void unit_apply_enemy_tier(Unit *u, EnemyTier tier); // 依強度分級設定敵方屬性（character 分支可細化）

// --- 遊戲邏輯（game.c）---
void game_init(Game *g, Difficulty diff);
void game_update(Game *g, float dt);
void game_spawnUnit(Game *g, UnitType type, int side); // side: 1=玩家, -1=敵方
void game_spawnEnemy(Game *g, EnemyTier tier);         // 依強度分級生成敵方單位

// --- 美術音效（render.c / audio.c）---
void game_render(const Game *g);
int  spawn_button_hit(float mx, float my);  // 點到哪個出擊按鈕？回傳 UnitType，無則 -1
void audio_init(void);
void audio_play_hit(void);

#endif // GAME_H