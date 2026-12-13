// main.c - Cat War 進入點與主迴圈
// 整合：初始化 → 主迴圈（更新邏輯、繪製）→ 關閉。
#include "raylib.h"
#include "game.h"
#include <math.h>   // fabsf：編隊畫面判斷滑鼠拖曳距離

int main(void)
{
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Cat War - 貓咪大戰爭");
    SetTargetFPS(60);

    Game game;
    game_init(&game);
    game_goto_level_select(&game);  // 啟動時先顯示關卡選擇畫面
    audio_init();

    // 編隊畫面：記錄拖曳起點（用來分辨「滑動」與「點擊」）
    bool squadDragging = false;
    float squadDragX = 0.0f, squadDragY = 0.0f;

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();

        // --- 關卡選擇畫面：點按鈕開始對應關卡、或進入編隊選擇 ---
        if (game.state == STATE_LEVEL_SELECT)
        {
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int lv = level_button_hit(GetMouseX(), GetMouseY());
                if (lv >= 0)
                    game_init_level(&game, lv);
                else if (squad_enter_button_hit(GetMouseX(), GetMouseY()) >= 0)
                    game_goto_squad(&game);
            }
        }
        // --- 編隊選擇畫面：滑動切換貓咪、點擊選格子/加入/確定 ---
        else if (game.state == STATE_SQUAD)
        {
            // 方向鍵切換瀏覽的貓咪、ESC 返回關卡選擇
            if (IsKeyPressed(KEY_LEFT))  game_squad_browse_move(&game, -1);
            if (IsKeyPressed(KEY_RIGHT)) game_squad_browse_move(&game, +1);
            if (IsKeyPressed(KEY_ESCAPE)) game_goto_level_select(&game);

            // 滑鼠：按下記錄起點，放開時判斷是「滑動」還是「點擊」
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                squadDragging = true;
                squadDragX = GetMouseX();
                squadDragY = GetMouseY();
            }
            if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && squadDragging)
            {
                squadDragging = false;
                float mx = GetMouseX(), my = GetMouseY();
                float dx = mx - squadDragX;

                // 在下半部拖曳超過門檻＝左右滑動切換貓咪（往左滑＝看下一隻）
                if (squadDragY >= SCREEN_HEIGHT / 2 && fabsf(dx) > 50.0f)
                {
                    int steps = (int)(-dx / 60.0f);
                    game_squad_browse_move(&game, steps);
                }
                else
                {
                    // 移動距離很小：視為點擊
                    int slot = squad_slot_hit(mx, my);
                    if (slot >= 0)
                        game_squad_select_slot(&game, slot);       // 上半部：選編隊位置
                    else if (squad_browse_hit(mx, my) >= 0)
                        game_squad_add(&game, game_cat_type(game.squadBrowse)); // 點擊：加入編隊
                    else if (squad_confirm_hit(mx, my) >= 0)
                        game_goto_level_select(&game);             // 確定：回關卡選擇
                    else if (squad_reset_hit(mx, my) >= 0)
                        game_squad_reset(&game);                   // 重置：10 隻全上場
                    else
                    {
                        int dir = squad_arrow_hit(mx, my);         // 左右箭頭按鈕
                        if (dir != 0) game_squad_browse_move(&game, dir);
                    }
                }
            }
        }
        // --- 遊戲中：出擊 ---
        else if (game.state == STATE_PLAYING)
        {
            // 滑鼠點擊下方按鈕選擇角色（只能出擊編隊中的貓）
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                int type = spawn_button_hit(&game, GetMouseX(), GetMouseY());
                if (type >= 0)
                    game_spawnUnit(&game, (UnitType)type, 1);
                else if (worker_button_hit(GetMouseX(), GetMouseY()) >= 0)
                    game_upgrade_worker(&game); // 左下角：升級工作貓
            }
            // 鍵盤快捷鍵（1～5＝上列、6～0＝下列；對應編隊位置）
            if (IsKeyPressed(KEY_ONE))   game_spawn_squad_slot(&game, 0);
            if (IsKeyPressed(KEY_TWO))   game_spawn_squad_slot(&game, 1);
            if (IsKeyPressed(KEY_THREE)) game_spawn_squad_slot(&game, 2);
            if (IsKeyPressed(KEY_FOUR))  game_spawn_squad_slot(&game, 3);
            if (IsKeyPressed(KEY_FIVE))  game_spawn_squad_slot(&game, 4);
            if (IsKeyPressed(KEY_SIX))   game_spawn_squad_slot(&game, 5);
            if (IsKeyPressed(KEY_SEVEN)) game_spawn_squad_slot(&game, 6);
            if (IsKeyPressed(KEY_EIGHT)) game_spawn_squad_slot(&game, 7);
            if (IsKeyPressed(KEY_NINE))  game_spawn_squad_slot(&game, 8);
            if (IsKeyPressed(KEY_ZERO))  game_spawn_squad_slot(&game, 9);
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