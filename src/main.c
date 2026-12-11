// main.c - Cat War 進入點與主迴圈
// 流程：難度選單 → 遊戲 → 勝負（可同難度重來）。
#include "raylib.h"
#include "game.h"
#include "difficulty.h"
#include <stdlib.h>
#include <time.h>

// 選單：判斷滑鼠點到哪個難度按鈕，回傳Difficulty，無則 -1
int menu_difficulty_hit(float mx, float my);

int main(void)
{
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Cat War - 貓咪大戰爭");
    SetTargetFPS(60);
    srand((unsigned)time(NULL)); // 出怪隨機種子

    Game game;
    audio_init();

    // 先初始化一輪後停在選單（選難度時會重新初始化）
    game_init(&game, DIFF_NORMAL);
    game.state = STATE_MENU;

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();

        if (game.state == STATE_MENU)
        {
            // 選單：點擊難度按钮開始遊戲
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int d = menu_difficulty_hit(GetMouseX(), GetMouseY());
                if (d >= 0)
                    game_init(&game, (Difficulty)d);
            }
        }
        else if (game.state == STATE_PLAYING)
        {
            // 滑鼠點擊下方按鈕選擇角色
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int type = spawn_button_hit(GetMouseX(), GetMouseY());
                if (type >= 0)
                    game_spawnUnit(&game, (UnitType)type, 1);
            }
            // 鍵盤快捷鍵（保留當備用）
            if (IsKeyPressed(KEY_ONE)) game_spawnUnit(&game, UNIT_CAT_BASIC, 1);
            if (IsKeyPressed(KEY_TWO)) game_spawnUnit(&game, UNIT_CAT_TANK, 1);
            if (IsKeyPressed(KEY_THREE)) game_spawnUnit(&game, UNIT_CAT_RANGED, 1);
        }
        else // STATE_WIN / STATE_LOSE
        {
            // R：同難度重來；Esc：回選單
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