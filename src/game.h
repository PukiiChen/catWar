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

// ===== UI 出擊按鈕（下方選擇角色，分兩列、每列 5 個）=====
#define NUM_SPAWN_BUTTONS 5
#define BUTTON_W 150
#define BUTTON_H 56
#define BUTTON_GAP 12      // 同列按鈕的水平間距
#define BUTTON_ROW_GAP 8   // 兩列之間的垂直間距
#define BUTTON_COLS 5      // 每列 5 個
#define BUTTON_Y (SCREEN_HEIGHT - 12 - BUTTON_H) // 單列 Y（最多 5 隻＝一列）

// 同陣營單位之間的最小間距（避免完全重疊、形成排隊）。
// 需大於角色圖寬（我方 30、敵方最大 46）才不會互相疊在一起。
#define UNIT_SPACING 34.0f
// 敵方單位數量上限（保留槽位給玩家，避免敵方佔滿 MAX_UNITS）。
// 下調以降低戰場擁擠度。
#define MAX_ENEMY_UNITS 18
// 玩家可選擇的貓咪種類數（見 UnitType），一次最多上場 NUM_SPAWN_BUTTONS 隻
#define NUM_PLAYER_CATS 12

// ===== 錢包（被動收入升級）=====
// 戰鬥中錢隨時間增加；升「錢包等級」可加快收入速度，攢錢出強角。
#define WALLET_MAX_LEVEL    10      // 錢包最高等級
#define WALLET_BASE_COST    50      // 升下一級費用 = WALLET_BASE_COST × 目前等級
#define WALLET_INCOME_BONUS 0.30f   // 每級被動收入 +30%

// ===== 貓咪等級（共用經驗池升級）=====
// 勝利獲得經驗存入共用經驗池；在主選單「升級」畫面花經驗幫每隻貓升級。
// 每升 1 級：HP 與攻擊各加「固定數值」，每隻貓數值不同（見 unit.c 的
// healthPerLevel／attackPerLevel 表，想調整直接改那兩張表）。
#define CAT_MAX_LEVEL      10      // 每隻貓最高 10 級
#define CAT_LEVEL_BASE_COST 25     // 升下一級費用 = CAT_LEVEL_BASE_COST × 目前等級

// ===== 工人貓等級（永久升級，提升被動收入的基礎速度）=====
// 在角色選擇畫面花共用經驗幫「工人貓」升級；每級提升被動收入基礎速度。
// 存檔保存、永久有效（與戰鬥中會重置的「錢包」是兩套獨立系統）。
#define WORKER_MAX_LEVEL       10      // 工人貓最高 10 級
#define WORKER_LEVEL_BASE_COST 25      // 升下一級費用 = WORKER_LEVEL_BASE_COST × 目前等級
#define WORKER_INCOME_BONUS    0.25f   // 每級被動收入基礎速度 +25%

// ===== 貓罐頭／貓咪抽蛋（meta 進度）=====
// 勝利必得貓罐頭（數量依難度），罐頭用於抽蛋解鎖新貓咪；
// 勝利另有極低機率直接掉落一隻未解鎖的貓咪。
#define GACHA_COST       10      // 抽一次蛋消耗的貓罐頭
#define CAT_DROP_CHANCE  0.05f   // 勝利時直接掉落角色的機率（普通關 5%）

// ===== 枚舉 =====
typedef enum {
    STATE_MENU,        // 主選單（標題 + 大按鈕）
    STATE_CAT_SELECT,  // 角色選擇畫面（挑最多 NUM_SPAWN_BUTTONS 隻出擊貓）
    STATE_DIFFICULTY,  // 關卡（難度）選擇畫面
    STATE_STAGE_MODE,  // 關卡模式選擇（一般關卡 / 特殊關卡）
    STATE_SPECIAL,     // 特殊關卡選擇畫面
    STATE_NAKED_SELECT,// 裸奔關：戰前選擇 1 隻貓
    STATE_GACHA,       // 貓咪抽蛋畫面（用貓罐頭解鎖新貓咪）
    STATE_PLAYING,
    STATE_WIN,
    STATE_LOSE
} GameState;

