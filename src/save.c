// save.c - Meta 進度存檔實作（純文字 save.dat）
// 格式（每行）：
//   CATWAR_SAVE v1
//   <tokens> <walletLevel>
//   <catUnlocked 0/1 × NUM_PLAYER_CATS>
//   <diffCleared 0/1 × NUM_DIFFICULTIES>
//   <exp>                       （共用經驗池）
//   <catLevel × NUM_PLAYER_CATS>（每隻貓等級，1～CAT_MAX_LEVEL）
//   <workerLevel>               （工人貓等級，1～WORKER_MAX_LEVEL）
// 舊存檔（沒有經驗／等級／工人貓欄位）仍可讀取：等級預設 1、經驗預設 0。
#include "save.h"
#include <stdio.h>
#include <string.h>

#define SAVE_FILE "save.dat"

// 預設值：罐頭 0、錢包 1 級；基本/坦克/遠程三隻貓預設解鎖；難度全未通關；
// 經驗 0、所有貓 1 級。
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
    g->exp = 0;
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
        g->catLevel[i] = 1;
    g->workerLevel = 1;
}

void save_load(Game *g)
{
    save_defaults(g);

    FILE *f = fopen(SAVE_FILE, "r");
    if (!f) return; // 首次執行：用預設值

    char header[32] = { 0 };
    char version[16] = { 0 };
    int tokens = 0, wallet = 0;
    int cats[NUM_PLAYER_CATS];
    int diffs[NUM_DIFFICULTIES];

    // 檔頭有兩個 token："CATWAR_SAVE" 與版本號 "v1"（都要讀掉）
    if (fscanf(f, "%31s", header) != 1 || strcmp(header, "CATWAR_SAVE") != 0 ||
        fscanf(f, "%15s", version) != 1)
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

    // 經驗／等級是後加的欄位：舊存檔讀不到就維持預設值（向後相容）
    int exp = 0;
    int levels[NUM_PLAYER_CATS];
    bool hasExp = (fscanf(f, "%d", &exp) == 1);
    if (hasExp)
    {
        for (int i = 0; i < NUM_PLAYER_CATS && ok; i++)
            ok = (fscanf(f, "%d", &levels[i]) == 1);
    }

    // 工人貓等級也是後加的欄位：舊存檔讀不到就維持預設 1 級
    int workerLv = 1;
    bool hasWorker = (fscanf(f, "%d", &workerLv) == 1);

    fclose(f);
    if (!ok) return; // 前三段讀取不完整：用預設值

    g->tokens = (tokens > 0) ? tokens : 0;
    g->walletLevel = 1; // 錢包等級不持久化，每場比賽重置
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
        g->catUnlocked[i] = cats[i] != 0;
    for (int i = 0; i < NUM_DIFFICULTIES; i++)
        g->diffCleared[i] = diffs[i] != 0;
    if (hasExp)
    {
        g->exp = (exp > 0) ? exp : 0;
        for (int i = 0; i < NUM_PLAYER_CATS; i++)
        {
            int lv = levels[i];
            if (lv < 1) lv = 1;
            if (lv > CAT_MAX_LEVEL) lv = CAT_MAX_LEVEL;
            g->catLevel[i] = lv;
        }
    }
    if (hasWorker)
    {
        int wl = workerLv;
        if (wl < 1) wl = 1;
        if (wl > WORKER_MAX_LEVEL) wl = WORKER_MAX_LEVEL;
        g->workerLevel = wl;
    }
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
    fprintf(f, "%d\n", g->exp);
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
        fprintf(f, "%d ", g->catLevel[i]);
    fprintf(f, "\n");
    fprintf(f, "%d\n", g->workerLevel);
    fclose(f);
}