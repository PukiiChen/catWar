// main.c - Cat War 進入點與主迴圈
// 整合：初始化 → 主迴圈（更新邏輯、繪製）→ 關閉。
#include "raylib.h"
#include "game.h"

int main(void)
{
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Cat War - 貓咪大戰爭");
    SetTargetFPS(60);
    InitAudioDevice();   // 載入/播放音效前必須先初始化音訊裝置

    Game game;
    game_init(&game);
    audio_init();

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();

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

        // 重新開始
        if ((game.state == STATE_WIN || game.state == STATE_LOSE)
            && IsKeyPressed(KEY_R))
        {
            game_init(&game);
        }

        // --- 更新 ---
        game_update(&game, dt);
        audio_update();   // BGM 串流更新（每幀必須）

        // --- 繪製 ---
        BeginDrawing();
            game_render(&game);
        EndDrawing();
    }

    audio_shutdown();   // 釋放 BGM 串流
    CloseWindow();
    CloseAudioDevice();
    return 0;
}