// 注意：玩家貓咪必須從 0 起連續排列（catPicked[] 以列舉值為索引、
// game_apply_loadout 會把索引直接轉回 UnitType），敵方類型放在最後。
typedef enum {
    UNIT_CAT_BASIC,   // 基本貓：便宜、均衡
    UNIT_CAT_RANGED,  // 遠程貓：遠距離攻擊（費用 75，排在坦克貓 100 之前）
    UNIT_CAT_TANK,    // 坦克貓：較貴、血厚慢速
    UNIT_CAT_HEALER,  // 補血貓：不攻擊、治療範圍內友軍
    UNIT_CAT_BATTLE,  // 戰鬥貓：近戰攻擊高
    UNIT_CAT_SLOW,    // 冰凍貓：命中 50% 機率緩速（速度變 1，持續 3 秒）
    UNIT_CAT_FREEZE,  // 雷擊貓：命中 30% 機率停止動作（持續 2 秒）
    UNIT_CAT_KNOCK,   // 擊飛貓：命中 40% 機率把敵人擊飛 100 距離
    UNIT_CAT_HEAVY,   // 巨無霸貓：血厚攻擊高，但很慢
    UNIT_CAT_AOE,     // 砲擊貓：範圍攻擊（一次打範圍內所有敵人）
    UNIT_CAT_WIND,    // 風暴貓：遠距離範圍攻擊
    UNIT_CAT_DOUBLE,  // 連擊貓：攻擊後 0.15 秒再 hit 一次（共兩段）
    UNIT_ENEMY,       // 敵方單位（基礎值，實際由 tier 覆蓋）
    UNIT_ENEMY_STRONG // 強敵：血厚、攻高、稍慢（精英事件出現）
} UnitType;

// ===== 單位行為（C：行為多樣化）=====
// 與 tier 獨立：決定單位的「做什麼」，而非「多強」。
typedef enum {
    BEHAVIOR_FIGHTER,  // 一般戰鬥：接近敵人並攻擊
    BEHAVIOR_HEALER,   // 補血：不攻擊，定期治療範圍內血量最低的友軍
    BEHAVIOR_RUSHER,   // 突進：速度快、血量低，直衝對方基地（無視小兵）
} UnitBehavior;

// ===== 特殊波次／事件（B）=====
#define NUM_EVENTS 3
typedef enum {
    EVENT_RAID = 0,     // 突襲波次：短時間大量出怪
    EVENT_ELITE,        // 精英來襲：生成一隻高強度敵人（王/精英）
    EVENT_HEAL_WAVE,    // 補血增援：生成補血貓
    EVENT_FINAL_PHASE,  // 最終階段：敵方基地垂死、停止出怪（僅顯示橫幅，非隨機事件）
} EventType;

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

