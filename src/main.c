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
    game_goto_level_select(&game);  // 啟動時先顯示關卡選擇畫面
    audio_init();

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();

        // --- 關卡選擇畫面：點按鈕開始對應關卡 ---
        if (game.state == STATE_LEVEL_SELECT)
        {
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int lv = level_button_hit(GetMouseX(), GetMouseY());
                if (lv >= 0)
                    game_init_level(&game, lv);
            }
        }
        // --- 遊戲中：出擊 ---
        else if (game.state == STATE_PLAYING)
        {
            // 滑鼠點擊下方按鈕選擇角色
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int type = spawn_button_hit(GetMouseX(), GetMouseY());
                if (type >= 0)
                    game_spawnUnit(&game, (UnitType)type, 1);
                else if (worker_button_hit(GetMouseX(), GetMouseY()) >= 0)
                    game_upgrade_worker(&game); // 左下角：升級工作貓
            }
            // 鍵盤快捷鍵（1～5＝上列、6～0＝下列）
            if (IsKeyPressed(KEY_ONE))   game_spawnUnit(&game, UNIT_CAT_BASIC, 1);
            if (IsKeyPressed(KEY_TWO))   game_spawnUnit(&game, UNIT_CAT_TANK, 1);
            if (IsKeyPressed(KEY_THREE)) game_spawnUnit(&game, UNIT_CAT_RANGED, 1);
            if (IsKeyPressed(KEY_FOUR))  game_spawnUnit(&game, UNIT_CAT_Battle, 1);
            if (IsKeyPressed(KEY_FIVE))  game_spawnUnit(&game, UNIT_CAT_SLOW, 1);
            if (IsKeyPressed(KEY_SIX))   game_spawnUnit(&game, UNIT_CAT_FREEZE, 1);
            if (IsKeyPressed(KEY_SEVEN)) game_spawnUnit(&game, UNIT_CAT_KNOCK, 1);
            if (IsKeyPressed(KEY_EIGHT)) game_spawnUnit(&game, UNIT_CAT_HEAVY, 1);
            if (IsKeyPressed(KEY_NINE))  game_spawnUnit(&game, UNIT_CAT_AOE, 1);
            if (IsKeyPressed(KEY_ZERO))  game_spawnUnit(&game, UNIT_CAT_WIND, 1);
            if (IsKeyPressed(KEY_U)) game_upgrade_worker(&game);
        }

        // 勝負畫面：R 重玩本關、ESC 回關卡選擇
        if (game.state == STATE_WIN || game.state == STATE_LOSE)
        {
            if (IsKeyPressed(KEY_R))
                game_init_level(&game, game.level);
            if (IsKeyPressed(KEY_E))
                game_goto_level_select(&game);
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