// main.c - Cat War 進入點與主迴圈
// 流程：主選單 →（角色選擇／關卡選擇）→ 遊戲 → 勝負（可同難度重來）。
#include "raylib.h"
#include "game.h"
#include "difficulty.h"
#include "save.h"
#include <stdlib.h>
#include <time.h>

// 主選單：點到哪個大按鈕？0=選擇角色, 1=開始遊戲, 2=貓咪抽蛋, -1=無
int menu_main_hit(float mx, float my);
// 角色選擇畫面：點到哪個貓咪卡片？回傳索引 0～NUM_PLAYER_CATS-1，無則 -1
int menu_cat_hit(float mx, float my, float scrollY);
// 角色選擇：滑鼠滾輪捲動卡片陣列（回傳 clamped 後的新捲動量）
float menu_cat_scroll(float cur, float wheel);
// 角色選擇畫面：點到「完成」按鈕？0=是, -1=否
int menu_done_hit(float mx, float my);
// 角色選擇：詳細面板開啟時，點到「加入／退出隊伍」按鈕？0=是, -1=否
int menu_team_hit(float mx, float my);
// 角色選擇：詳細面板開啟時，點到面板外部？1=是, 0=否
int menu_detail_close_hit(float mx, float my);
// 關卡選擇：點到哪個箭頭？0=左, 1=右, -1=無
int menu_diff_arrow_hit(float mx, float my);
// 關卡選擇：點到「開始遊戲」？0=是, -1=否
int menu_diff_start_hit(float mx, float my);
// 關卡選擇：點到「上一頁」？0=是, -1=否
int menu_diff_back_hit(float mx, float my);
// 抽蛋畫面：點到哪個按鈕？0=抽一次, 1=返回, -1=無
int menu_gacha_hit(float mx, float my);
// 戰鬥中：點到錢包升級按鈕？0=是, -1=否
int menu_wallet_hit(float mx, float my);
// 勝負畫面：點到哪個按鈕？0=重新開始, 1=回主選單, -1=無
int menu_result_hit(float mx, float my);
// 關卡模式選擇：點到哪張？0=一般, 1=特殊, -1=無
int menu_stage_mode_hit(float mx, float my);
// 特殊關卡選擇：點到哪張卡片？0~2, -1=無
int menu_special_hit(float mx, float my);
// 特殊關卡選擇：點到「回主選單」？0=是, -1=否
int menu_special_back_hit(float mx, float my);
// 裸奔關戰前選擇：點到哪隻貓？0~NUM_PLAYER_CATS-1, -1=無
int menu_naked_cat_hit(float mx, float my, float scrollY);
// 裸奔關戰前選擇：點到「開始戰鬥」？0=是, -1=否
int menu_naked_start_hit(float mx, float my);
// 裸奔關戰前選擇：點到「返回」？0=是, -1=否
int menu_naked_back_hit(float mx, float my);
// 特殊關卡選擇：點到哪張卡片？0~2, -1=無
int menu_special_hit(float mx, float my);
// 特殊關卡選擇：點到「回主選單」？0=是, -1=否
int menu_special_back_hit(float mx, float my);