// ===== 特殊關卡（常設活動關卡，固定以普通難度為基礎）=====
#define NUM_SPECIAL_STAGES 3
typedef enum {
    SPECIAL_NONE = -1,  // 非特殊關卡
    SPECIAL_RICH  = 0,  // 有錢人的遊戲：收入 x5、敵人血 x3
    SPECIAL_NAKED = 1,  // 裸奔關：只能帶 1 隻貓，該貓全屬性 x2
    SPECIAL_FAST  = 2,  // 快節奏：出怪間隔減半、90 秒生存即勝利
} SpecialStage;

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
    int money;             // 被擊殺時給予對手的金錢（敵方units用）
    int tier;              // 敵人強度分級（僅敵方使用；貓咪為 0）
    UnitBehavior behavior; // 行為（戰鬥/補血/突進）
    int healPower;         // 補血量（僅補血單位使用）
    bool isAttacking;      // 目前是否處於攻擊狀態
    bool alive;            // 是否存活

    // --- 特殊攻擊效果（依貓咪種類設定，見 unit.c）---
    float slowChance;      // 命中時「緩速」機率（0～1）
    float slowDuration;    // 緩速持續秒數（期間速度強制變為 1）
    float freezeChance;    // 命中時「停止」機率（0～1）
    float freezeDuration;  // 停止持續秒數（期間無法移動也無法攻擊）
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
    bool  enemySpawningStopped;// 敵方基地垂死時停止出怪（最終階段，讓玩家能收尾）
    float incomeAccrue;        // 金錢累積器（被動收入用）
    Difficulty difficulty;     // 目前難度
    Difficulty menuDiff;       // 關卡選擇畫面目前游標選到的難度（左右切換）
    SpecialStage specialStage; // 目前特殊關卡（SPECIAL_NONE=非特殊關卡）
    int menuSpecial;           // 特殊關卡選擇畫面目前游標選到的特殊關卡
    float elapsedTime;         // 遊戲已進行時間（秒），供出怪時間軸使用
    float denyTimer;           // >0 時顯示「錢不夠！」提示（出擊被拒絕的反饋）

    // --- 出擊貓咪選擇（B：首頁挑三隻）---
    bool     catPicked[NUM_PLAYER_CATS]; // 選單中每種貓是否被選（持久化）
    UnitType loadout[NUM_SPAWN_BUTTONS]; // 本場上場的貓咪（最多 NUM_SPAWN_BUTTONS 隻）
    int      loadoutCount;                // loadout 中實際數量
    int      catDetail;                   // 角色選擇：目前開啟詳細面板的貓索引（-1=關閉）
    float    catScroll;                   // 角色選擇：卡片陣列的捲動偏移（<=0，滑鼠滾輪調整）
    int      nakedCat;                    // 裸奔關：戰前選擇的貓索引（-1=未選）

    // --- 特殊波次／事件（B）---
    float eventTimer;        // 距離下次事件的計時器
    float eventInterval;     // 下次事件間隔（秒，含隨機）
    int   activeEvent;       // 目前觸發的事件種類（-1=無）
    float eventBannerTime;   // 事件橫幅剩餘顯示時間（秒）

    // --- Meta 進度（跨場次持久化，見 save.c）---
    int  walletLevel;                   // 錢包等級（1～WALLET_MAX_LEVEL），被動收入加成；
                                        // 單場機制：每場結束重置為 1，不持久化
    int  tokens;                        // 貓罐頭（抽蛋貨幣，勝利必得）
    bool catUnlocked[NUM_PLAYER_CATS];  // 每種貓是否已解鎖（未解鎖不能出擊）
    bool diffCleared[NUM_DIFFICULTIES]; // 每種難度是否已通關（解鎖下一難度）

    // --- 貓咪等級／共用經驗池（跨場次持久化，見 save.c）---
    int  exp;                             // 共用經驗池（所有貓共用，勝利累積）
    int  catLevel[NUM_PLAYER_CATS];       // 每隻貓的獨立等級（1～CAT_MAX_LEVEL）
    int  workerLevel;                     // 工人貓等級（1～WORKER_MAX_LEVEL），永久，提升被動收入基礎速度

    // --- 本場勝利結算（供結果畫面顯示）---
    int rewardTokens;   // 本次勝利獲得的貓罐頭數
    int rewardCat;      // 本次勝利直接掉落的角色索引（-1=無）
    int rewardExp;      // 本次勝利獲得的經驗值

    // --- 抽蛋畫面 ---
    int gachaLast;      // 最近一次抽蛋結果：解鎖的貓索引；-3=還沒抽過, -1=罐頭不足, -2=全解鎖
} Game;

// ===== 函式原型 =====

// --- 物件設計（unit.c / base.c）---
void unit_init(Unit *u, UnitType type, int direction, float x, float y);
void base_init(Base *b, bool isPlayerBase);
int  unit_cost(UnitType type);   // 取得某類型的出擊費用（供 UI 顯示）
Unit unit_stats_preview(UnitType type, int level); // 取得某類型的完整數值樣本（含等級加成，供 UI 顯示）
void unit_apply_enemy_tier(Unit *u, EnemyTier tier); // 依強度分級設定敵方屬性（character 分支可細化）
void unit_apply_behavior(Unit *u, UnitBehavior beh); // 套用行為修正（補血/突進）
void unit_apply_level(Unit *u, int level);         // 依貓咪等級增加 HP／攻擊（固定數值，見 unit.c）
void unit_level_bonus(UnitType type, int *hpPer, int *atkPer); // 取得每級固定加成（供 UI 預覽）

// --- 遊戲邏輯（game.c）---
void game_init(Game *g, Difficulty diff);
void game_update(Game *g, float dt);
void game_spawnUnit(Game *g, UnitType type, int side); // side: 1=玩家, -1=敵方
void game_spawnEnemy(Game *g, EnemyTier tier);         // 依強度分級生成敵方單位
void game_spawnEnemyBehavior(Game *g, UnitType type, EnemyTier tier, UnitBehavior beh); // 指定類型/行為的敵方單位
void game_apply_loadout(Game *g);                      // 由 catPicked 建立本場 loadout
void game_trigger_event(Game *g, int eventId);         // 觸發特殊事件（B）

