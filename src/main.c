// main.c - Cat War 進入點與主迴圈
// 整合：初始化 → 主迴圈（更新邏輯、繪製）→ 關閉。
// 本分支無關卡/編隊畫面：啟動直接開打，出擊按鈕為固定 10 隻。
#include "raylib.h"
#include "game.h"

int main(void)
{
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Cat War - 貓咪大戰爭");
    SetTargetFPS(60);

    Game game;
    game_init(&game);   // 啟動直接開打
    audio_init();

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();

        // --- 玩家輸入：出擊 ---
        if (game.state == STATE_PLAYING)
        {
            // 滑鼠點擊下方按鈕出擊／左下角升級工作貓
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int type = spawn_button_hit(&game, GetMouseX(), GetMouseY());
                if (type >= 0)
                    game_spawnUnit(&game, (UnitType)type, 1);
                else if (worker_button_hit(GetMouseX(), GetMouseY()) >= 0)
                    game_upgrade_worker(&game); // 左下角：升級工作貓
            }
            // 鍵盤快捷鍵（1～5＝上列、6～0＝下列；對應固定出擊表）
            if (IsKeyPressed(KEY_ONE))   game_spawnUnit(&game, game_spawn_type(0), 1);
            if (IsKeyPressed(KEY_TWO))   game_spawnUnit(&game, game_spawn_type(1), 1);
            if (IsKeyPressed(KEY_THREE)) game_spawnUnit(&game, game_spawn_type(2), 1);
            if (IsKeyPressed(KEY_FOUR))  game_spawnUnit(&game, game_spawn_type(3), 1);
            if (IsKeyPressed(KEY_FIVE))  game_spawnUnit(&game, game_spawn_type(4), 1);
            if (IsKeyPressed(KEY_SIX))   game_spawnUnit(&game, game_spawn_type(5), 1);
            if (IsKeyPressed(KEY_SEVEN)) game_spawnUnit(&game, game_spawn_type(6), 1);
            if (IsKeyPressed(KEY_EIGHT)) game_spawnUnit(&game, game_spawn_type(7), 1);
            if (IsKeyPressed(KEY_NINE))  game_spawnUnit(&game, game_spawn_type(8), 1);
            if (IsKeyPressed(KEY_ZERO))  game_spawnUnit(&game, game_spawn_type(9), 1);
            if (IsKeyPressed(KEY_U)) game_upgrade_worker(&game);
        }

        // 勝負畫面：R 重新開始
        if ((game.state == STATE_WIN || game.state == STATE_LOSE)
            && IsKeyPressed(KEY_R))
        {
            game_init(&game);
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
