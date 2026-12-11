// main.c - Cat War 進入點與主迴圈（骨架）
// 這是最小可運行版本：開啟視窗並渲染背景。
// 遊戲邏輯、物件、美術音效將分別在 feature 分支實作後合併。
#include "raylib.h"

int main(void)
{
    InitWindow(1280, 720, "Cat War - 貓咪大戰爭");
    SetTargetFPS(60);

    while (!WindowShouldClose())
    {
        // 更新（logic 分支實作）

        // 繪製（art-audio 分支實作）
        BeginDrawing();
            ClearBackground(RAYWHITE);
            DrawText("Cat War", 560, 340, 40, LIGHTGRAY);
            DrawText("skeleton", 580, 400, 20, GRAY);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}