// --- Meta 進度（game.c）---
void game_meta_defaults(Game *g);     // 未接存檔時的 meta 預設值（全解鎖等）
bool game_difficulty_unlocked(const Game *g, Difficulty d); // 該難度是否已解鎖（通關前一個解鎖）
bool game_upgrade_wallet(Game *g);  // 戰鬥中升錢包等級；成功回傳 true（扣金錢）
int  game_wallet_next_cost(const Game *g); // 升下一級所需金額；已滿級回傳 -1
int  game_gacha(Game *g);           // 抽蛋：>=0 解鎖的貓索引；-1 罐頭不足；-2 已全部解鎖
int  game_token_reward(Difficulty d); // 該難度勝利必得的貓罐頭數
int  game_exp_reward(Difficulty d);   // 該難度勝利必得的經驗值
bool game_upgrade_cat(Game *g, int catIndex); // 花經驗幫指定貓升級；成功回傳 true
int  game_cat_upgrade_cost(const Game *g, int catIndex); // 升到下一級的花費；已滿級回傳 -1
bool game_upgrade_worker(Game *g);       // 花經驗幫工人貓升級（永久）；成功回傳 true
int  game_worker_upgrade_cost(const Game *g); // 工人貓升到下一級的花費；已滿級回傳 -1

// --- 特殊關卡（game.c / render.c）---
const char* special_stage_name(SpecialStage s);   // 特殊關卡中文名
const char* special_stage_rules(SpecialStage s);  // 特殊關卡規則描述

// --- 美術音效（render.c / audio.c）---
void game_render(const Game *g);
int  spawn_button_hit(float mx, float my, const Game *g); // 點到哪個出擊按鈕？回傳 UnitType，無則 -1
// 主選單：點到哪個大按鈕？0=選擇角色, 1=開始遊戲, 2=貓咪抽蛋, -1=無
int  menu_main_hit(float mx, float my);
// 角色選擇畫面：點到哪個貓咪卡片？回傳索引 0～NUM_PLAYER_CATS-1，無則 -1
int  menu_cat_hit(float mx, float my, float scrollY);
// 角色選擇畫面：點到哪個卡片的「升級」按鈕？回傳索引，無則 -1
int  menu_cat_upgrade_hit(float mx, float my, float scrollY);
// 角色選擇畫面：點到工人貓卡片的「升級」按鈕？回傳 0=是, -1=否
int  menu_worker_upgrade_hit(float mx, float my, float scrollY);
// 角色選擇畫面：滑鼠滾輪捲動卡片陣列（回傳 clamped 後的新捲動量）
float menu_cat_scroll(float cur, float wheel);
// 角色選擇畫面：點到「完成」按鈕？回傳 0=是, -1=否
int  menu_done_hit(float mx, float my);
// 關卡選擇畫面：點到哪個難度？回傳 Difficulty 0~4，無則 -1
int  menu_difficulty_hit(float mx, float my);
// 關卡模式選擇：點到哪個模式？0=一般關卡, 1=特殊關卡, -1=無
int  menu_stage_mode_hit(float mx, float my);
// 關卡模式選擇：點到「回主選單」？true=是
bool menu_stage_mode_back_hit(float mx, float my);
// 特殊關卡選擇：點到哪張卡片？回傳 SpecialStage 0~2，無則 -1
int  menu_special_hit(float mx, float my);
// 特殊關卡選擇：點到「回主選單」？0=是, -1=否
int  menu_special_back_hit(float mx, float my);
void audio_init(void);
void audio_update(void);     // 每幀呼叫：更新 BGM 串流
void audio_shutdown(void);   // 關閉前呼叫：釋放 BGM
void audio_play_hit(void);    // 攻擊命中
void audio_play_spawn(void);  // 玩家出擊
void audio_play_death(void);  // 單位死亡
void audio_play_denied(void); // 錢不夠／動作被拒絕
void audio_play_win(void);    // 勝利
void audio_play_lose(void);   // 失敗

#endif // GAME_H