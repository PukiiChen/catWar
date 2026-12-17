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
#define BASE_X_PLAYER  100.0f   // 玩家基地 X
#define BASE_X_ENEMY    1180.0f  // 敵方基地 X

// ===== UI 出擊按鈕（下方選擇角色）=====
#define NUM_SPAWN_BUTTONS 3
#define BUTTON_W 170
#define BUTTON_H 70
#define BUTTON_GAP 30
#define BUTTON_Y (SCREEN_HEIGHT - BUTTON_H - 20)

// ===== 枚舉 =====
typedef enum {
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
    int direction;         // 1=向右(玩家方), -1=向左(敵方)
    int cost;              // 出擊費用（工人貓）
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
} Game;

// ===== 函式原型 =====

// --- 物件設計（unit.c / base.c）---
void unit_init(Unit *u, UnitType type, int direction, float x, float y);
void base_init(Base *b, bool isPlayerBase);
int  unit_cost(UnitType type);   // 取得某類型的出擊費用（供 UI 顯示）

// --- 遊戲邏輯（game.c）---
void game_init(Game *g);
void game_update(Game *g, float dt);
void game_spawnUnit(Game *g, UnitType type, int side); // side: 1=玩家, -1=敵方

// --- 美術音效（render.c / audio.c）---
void game_render(const Game *g);
int  spawn_button_hit(float mx, float my);  // 點到哪個出擊按鈕？回傳 UnitType，無則 -1
void audio_init(void);
void audio_update(void);     // 每幀呼叫：更新 BGM 串流
void audio_shutdown(void);   // 關閉前呼叫：釋放 BGM
void audio_play_hit(void);    // 攻擊命中
void audio_play_spawn(void);  // 玩家出擊
void audio_play_death(void);  // 單位死亡
void audio_play_denied(void); // 錢不夠
void audio_play_win(void);    // 勝利
void audio_play_lose(void);   // 失敗

#endif // GAME_H