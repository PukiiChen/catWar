// save.h - Meta 進度存檔（貓罐頭、錢包等級、已解鎖貓咪、已通關難度）
// 以純文字存到執行目錄的 save.dat；首次執行（無檔案）時使用預設值。
#ifndef SAVE_H
#define SAVE_H

#include "game.h"

// 載入存檔到 g 的 meta 欄位（walletLevel/tokens/catUnlocked/diffCleared）。
// 檔案不存在或損毀時保留 game_init 的預設值。
void save_load(Game *g);

// 把 g 的 meta 欄位寫入 save.dat（勝利結算、抽蛋、升錢包後呼叫）。
void save_save(const Game *g);

#endif // SAVE_H