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

// ===== UI 出擊按鈕（下方選擇角色，分兩列、每列 5 個）=====
#define NUM_SPAWN_BUTTONS 10
#define BUTTON_W 150
#define BUTTON_H 56
#define BUTTON_GAP 12      // 同列按鈕的水平間距
#define BUTTON_ROW_GAP 8   // 兩列之間的垂直間距
#define BUTTON_COLS 5      // 每列 5 個
#define BUTTON_Y (SCREEN_HEIGHT - 12 - BUTTON_H * 2 - BUTTON_ROW_GAP) // 上列 Y

// ===== 枚舉 =====
typedef enum {
    STATE_LEVEL_SELECT,  // 關卡選擇畫面
    STATE_SQUAD,         // 編隊選擇畫面
    STATE_PLAYING,
    STATE_WIN,
    STATE_LOSE
} GameState;

typedef enum {
    UNIT_CAT_BASIC,   // 基本貓：便宜、均衡
    UNIT_CAT_TANK,    // 坦克貓：較貴、血厚慢速
    UNIT_CAT_RANGED,  // 遠程貓：遠距離攻擊
    UNIT_CAT_Battle,  // 戰鬥貓：近距離輸出
    UNIT_CAT_SLOW,    // 冰凍貓：攻擊有機率使敵人緩速（速度變 1）
    UNIT_CAT_FREEZE,  // 雷擊貓：攻擊有機率使敵人動作停止
    UNIT_CAT_KNOCK,   // 擊飛貓：攻擊有機率把敵人擊飛 100 距離
    UNIT_CAT_HEAVY,   // 巨無霸貓：血厚攻擊高（無特殊效果）
    UNIT_CAT_AOE,     // 砲擊貓：範圍攻擊，一次打範圍內所有敵人
    UNIT_CAT_WIND,    // 風暴貓：範圍攻擊＋有機率擊飛
    UNIT_CAT_DOUBLE,  // 連擊貓：2 段攻擊（0 秒與 0.15 秒各 hit 一次）
    UNIT_ENEMY,       // 敵方單位
    UNIT_ENEMY_STRONG // 強敵：第二關起出現，血厚攻高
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
    int money;             // 打倒敵人獲得的金錢
    bool isAttacking;      // 目前是否處於攻擊狀態
    bool alive;            // 是否存活

    // --- 特殊攻擊效果（依貓咪種類設定，見 unit.c）---
    float slowChance;      // 命中時「緩速」機率（0～1）
    float slowDuration;    // 緩速持續秒數（期間速度強制變為 1）
    float freezeChance;    // 命中時「停止」機率（0～1）
    float freezeDuration;  // 停止持續秒數（期間無法移動）
    float knockChance;     // 命中時「擊飛」機率（0～1）
    bool  isAoe;           // 範圍攻擊：一次攻擊範圍內所有敵人

    // --- 2 段攻擊（連擊貓：攻擊瞬間與 0.15 秒後各 hit 一次）---
    float hit2Delay;       // 第二段命中延遲秒數（0 = 一般單段攻擊）
    float hit2Timer;       // 執行期倒數：第二段還差幾秒（0 = 無待定第二段）
    int   hit2Target;      // 第二段目標：units[] 索引，-1 = 打基地

    // --- 狀態計時器（被擊中時套用，隨時間遞減）---
    float slowTimer;       // 剩餘緩速時間（0 = 正常）
    float freezeTimer;     // 剩餘停止時間（0 = 正常）

    // --- 擊飛狀態（在空中時：無法攻擊、被其他人無視）---
    float knockTimer;      // 剩餘擊飛時間（0 = 沒被擊飛）
    float knockStartX;     // 擊飛起點的 X
    float knockDist;       // 實際擊飛距離（帶正負號：正=往右、負=往左）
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
    int level;                 // 目前關卡（0 起算）
    int money;                 // 工人貓（出擊資源）
    int maxMoney;
    Unit  units[MAX_UNITS];    // 所有單位
    int   unitCount;           // 目前存活單位數
    Base  playerBase;
    Base  enemyBase;
    float enemySpawnTimer;     // 敵方出怪計時器
    float enemySpawnInterval;  // 敵方出怪間隔（秒）
    float incomeAccrue;        // 金錢累積器（被動收入用）
    int   workerLevel;         // 工作貓升級等級（越高收入越快）
    int   enemySpawnCount;     // 敵方累計出怪次數（供強敵輪替用）
    int   maxEnemies;          // 本關存活的敵方單位上限

    // --- 編隊（出擊按鈕只顯示編隊中的貓；-1 = 空位）---
    int   squad[NUM_SPAWN_BUTTONS]; // 10 個上場位置存的 UnitType
    int   squadBrowse;         // 編隊畫面：下半部目前瀏覽的貓咪索引（0～9）
    int   squadSlot;           // 編隊畫面：上半部選取的編隊位置（0～9）
} Game;