int main(void)
{
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Cat War - 貓咪大戰爭");
    SetTargetFPS(60);
    srand((unsigned)time(NULL)); // 出怪隨機種子

    Game game;
    audio_init();

    // 預設出擊貓咪（基本/坦克/遠程），供角色選擇畫面顯示與套用
    for (int i = 0; i < NUM_PLAYER_CATS; i++) game.catPicked[i] = false;
    game.catPicked[UNIT_CAT_BASIC] = true;
    game.catPicked[UNIT_CAT_TANK]  = true;
    game.catPicked[UNIT_CAT_RANGED] = true;

    // 先初始化一輪後停在主選單（選關卡時會重新初始化）
    game_init(&game, DIFF_NORMAL);
    save_load(&game); // 載入 meta 進度（罐頭／錢包／解鎖／通關）；無存檔用預設值
    // 未解鎖的貓不可預設出擊
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
        if (!game.catUnlocked[i]) game.catPicked[i] = false;
    game.state = STATE_MENU;
    game.menuDiff = DIFF_NORMAL; // 關卡選擇畫面的游標初始位置

    int shotCount = 0; // F12 截圖計數

    // 測試模式：設定環境變數 CATWAR_TEST=1 時，自動走選單流程並截圖（開發驗證用）
    const char *testMode = getenv("CATWAR_TEST");
    int testStep = 0, testFrame = 0;

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();

        // F12：截圖存檔（方便測試／記錄畫面）
        if (IsKeyPressed(KEY_F12))
            TakeScreenshot(TextFormat("screenshot_%02d.png", ++shotCount));

        if (game.state == STATE_MENU)
        {
            // 主選單下 ESC＝結束遊戲（其他畫面的 ESC 保留為「返回」導覽）
            if (IsKeyPressed(KEY_ESCAPE))
                break;
            // 主選單：點「選擇角色」進角色選擇、點「開始遊戲」進關卡選擇
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int m = menu_main_hit(GetMouseX(), GetMouseY());
                if (m == 0)
                {
                    game.state = STATE_CAT_SELECT;
                    game.catDetail = -1; // 每次進入角色選擇都關閉詳細面板
                }
                else if (m == 1)
                    game.state = STATE_STAGE_MODE;
                else if (m == 2)
                    game.state = STATE_GACHA;
                else if (m == 3)
                    game.state = STATE_UPGRADE;
            }
        }
        else if (game.state == STATE_CAT_SELECT)
        {
            // 角色選擇：點卡片開啟詳細面板；面板內「加入／退出隊伍」切換選取
            // （最多 NUM_SPAWN_BUTTONS 隻）；按「完成」或 Esc 回主選單
            if (IsKeyPressed(KEY_ESCAPE))
            {
                if (game.catDetail >= 0) game.catDetail = -1; // 先關閉詳細面板
                else game.state = STATE_MENU;
            }
            float wheel = GetMouseWheelMove();
            if (wheel != 0)
                game.catScroll = menu_cat_scroll(game.catScroll, wheel);

            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int mx = GetMouseX(), my = GetMouseY();
                if (game.catDetail >= 0)
                {
                    // 面板開啟中：先檢查「加入／退出隊伍」按鈕，再檢查面板外點擊
                    int c = game.catDetail;
                    if (menu_team_hit(mx, my) >= 0 && game.catUnlocked[c])
                    {
                        if (game.catPicked[c])
                        {
                            game.catPicked[c] = false;
                        }
                        else
                        {
                            int picked = 0;
                            for (int i = 0; i < NUM_PLAYER_CATS; i++)
                                if (game.catPicked[i]) picked++;
                            if (picked < NUM_SPAWN_BUTTONS)
                                game.catPicked[c] = true;
                        }
                    }
                    else if (menu_detail_close_hit(mx, my))
                    {
                        game.catDetail = -1; // 點面板外部＝關閉
                    }
                }
                else
                {
                    int c = menu_cat_hit(mx, my, game.catScroll);
                    if (c >= 0)
                    {
                        game.catDetail = c; // 開啟詳細面板（未解鎖的貓也可查看）
                    }
                    else if (menu_done_hit(mx, my) >= 0)
                    {
                        game.state = STATE_MENU;
                    }
                }
            }
        }
        else if (game.state == STATE_DIFFICULTY)
        {
            // 關卡選擇：左右鍵／箭頭按鈕切換難度；「開始遊戲」開打；「回主選單」回主選單
            if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A))
                game.menuDiff = (Difficulty)((game.menuDiff + NUM_DIFFICULTIES - 1) % NUM_DIFFICULTIES);
            if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D))
                game.menuDiff = (Difficulty)((game.menuDiff + 1) % NUM_DIFFICULTIES);
            if (IsKeyPressed(KEY_ESCAPE))
                game.state = STATE_MENU;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int a = menu_diff_arrow_hit(GetMouseX(), GetMouseY());
                if (a == 0)
                    game.menuDiff = (Difficulty)((game.menuDiff + NUM_DIFFICULTIES - 1) % NUM_DIFFICULTIES);
                else if (a == 1)
                    game.menuDiff = (Difficulty)((game.menuDiff + 1) % NUM_DIFFICULTIES);
                else if (menu_diff_start_hit(GetMouseX(), GetMouseY()) >= 0 &&
                         game_difficulty_unlocked(&game, game.menuDiff))
                    game_init(&game, game.menuDiff); // game_init 會套用 loadout
                else if (menu_diff_back_hit(GetMouseX(), GetMouseY()) >= 0)
                    game.state = STATE_MENU;
            }
        }
        else if (game.state == STATE_STAGE_MODE)
        {
            // 關卡模式選擇：一般關卡→難度選擇、特殊關卡→特殊關卡選擇
            if (IsKeyPressed(KEY_ESCAPE))
                game.state = STATE_MENU;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int m = menu_stage_mode_hit(GetMouseX(), GetMouseY());
                if (m == 0)
                    game.state = STATE_DIFFICULTY;
                else if (m == 1)
                    game.state = STATE_SPECIAL;
            }
        }
        else if (game.state == STATE_SPECIAL)
        {
            // 特殊關卡選擇：點卡片開始（以普通難度為基礎）；回主選單
            if (IsKeyPressed(KEY_ESCAPE))
                game.state = STATE_MENU;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int s = menu_special_hit(GetMouseX(), GetMouseY());
                if (s >= 0)
                {
                    game_init(&game, DIFF_NORMAL);
                    game.specialStage = (SpecialStage)s;

                    // 裸奔關：需要戰前選擇 1 隻貓
                    if (game.specialStage == SPECIAL_NAKED)
                    {
                        game.nakedCat = -1;  // 重置選擇
                        game.state = STATE_NAKED_SELECT;
                    }
                    else
                    {
                        game_apply_loadout(&game);
                        game.state = STATE_PLAYING;
                    }
                }
                else if (menu_special_back_hit(GetMouseX(), GetMouseY()) >= 0)
                    game.state = STATE_MENU;
            }
        }
        else if (game.state == STATE_NAKED_SELECT)
        {
            // 裸奔關戰前選擇：只能選 1 隻貓；返回或開始戰鬥
            if (IsKeyPressed(KEY_ESCAPE))
                game.state = STATE_SPECIAL;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int c = menu_naked_cat_hit(GetMouseX(), GetMouseY(), game.catScroll);
                if (c >= 0 && game.catUnlocked[c])
                    game.nakedCat = c;  // 選擇貓咪
                else if (menu_naked_start_hit(GetMouseX(), GetMouseY()) >= 0 && game.nakedCat >= 0)
                {
                    // 開始戰鬥：套用選中的貓到 loadout
                    game.loadoutCount = 1;
                    game.loadout[0] = (UnitType)game.nakedCat;
                    game.state = STATE_PLAYING;
                }
                else if (menu_naked_back_hit(GetMouseX(), GetMouseY()) >= 0)
                    game.state = STATE_SPECIAL;
            }
            // 滑鼠滾輪捲動
            float wheel = GetMouseWheelMove();
            if (wheel != 0.0f)
                game.catScroll = menu_cat_scroll(game.catScroll, wheel);
        }
        else if (game.state == STATE_GACHA)
        {
            // 抽蛋畫面：點「抽一次」花罐頭抽貓；「返回」或 Esc 回主選單
            if (IsKeyPressed(KEY_ESCAPE))
                game.state = STATE_MENU;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int b = menu_gacha_hit(GetMouseX(), GetMouseY());
                if (b == 0)
                {
                    int idx = game_gacha(&game);
                    if (idx >= 0) save_save(&game); // 有解鎖才需存檔
                }
                else if (b == 1)
                    game.state = STATE_MENU;
            }
        }
        else if (game.state == STATE_UPGRADE)
        {
            // 升級畫面：點卡片花共用經驗升級；E／Esc 回主選單
            if (IsKeyPressed(KEY_E) || IsKeyPressed(KEY_ESCAPE))
                game.state = STATE_MENU;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int c = menu_upgrade_hit(GetMouseX(), GetMouseY());
                if (c >= 0 && game_upgrade_cat(&game, c))
                    save_save(&game); // 升級成功才需存檔
            }
        }
        else if (game.state == STATE_PLAYING)
        {
            // 滑鼠點擊下方按鈕選擇角色（依本場 loadout）
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int type = spawn_button_hit(GetMouseX(), GetMouseY(), &game);
                if (type >= 0)
                    game_spawnUnit(&game, (UnitType)type, 1);
                else if (menu_wallet_hit(GetMouseX(), GetMouseY()) >= 0)
                    game_upgrade_wallet(&game); // 錢包升級不存檔（每場重置）
            }
            // 鍵盤快捷鍵 [1][2][3]：對應目前 loadout 的前三隻
            if (IsKeyPressed(KEY_ONE)   && game.loadoutCount > 0) game_spawnUnit(&game, game.loadout[0], 1);
            if (IsKeyPressed(KEY_TWO)   && game.loadoutCount > 1) game_spawnUnit(&game, game.loadout[1], 1);
            if (IsKeyPressed(KEY_THREE) && game.loadoutCount > 2) game_spawnUnit(&game, game.loadout[2], 1);
        }
        else // STATE_WIN / STATE_LOSE
        {
            // R：同難度重來；Esc：回主選單；畫面按鈕與之等效
            // 特殊關卡重來時保留 specialStage
            SpecialStage savedSpecial = game.specialStage;
            if (IsKeyPressed(KEY_R))
            {
                game_init(&game, game.difficulty);
                game.specialStage = savedSpecial;
                game_apply_loadout(&game);
            }
            if (IsKeyPressed(KEY_ESCAPE))
            {
                game_init(&game, game.difficulty);
                game.state = STATE_MENU;
            }
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int b = menu_result_hit(GetMouseX(), GetMouseY());
                if (b == 0)
                {
                    game_init(&game, game.difficulty);
                    game.specialStage = savedSpecial;
                    game_apply_loadout(&game);
                }
                else if (b == 1)
                {
                    game_init(&game, game.difficulty);
                    game.state = STATE_MENU;
                }
            }
        }

        // --- 更新 ---
        GameState prevState = game.state;
        game_update(&game, dt);
        // 剛進入勝利畫面：結算獎勵（罐頭／掉落／通關）寫入存檔
        if (game.state == STATE_WIN && prevState != STATE_WIN)
            save_save(&game);

        // --- 繪製 ---
        BeginDrawing();
            game_render(&game);
        EndDrawing();

        // --- 測試模式：自動換頁＋截圖（在繪製後執行，確保截到當頁畫面）---
        if (testMode && testMode[0] == '1')
        {
            int hold = (testStep == 8) ? 2400 : 30; // 步驟 8 等 40 秒讓威脅值上升、出現多層級敵人
            testFrame++;
            if (testFrame >= hold)
            {
                testFrame = 0;
                switch (testStep)
                {
                    case 0: // 主選單 → 關卡模式選擇
                        game.state = STATE_STAGE_MODE;
                        testStep = 1;
                        break;
                    case 1: // 截圖：關卡模式選擇 → 特殊關卡選擇
                        TakeScreenshot("test_0_stagemode.png");
                        game.state = STATE_SPECIAL;
                        testStep = 2;
                        break;
                    case 2: // 截圖：特殊關卡選擇 → 一般關卡（難度）選擇
                        TakeScreenshot("test_1_special.png");
                        game.state = STATE_DIFFICULTY;
                        testStep = 3;
                        break;
                    case 3: // 截圖：關卡選擇（難度 1）→ 切到難度 2
                        TakeScreenshot("test_2_difficulty.png");
                        game.menuDiff = (Difficulty)((game.menuDiff + 1) % NUM_DIFFICULTIES);
                        testStep = 4;
                        break;
                    case 4: // 截圖：難度 2 → 切到難度 3
                        TakeScreenshot("test_3_difficulty.png");
                        game.menuDiff = (Difficulty)((game.menuDiff + 1) % NUM_DIFFICULTIES);
                        testStep = 5;
                        break;
                    case 5: // 截圖：難度 3 → 上一頁回角色選擇
                        TakeScreenshot("test_4_difficulty.png");
                        game.state = STATE_CAT_SELECT;
                        testStep = 6;
                        break;
                    case 6: // 截圖：角色選擇 → 強制進入勝負畫面驗證按鈕
                        TakeScreenshot("test_5_catselect.png");
                        game.state = STATE_WIN;
                        testStep = 7;
                        break;
                    case 7: // 截圖：勝利畫面（含按鈕）→ 開噩夢實戰驗證敵方外觀
                        TakeScreenshot("test_6_win.png");
                        game_init(&game, DIFF_NIGHTMARE);
                        testStep = 8;
                        break;
                    case 8: // 截圖：實戰畫面（多層級敵人）→ 回主選單
                        TakeScreenshot("test_7_gameplay.png");
                        game.state = STATE_MENU;
                        testStep = 9;
                        break;
                    case 9: // 截圖：主選單（四顆按鈕）→ 給罐頭、進抽蛋畫面
                        TakeScreenshot("test_8_menu.png");
                        game.tokens = 30;   // 驗證抽蛋結果（貓臉）需要罐頭
                        game.state = STATE_GACHA;
                        testStep = 10;
                        break;
                    case 10: // 抽一次（下一幀顯示結果）→ 截圖抽蛋結果
                        game_gacha(&game);
                        testStep = 11;
                        break;
                    case 11: // 截圖：抽蛋結果（貓臉＋解鎖文字）→ 給經驗、進升級畫面
                        TakeScreenshot("test_9_gacha.png");
                        game.exp = 100; // 驗證升級畫面的費用／預覽顯示
                        game.state = STATE_UPGRADE;
                        testStep = 12;
                        break;
                    case 12: // 截圖：升級畫面 → 結束
                        TakeScreenshot("test_10_upgrade.png");
                        CloseWindow();
                        return 0;
                    default: break;
                }
            }
        }
    }

    CloseWindow();
    return 0;
}