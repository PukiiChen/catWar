// save.c - Meta 進度存檔實作（純文字 save.dat）
// 格式（每行）：
//   CATWAR_SAVE v1
//   <tokens> <walletLevel>
//   <catUnlocked 0/1 × NUM_PLAYER_CATS>
//   <diffCleared 0/1 × NUM_DIFFICULTIES>
#include "save.h"
#include <stdio.h>
#include <string.h>

#define SAVE_FILE "save.dat"

// 預設值：罐頭 0、錢包 1 級；基本/坦克/遠程三隻貓預設解鎖；難度全未通關。
static void save_defaults(Game *g)
{
    g->tokens = 0;
    g->walletLevel = 1;
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
        g->catUnlocked[i] = false;
    g->catUnlocked[UNIT_CAT_BASIC]  = true;
    g->catUnlocked[UNIT_CAT_TANK]   = true;
    g->catUnlocked[UNIT_CAT_RANGED] = true;
    for (int i = 0; i < NUM_DIFFICULTIES; i++)
        g->diffCleared[i] = false;
}

void save_load(Game *g)
{
    save_defaults(g);

    FILE *f = fopen(SAVE_FILE, "r");
    if (!f) return; // 首次執行：用預設值

    char header[32] = { 0 };
    int tokens = 0, wallet = 0;
    int cats[NUM_PLAYER_CATS];
    int diffs[NUM_DIFFICULTIES];

    if (fscanf(f, "%31s", header) != 1 || strcmp(header, "CATWAR_SAVE") != 0)
    {
        fclose(f);
        return; // 格式不符：用預設值
    }
    if (fscanf(f, "%d %d", &tokens, &wallet) != 2)
    {
        fclose(f);
        return;
    }
    int ok = 1;
    for (int i = 0; i < NUM_PLAYER_CATS && ok; i++)
        ok = (fscanf(f, "%d", &cats[i]) == 1);
    for (int i = 0; i < NUM_DIFFICULTIES && ok; i++)
        ok = (fscanf(f, "%d", &diffs[i]) == 1);
    fclose(f);
    if (!ok) return; // 讀取不完整：用預設值

    g->tokens = (tokens > 0) ? tokens : 0;
    g->walletLevel = (wallet >= 1 && wallet <= WALLET_MAX_LEVEL) ? wallet : 1;
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
        g->catUnlocked[i] = cats[i] != 0;
    for (int i = 0; i < NUM_DIFFICULTIES; i++)
        g->diffCleared[i] = diffs[i] != 0;
}

void save_save(const Game *g)
{
    FILE *f = fopen(SAVE_FILE, "w");
    if (!f) return;

    fprintf(f, "CATWAR_SAVE v1\n");
    fprintf(f, "%d %d\n", g->tokens, g->walletLevel);
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
        fprintf(f, "%d ", g->catUnlocked[i] ? 1 : 0);
    fprintf(f, "\n");
    for (int i = 0; i < NUM_DIFFICULTIES; i++)
        fprintf(f, "%d ", g->diffCleared[i] ? 1 : 0);
    fprintf(f, "\n");
    fclose(f);
}