// ===== 函式原型 =====

// --- 物件設計（unit.c / base.c）---
void unit_init(Unit *u, UnitType type, int direction, float x, float y);
void base_init(Base *b, bool isPlayerBase);
int  unit_cost(UnitType type);   // 取得某類型的出擊費用（供 UI 顯示）

// --- 遊戲邏輯（game.c）---
void game_init(Game *g);
void game_init_level(Game *g, int level); // 以指定關卡開始遊戲
void game_goto_level_select(Game *g);     // 回到關卡選擇畫面
int  game_num_levels(void);               // 關卡總數
const char* game_level_desc(int level);   // 關卡說明文字（給 UI 顯示）
void game_update(Game *g, float dt);
void game_spawnUnit(Game *g, UnitType type, int side); // side: 1=玩家, -1=敵方
int  game_worker_upgrade_cost(const Game *g); // 下次工作貓升級費用
bool game_upgrade_worker(Game *g);            // 嘗試升級工作貓，回傳成功與否
float game_income_rate(const Game *g);        // 目前被動收入（金錢/秒）
int  game_enemy_count(const Game *g);         // 存活的敵方單位數

// --- 編隊（game.c）---
UnitType game_cat_type(int i);        // 第 i 隻貓咪的類型（0～9）
int  game_num_cats(void);             // 貓咪總數
void game_goto_squad(Game *g);        // 進入編隊選擇畫面
void game_squad_reset(Game *g);       // 重設為預設編隊（10 隻全上場）
void game_squad_select_slot(Game *g, int slot); // 選取要替換的編隊位置
void game_squad_add(Game *g, UnitType type);    // 把目前瀏覽的貓放入選取位置
void game_squad_browse_move(Game *g, int delta);// 左右切換瀏覽的貓咪
void game_spawn_squad_slot(Game *g, int slot);  // 出擊編隊第 slot 格的貓

// --- 美術音效（render.c / audio.c）---
void game_render(const Game *g);
int  spawn_button_hit(const Game *g, float mx, float my); // 點到哪個出擊按鈕？回傳編隊中的 UnitType，無則 -1
int  level_button_hit(float mx, float my);  // 點到哪個關卡按鈕？回傳關卡索引，無則 -1
int  worker_button_hit(float mx, float my); // 點到工作貓升級按鈕？回傳 1，無則 -1
int  squad_enter_button_hit(float mx, float my); // 關卡選擇畫面的「編隊選擇」按鈕？回傳 1，無則 -1
int  squad_slot_hit(float mx, float my);    // 編隊畫面：點到哪個編隊位置？回傳 0～9，無則 -1
int  squad_browse_hit(float mx, float my);  // 編隊畫面：點到下半部瀏覽卡？回傳 1，無則 -1
int  squad_confirm_hit(float mx, float my); // 編隊畫面：點到「確定」？回傳 1，無則 -1
int  squad_reset_hit(float mx, float my);   // 編隊畫面：點到「重置」？回傳 1，無則 -1
int  squad_arrow_hit(float mx, float my);   // 編隊畫面：點到左/右箭頭？回傳 -1（左）、+1（右）、0（無）
void audio_init(void);
void audio_play_hit(void);

#endif // GAME_H