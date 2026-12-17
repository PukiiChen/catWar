// main.c - Cat War 進入點與主迴圈
// 流程：主選單 →（角色選擇／關卡選擇）→ 遊戲 → 勝負（可同難度重來）。
#include "raylib.h"
#include "game.h"
#include "difficulty.h"
#include "save.h"
#include <stdio.h>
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

// 裸奔關戰前選擇的滑鼠左鍵點擊處理（獨立成函式，測試模式可直接呼叫驗證）
static void naked_select_click(Game *game, float mx, float my)
{
    // 先檢查開始／返回按鈕，避免被後方的貓咪卡片攔截點擊
    if (menu_naked_start_hit(mx, my) >= 0 && game->nakedCat >= 0)
    {
        // 開始戰鬥：套用選中的貓到 loadout
        game->loadoutCount = 1;
        game->loadout[0] = (UnitType)game->nakedCat;
        game->state = STATE_PLAYING;
    }
    else if (menu_naked_back_hit(mx, my) >= 0)
    {
        game->state = STATE_SPECIAL;
    }
    else
    {
        int c = menu_naked_cat_hit(mx, my, game->catScroll);
        if (c >= 0 && game->catUnlocked[c])
            game->nakedCat = c;  // 選擇貓咪
    }
}

int main(void)
{
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Cat War - 貓咪大戰爭");
    SetTargetFPS(60);
    InitAudioDevice();   // 載入/播放音效前必須先初始化音訊裝置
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
            // 主選單下 ESC＝結束遊戲（其他畫面的返回一律用畫面上的按鈕）
            if (IsKeyPressed(KEY_ESCAPE))
                break;
            // 主選單：點「選擇角色」進角色選擇、點「開始遊戲」進關卡模式選擇、
            // 點「貓咪抽蛋」進抽蛋畫面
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
            }
        }
        else if (game.state == STATE_CAT_SELECT)
        {
            // 角色選擇：點卡片開啟詳細面板；面板內「加入／退出隊伍」切換選取
            // （最多 NUM_SPAWN_BUTTONS 隻）；點「完成」回主選單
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
                    // 先檢查卡片底部的「升級」按鈕（升級已合併到角色選擇畫面）
                    int u = menu_cat_upgrade_hit(mx, my, game.catScroll);
                    if (u >= 0 && game.catUnlocked[u])
                    {
                        if (game_upgrade_cat(&game, u))
                            save_save(&game); // 升級成功才需存檔
                        else
                            audio_play_denied(); // 經驗不足或已滿級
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
        }
        else if (game.state == STATE_DIFFICULTY)
        {
            // 關卡選擇：左右鍵／箭頭按鈕切換難度；「開始遊戲」開打；「回主選單」回主選單
            if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A))
                game.menuDiff = (Difficulty)((game.menuDiff + NUM_DIFFICULTIES - 1) % NUM_DIFFICULTIES);
            if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D))
                game.menuDiff = (Difficulty)((game.menuDiff + 1) % NUM_DIFFICULTIES);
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
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int m = menu_stage_mode_hit(GetMouseX(), GetMouseY());
                if (m == 0)
                    game.state = STATE_DIFFICULTY;
                else if (m == 1)
                    game.state = STATE_SPECIAL;
                else if (menu_stage_mode_back_hit(GetMouseX(), GetMouseY()))
                    game.state = STATE_MENU;
            }
        }
        else if (game.state == STATE_SPECIAL)
        {
            // 特殊關卡選擇：點卡片開始（以普通難度為基礎）；回主選單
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
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                naked_select_click(&game, GetMouseX(), GetMouseY());
            // 滑鼠滾輪捲動
            float wheel = GetMouseWheelMove();
            if (wheel != 0.0f)
                game.catScroll = menu_cat_scroll(game.catScroll, wheel);
        }
        else if (game.state == STATE_GACHA)
        {
            // 抽蛋畫面：點「抽一次」花罐頭抽貓；「返回」回主選單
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
            // 畫面按鈕：重新開始／回主選單（特殊關卡重來時保留 specialStage）
            SpecialStage savedSpecial = game.specialStage;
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

        audio_update();   // BGM 串流更新（每幀必須）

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
                    case 9: // 截圖：主選單（三顆按鈕）→ 給罐頭、進抽蛋畫面
                        TakeScreenshot("test_8_menu.png");
                        game.tokens = 30;   // 驗證抽蛋結果（貓臉）需要罐頭
                        game.state = STATE_GACHA;
                        testStep = 10;
                        break;
                    case 10: // 抽一次（下一幀顯示結果）→ 截圖抽蛋結果
                        game_gacha(&game);
                        testStep = 11;
                        break;
                    case 11: // 截圖：抽蛋結果（貓臉＋解鎖文字）→ 給經驗、進角色選擇驗證合併後的升級按鈕
                        TakeScreenshot("test_9_gacha.png");
                        game.exp = 100; // 驗證升級按鈕的費用顯示
                        game.state = STATE_CAT_SELECT;
                        testStep = 12;
                        break;
                    case 12: // 截圖：角色選擇（含升級按鈕）→ 進裸奔選擇畫面
                        TakeScreenshot("test_10_catselect.png");
                        game_init(&game, DIFF_NORMAL); // 模擬正式流程：點特殊關卡卡片會先初始化
                        game.specialStage = SPECIAL_NAKED;
                        game.state = STATE_NAKED_SELECT;
                        game.nakedCat = -1;  // 重置選擇（與正式進入一致）
                        testStep = 13;
                        break;
                    case 13: // 截圖：裸奔選擇畫面 → 驗證點擊邏輯
                        TakeScreenshot("test_11_naked.png");
                        // 驗證 1：未選貓時點開始按鈕（中心 640,648）不應開始戰鬥
                        naked_select_click(&game, 640.0f, 648.0f);
                        if (game.state == STATE_PLAYING)
                            printf("TEST FAIL: 未選貓就進入戰鬥\n");
                        // 驗證 2：點卡片（基本貓中心 316,212）應選中
                        naked_select_click(&game, 316.0f, 212.0f);
                        if (game.nakedCat != 0)
                            printf("TEST FAIL: 點卡片未選中基本貓 (nakedCat=%d)\n", game.nakedCat);
                        // 驗證 3：選貓後點開始按鈕應進入戰鬥
                        naked_select_click(&game, 640.0f, 648.0f);
                        if (game.state == STATE_PLAYING)
                            printf("TEST PASS: 裸奔關開始按鈕可正常進入戰鬥\n");
                        else
                            printf("TEST FAIL: 開始按鈕無效 (state=%d)\n", game.state);
                        testStep = 14;
                        break;
                    case 14: // 截圖：裸奔關開戰畫面 → 結束
                        TakeScreenshot("test_12_naked_play.png");
                        CloseWindow();
                        return 0;
                    default: break;
                }
            }
        }
    }

    audio_shutdown();   // 釋放 BGM 串流
    CloseWindow();
    CloseAudioDevice();
    return 0;
}