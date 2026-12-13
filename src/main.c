// main.c - Cat War 進入點與主迴圈
// 流程：主選單 →（角色選擇／關卡選擇）→ 遊戲 → 勝負（可同難度重來）。
#include "raylib.h"
#include "game.h"
#include "difficulty.h"
#include <stdlib.h>
#include <time.h>

// 主選單：點到哪個大按鈕？0=選擇角色, 1=開始遊戲, -1=無
int menu_main_hit(float mx, float my);
// 角色選擇畫面：點到哪個貓咪卡片？回傳索引 0~3，無則 -1
int menu_cat_hit(float mx, float my);
// 角色選擇畫面：點到「完成」按鈕？0=是, -1=否
int menu_done_hit(float mx, float my);
// 關卡選擇：點到哪個難度？回傳 Difficulty，無則 -1
int menu_difficulty_hit(float mx, float my);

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
    game.state = STATE_MENU;

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();

        if (game.state == STATE_MENU)
        {
            // 主選單：點「選擇角色」進角色選擇、點「開始遊戲」進關卡選擇
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int m = menu_main_hit(GetMouseX(), GetMouseY());
                if (m == 0)
                    game.state = STATE_CAT_SELECT;
                else if (m == 1)
                    game.state = STATE_DIFFICULTY;
            }
        }
        else if (game.state == STATE_CAT_SELECT)
        {
            // 角色選擇：點卡片切換選取（最多 3 隻）；按「完成」或 Esc 回主選單
            if (IsKeyPressed(KEY_ESCAPE))
                game.state = STATE_MENU;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int c = menu_cat_hit(GetMouseX(), GetMouseY());
                if (c >= 0)
                {
                    // 切換選取；已達上場上限（NUM_SPAWN_BUTTONS）且目前未選則忽略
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
                else if (menu_done_hit(GetMouseX(), GetMouseY()) >= 0)
                {
                    game.state = STATE_MENU;
                }
            }
        }
        else if (game.state == STATE_DIFFICULTY)
        {
            // 關卡選擇：點難度開始遊戲（game_init 會套用 loadout）；Esc 回主選單
            if (IsKeyPressed(KEY_ESCAPE))
                game.state = STATE_MENU;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int d = menu_difficulty_hit(GetMouseX(), GetMouseY());
                if (d >= 0)
                    game_init(&game, (Difficulty)d);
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
            }
            // 鍵盤快捷鍵 [1][2][3]：對應目前 loadout 的前三隻
            if (IsKeyPressed(KEY_ONE)   && game.loadoutCount > 0) game_spawnUnit(&game, game.loadout[0], 1);
            if (IsKeyPressed(KEY_TWO)   && game.loadoutCount > 1) game_spawnUnit(&game, game.loadout[1], 1);
            if (IsKeyPressed(KEY_THREE) && game.loadoutCount > 2) game_spawnUnit(&game, game.loadout[2], 1);
        }
        else // STATE_WIN / STATE_LOSE
        {
            // R：同難度重來；Esc：回主選單
            if (IsKeyPressed(KEY_R))
                game_init(&game, game.difficulty);
            if (IsKeyPressed(KEY_ESCAPE))
            {
                game_init(&game, game.difficulty);
                game.state = STATE_MENU;
            }
        }

        // --- 更新 ---
        game_update(&game, dt);

        // --- 繪製 ---
        BeginDrawing();
            game_render(&game);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}