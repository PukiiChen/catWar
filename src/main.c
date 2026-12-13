// main.c - Cat War 進入點與主迴圈
// 整合：初始化 → 主迴圈（更新邏輯、繪製）→ 關閉。
#include "raylib.h"
#include "game.h"

int main(void)
{
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Cat War - 貓咪大戰爭");
    SetTargetFPS(60);

    Game game;
    game_init(&game);
    audio_init();

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();

        // --- ESC：任何狀態下皆可結束遊戲 ---
        if (IsKeyPressed(KEY_ESCAPE))
            break;

        // --- 標題畫面：按空白 / Enter / 滑鼠左鍵開始 ---
        if (game.state == STATE_TITLE)
        {
            if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER)
                || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                game.state = STATE_PLAYING;
            }
        }

        // --- 玩家輸入：出擊 ---
        if (game.state == STATE_PLAYING)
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

        // 重新開始：直接回到對戰（不再經標題），方便連續重玩
        if ((game.state == STATE_WIN || game.state == STATE_LOSE)
            && IsKeyPressed(KEY_R))
        {
            game_init(&game);
            game.state = STATE_PLAYING;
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