// sim.c - 離線勝率模擬器（headless）
// 不依賴 raylib：只連結 game.c / unit.c / base.c / difficulty.c，
// 並提供 audio_play_hit / audio_play_deny 的空白 stub。
//
// 用途：用多種「玩家 AI 策略」對每個難度跑 N 場，統計勝率區間，
//       作為難度平衡的依據。
//
// 編譯（在 repo 根目錄）：
//   gcc -std=c99 -O2 -Isrc -o sim/sim.exe sim/sim.c src/game.c src/unit.c src/base.c src/difficulty.c -lm
// 執行：
//   sim/sim.exe [每(難度x策略)場次，預設 150]

#include "game.h"
#include "difficulty.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// ===== 音效 stub（game.c 會呼叫，但模擬不需要聲音）=====
void audio_play_hit(void)  { }
void audio_play_deny(void) { }

// ===== 模擬參數 =====
#define SIM_DT        (1.0f / 60.0f)  // 模擬步長（60 FPS，貼近實際幀率）
#define SIM_MAX_TIME  600.0f          // 最長模擬時間（秒）；超過記為 TIMEOUT
#define SIM_DECIDE_INTERVAL 0.25f     // AI 每 0.25 秒做一次出擊決策

// ===== 玩家 AI 策略 =====
// 每種策略代表一種「玩家出擊陣容 + 出擊節奏」。
// AI 邏輯：依輪替順序嘗試陣容中的貓，跳過買不起的；都買不起則退回基本貓。
// 這是「會玩但非最佳化」的玩家代理，用來估算勝率區間。

typedef struct {
    const char *name;
    UnitType loadout[5];
    int count;
} Strategy;

static const Strategy strategies[] = {
    { "均衡推進", { UNIT_CAT_TANK, UNIT_CAT_BATTLE, UNIT_CAT_RANGED, UNIT_CAT_AOE, UNIT_CAT_HEAVY }, 5 },
    { "便宜海",   { UNIT_CAT_BASIC, UNIT_CAT_RANGED, UNIT_CAT_BASIC, UNIT_CAT_BATTLE, UNIT_CAT_RANGED }, 5 },
    { "重裝強推", { UNIT_CAT_HEAVY, UNIT_CAT_WIND, UNIT_CAT_AOE, UNIT_CAT_TANK, UNIT_CAT_BATTLE }, 5 },
    { "補血持久", { UNIT_CAT_TANK, UNIT_CAT_BATTLE, UNIT_CAT_RANGED, UNIT_CAT_HEALER, UNIT_CAT_HEAVY }, 5 },
};
static const int num_strategies = (int)(sizeof(strategies) / sizeof(strategies[0]));

typedef struct {
    const Strategy *strat;
    float decideTimer;
    int   rotation;
} AIState;

// 決定 AI 這一次要出擊哪隻（回傳 -1 表示不出擊）
static UnitType ai_pick(Game *g, AIState *ai)
{
    for (int attempt = 0; attempt < ai->strat->count; attempt++)
    {
        int idx = (ai->rotation + attempt) % ai->strat->count;
        UnitType t = ai->strat->loadout[idx];
        if (g->money >= unit_cost(t))
        {
            ai->rotation = (idx + 1) % ai->strat->count;
            return t;
        }
    }
    // 陣容都買不起：出最便宜的基本貓
    if (g->money >= unit_cost(UNIT_CAT_BASIC))
        return UNIT_CAT_BASIC;
    return (UnitType)-1;
}

// AI 決策：定時出擊
static void ai_decide(Game *g, AIState *ai)
{
    ai->decideTimer -= SIM_DT;
    if (ai->decideTimer > 0.0f) return;
    ai->decideTimer = SIM_DECIDE_INTERVAL;

    UnitType t = ai_pick(g, ai);
    if (t >= 0)
        game_spawnUnit(g, t, 1);
}

// ===== 單場模擬 =====
// 回傳：0=WIN, 1=LOSE, 2=TIMEOUT；duration 寫入實際長度
static int sim_one_game(Difficulty diff, const Strategy *strat, unsigned int seed, float *duration)
{
    Game g;
    memset(&g, 0, sizeof(g));

    srand(seed);
    game_init(&g, diff);
    game_meta_defaults(&g); // 模擬器不接存檔：全解鎖、錢包 1 級

    AIState ai = { strat, 0.0f, 0 };

    float t = 0.0f;
    while (g.state == STATE_PLAYING && t < SIM_MAX_TIME)
    {
        ai_decide(&g, &ai);
        game_update(&g, SIM_DT);
        t += SIM_DT;
    }

    *duration = t;
    if (g.state == STATE_WIN)  return 0;
    if (g.state == STATE_LOSE) return 1;
    return 2; // TIMEOUT
}

// ===== 主程式 =====
int main(int argc, char **argv)
{
    int games = 150;
    if (argc > 1) games = atoi(argv[1]);
    if (games <= 0) games = 150;

    unsigned int base_seed = (unsigned int)time(NULL);

    const char *names[NUM_DIFFICULTIES] = { "簡單", "普通", "困難", "極限", "噩夢" };

    printf("Cat War 勝率模擬（每(難度x策略) %d 場）\n", games);
    printf("AI 策略：%d 種（均衡推進 / 便宜海 / 重裝強推 / 補血持久）\n\n", num_strategies);

    // 表格：列=難度，行=策略，值=勝率
    printf("%-10s", "難度\\策略");
    for (int s = 0; s < num_strategies; s++)
        printf(" %12s", strategies[s].name);
    printf("   區間\n");
    printf("--------------------------------------------------------------------\n");

    for (int d = 0; d < NUM_DIFFICULTIES; d++)
    {
        Difficulty diff = (Difficulty)d;
        printf("%-10s", names[d]);

        double minRate = 100.0, maxRate = 0.0;
        for (int s = 0; s < num_strategies; s++)
        {
            int wins = 0, losses = 0, timeouts = 0;
            for (int i = 0; i < games; i++)
            {
                float dur;
                int r = sim_one_game(diff, &strategies[s],
                                     base_seed + (unsigned int)d * 1000000u
                                              + (unsigned int)s * 100000u
                                              + (unsigned int)i, &dur);
                if (r == 0) wins++;
                else if (r == 1) losses++;
                else timeouts++;
            }
            double rate = 100.0 * wins / games;
            if (rate < minRate) minRate = rate;
            if (rate > maxRate) maxRate = rate;
            printf(" %11.1f%%", rate);
        }
        printf("   %3.0f~%3.0f%%\n", minRate, maxRate);
    }

    printf("--------------------------------------------------------------------\n");
    printf("勝率 = 各策略下「獲勝場次 / 總場次」。區間 = 該難度各策略勝率的最小~最大。\n");
    return 0;
}
