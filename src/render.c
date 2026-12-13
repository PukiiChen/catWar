// render.c - 繪製（美術音效分支）
// 使用色塊佔位素材繪製：地面、基地、單位、血量條、UI 文字。
// 後續可替換為真正的圖片/動畫素材。
#include "raylib.h"
#include "game.h"
#include <stdio.h>

// ===== 中文字型 =====
// raylib 預設字型不支援中文，載入系統中文字型（Noto Sans TC）。
// 由於 LoadFontEx 只載入指定的 codepoints，且手動列舉容易與字串實際碼位不一致，
// 這裡改為「執行期掃描所有 UI 字串」自動收集 codepoint，確保 atlas 與文字完全吻合。
static Font uiFont = { 0 };
static bool fontLoaded = false;

// 遊戲中所有會繪製的非 ASCII 文字（含標點），供收集 codepoint。
static const char *const ui_texts[] = {
    "存活單位", "工人貓", "基本貓", "坦克貓", "遠程貓", "戰鬥貓",
    "勝利！按 R 重玩本關、ESC 回關卡選擇", "失敗... 按 R 重玩本關、E 回關卡選擇",
    "選擇關卡", "第 關", "關卡", "點選關卡開始遊戲、或先編隊",
    "工作貓升級", "收入", "敵方", "費用",
    "冰凍貓", "雷擊貓", "擊飛貓", "巨無霸貓", "砲擊貓", "風暴貓", "連擊貓",
    "編隊選擇", "上場編隊", "空位", "確定", "重置",
    "點側卡或滑動切換、點中間的貓加入編隊", "目前", "點擊加入編隊",
    "第 格",
};

// 解碼一個 UTF-8 字元，回傳 codepoint 並前進索引。
static int utf8_decode(const char *s, int *idx)
{
    const unsigned char *p = (const unsigned char *)s + *idx;
    int cp, len;
    if (p[0] < 0x80)          { cp = p[0];        len = 1; }
    else if ((p[0] & 0xE0) == 0xC0) { cp = p[0] & 0x1F;        len = 2; }
    else if ((p[0] & 0xF0) == 0xE0) { cp = p[0] & 0x0F;        len = 3; }
    else if ((p[0] & 0xF8) == 0xF0) { cp = p[0] & 0x07;        len = 4; }
    else { *idx += 1; return -1; }
    for (int i = 1; i < len; i++) cp = (cp << 6) | (p[i] & 0x3F);
    *idx += len;
    return cp;
}

// 收集字串中的非 ASCII codepoint（供 LoadFontEx 載入）
static void collect_cps(const char *s, int *cps, int *n)
{
    int idx = 0;
    while (s[idx] != '\0')
    {
        int cp = utf8_decode(s, &idx);
        if (cp > 127 && *n < 512) cps[(*n)++] = cp;
    }
}

static void init_font(void)
{
    static bool tried = false;
    if (tried) return;
    tried = true;

    // codepoint 清單：ASCII 可_print 字元 + 掃描 UI 字串得到的非 ASCII 碼。
    int cps[512];
    int n = 0;
    for (int c = 32; c <= 126; c++) cps[n++] = c;

    for (unsigned t = 0; t < sizeof(ui_texts) / sizeof(ui_texts[0]); t++)
        collect_cps(ui_texts[t], cps, &n);

    // 關卡說明文字（定義在 game.c）也要收集，否則中文字會缺字
    for (int lv = 0; lv < game_num_levels(); lv++)
        collect_cps(game_level_desc(lv), cps, &n);

    const char *paths[] = {
        "assets/font.ttf",                     // 自帶字型（優先）
        "C:/Windows/Fonts/NotoSansTC-VF.ttf",  // Noto Sans TC（繁中）
    };
    for (int i = 0; i < 2; i++)
    {
        if (!FileExists(paths[i])) continue;
        Font f = LoadFontEx(paths[i], 32, cps, n);
        if (f.texture.id != 0) { uiFont = f; fontLoaded = true; return; }
    }
    fontLoaded = false; // 找不到中文字型，退回預設（中文會顯示 ?）
}

// 以載入的字型繪製文字（自動退回預設字型）
static void draw_text(const char *text, int x, int y, int fontSize, Color color)
{
    if (fontLoaded)
        DrawTextEx(uiFont, text, (Vector2){ (float)x, (float)y }, (float)fontSize, 1.0f, color);
    else
        DrawText(text, x, y, fontSize, color);
}

// 量測文字寬度（與 draw_text 一致）
static int measure_text(const char *text, int fontSize)
{
    if (fontLoaded)
        return (int)MeasureTextEx(uiFont, text, (float)fontSize, 1.0f).x;
    return MeasureText(text, fontSize);
}

// 依單位類型取得代表色
static Color unit_color(UnitType type)
{
    switch (type)
    {
        case UNIT_CAT_BASIC:  return (Color){ 240, 200, 120, 255 }; // 淺橘
        case UNIT_CAT_TANK:   return (Color){ 180, 120,  60, 255 }; // 深橘
        case UNIT_CAT_RANGED: return (Color){ 250, 230, 180, 255 }; // 奶白
        case UNIT_CAT_Battle: return (Color){ 220,  80,  80, 255 }; // 紅色
        case UNIT_CAT_SLOW:   return (Color){ 150, 200, 255, 255 }; // 冰藍
        case UNIT_CAT_FREEZE: return (Color){ 180, 120, 255, 255 }; // 雷紫
        case UNIT_CAT_KNOCK:  return (Color){ 255, 160,  60, 255 }; // 橘紅
        case UNIT_CAT_HEAVY:  return (Color){  90, 160,  90, 255 }; // 深綠
        case UNIT_CAT_AOE:    return (Color){  60,  90, 180, 255 }; // 深藍
        case UNIT_CAT_WIND:   return (Color){ 120, 220, 200, 255 }; // 青綠
        case UNIT_CAT_DOUBLE: return (Color){ 255, 210,  80, 255 }; // 金黃
        case UNIT_ENEMY:      return (Color){ 120, 120, 140, 255 }; // 灰紫
        case UNIT_ENEMY_STRONG: return (Color){ 140,  40,  60, 255 }; // 深紅（強敵）
    }
    return GRAY;
}

// 繪製單一單位（色塊 + 血量條）
static void draw_unit(const Unit *u)
{
    if (!u->alive) return;

    int w = 30, h = 30;
    Rectangle body = { u->x - w/2, u->y - h, w, h };
    Color c = unit_color(u->type);
    DrawRectangleRec(body, c);
    DrawRectangleLines((int)body.x, (int)body.y, w, h, DARKGRAY);

    // 攻擊狀態提示（紅色邊框）
    if (u->isAttacking)
        DrawRectangleLines((int)body.x - 2, (int)body.y - 2, w + 4, h + 4, RED);

    // 特殊效果提示：緩速＝藍框、停止＝淺藍粗框
    if (u->slowTimer > 0.0f)
        DrawRectangleLines((int)body.x - 2, (int)body.y - 2, w + 4, h + 4, BLUE);
    if (u->freezeTimer > 0.0f)
        DrawRectangleLines((int)body.x - 4, (int)body.y - 4, w + 8, h + 8, SKYBLUE);

    // 擊飛中：橘色框＋地面影子（標示落點）
    if (u->knockTimer > 0.0f)
    {
        DrawRectangleLines((int)body.x - 3, (int)body.y - 3, w + 6, h + 6, ORANGE);
        DrawRectangle((int)u->x - 12, (int)GROUND_Y - 3, 24, 4,
                      (Color){ 0, 0, 0, 70 });
    }

    // 血量條
    float ratio = (float)u->hp / u->maxHp;
    if (ratio < 0.0f) ratio = 0.0f;
    int barW = w;
    int barH = 4;
    int bx = (int)body.x;
    int by = (int)body.y - 8;
    DrawRectangle(bx, by, barW, barH, DARKGRAY);
    DrawRectangle(bx, by, (int)(barW * ratio), barH, GREEN);
}

// 繪製基地（色塊 + 血量條）
static void draw_base(const Base *b)
{
    int w = 80, h = 120;
    Rectangle body = { b->x - w/2, b->y - h, w, h };
    Color c = b->isPlayerBase ? BLUE : MAROON;
    DrawRectangleRec(body, c);
    DrawRectangleLines((int)body.x, (int)body.y, w, h, BLACK);

    // 血量條
    float ratio = (float)b->hp / b->maxHp;
    if (ratio < 0.0f) ratio = 0.0f;
    int barW = w, barH = 8;
    int bx = (int)body.x, by = (int)body.y - 14;
    DrawRectangle(bx, by, barW, barH, DARKGRAY);
    DrawRectangle(bx, by, (int)(barW * ratio), barH, b->isPlayerBase ? SKYBLUE : RED);
}

// ===== 下方出擊按鈕 =====

// 單位類型 -> 中文名
static const char* unit_name(UnitType type)
{
    switch (type)
    {
        case UNIT_CAT_BASIC:  return "基本貓";
        case UNIT_CAT_TANK:   return "坦克貓";
        case UNIT_CAT_RANGED: return "遠程貓";
        case UNIT_CAT_Battle: return "戰鬥貓";
        case UNIT_CAT_SLOW:   return "冰凍貓";
        case UNIT_CAT_FREEZE: return "雷擊貓";
        case UNIT_CAT_KNOCK:  return "擊飛貓";
        case UNIT_CAT_HEAVY:  return "巨無霸貓";
        case UNIT_CAT_AOE:    return "砲擊貓";
        case UNIT_CAT_WIND:   return "風暴貓";
        case UNIT_CAT_DOUBLE: return "連擊貓";
        default: return "?";
    }
}

// 第 i 個按鈕的矩形（分兩列、每列 5 個，水平置中排列）
static Rectangle spawn_button_rect(int i)
{
    int col = i % BUTTON_COLS;   // 第幾行（0～4）
    int row = i / BUTTON_COLS;   // 第幾列（0～1）
    float totalW = BUTTON_COLS * BUTTON_W + (BUTTON_COLS - 1) * BUTTON_GAP;
    float startX = (SCREEN_WIDTH - totalW) / 2.0f;
    float x = startX + col * (BUTTON_W + BUTTON_GAP);
    float y = (float)BUTTON_Y + row * (BUTTON_H + BUTTON_ROW_GAP);
    Rectangle r = { x, y, (float)BUTTON_W, (float)BUTTON_H };
    return r;
}

// 繪製所有出擊按鈕（顯示編隊中的貓；含買得起/買不起、滑鼠懸停狀態）
static void draw_spawn_buttons(const Game *g)
{
    Vector2 mouse = GetMousePosition();
    bool playing = (g->state == STATE_PLAYING);

    for (int i = 0; i < NUM_SPAWN_BUTTONS; i++)
    {
        int squadType = g->squad[i];        // -1 = 空位
        bool hasCat = (squadType >= 0);
        int cost = hasCat ? unit_cost((UnitType)squadType) : 0;
        bool affordable = hasCat && (g->money >= cost);
        Rectangle r = spawn_button_rect(i);

        bool hover = playing && CheckCollisionPointRec(mouse, r);
        bool enabled = playing && affordable;

        // 背景（懸停時提亮）
        Color bg = (Color){ 40, 40, 60, 220 };
        if (hover && enabled) bg = (Color){ 75, 75, 105, 235 };
        DrawRectangleRec(r, bg);

        // 邊框：有貓用貓咪代表色，買不起灰色，空位暗色，懸停白色
        Color border = hasCat ? (affordable ? unit_color((UnitType)squadType) : GRAY)
                              : (Color){ 70, 70, 80, 255 };
        if (hover && enabled) border = WHITE;
        DrawRectangleLinesEx(r, 3, border);

        if (hasCat)
        {
            // 貓咪圖示（色塊，較小以配合兩列佈局）
            int iconSize = 30;
            Rectangle icon = { r.x + 8, r.y + (BUTTON_H - iconSize) / 2.0f,
                               (float)iconSize, (float)iconSize };
            Color iconColor = affordable ? unit_color((UnitType)squadType)
                                         : (Color){ 90, 90, 90, 255 };
            DrawRectangleRec(icon, iconColor);
            DrawRectangleLinesEx(icon, 2, DARKGRAY);

            // 名稱
            draw_text(unit_name((UnitType)squadType), (int)(r.x + 46), (int)(r.y + 8), 16,
                      enabled ? RAYWHITE : GRAY);

            // 費用（名稱下方；買不起顯示紅色）
            char buf[32];
            snprintf(buf, sizeof(buf), "%d", cost);
            Color costColor = affordable ? GOLD : (Color){ 220, 90, 90, 255 };
            draw_text(buf, (int)(r.x + 46), (int)(r.y + 32), 14, costColor);
        }
        else
        {
            // 空位：置中的灰色「空位」
            int tw = measure_text("空位", 16);
            draw_text("空位", (int)(r.x + (r.width - tw) / 2.0f),
                      (int)(r.y + (BUTTON_H - 16) / 2.0f), 16, GRAY);
        }
    }
}

// 公開給 main.c：判斷滑鼠點到哪個出擊按鈕，回傳編隊中對應的 UnitType，無則 -1
int spawn_button_hit(const Game *g, float mx, float my)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < NUM_SPAWN_BUTTONS; i++)
    {
        if (CheckCollisionPointRec(p, spawn_button_rect(i)))
            return g->squad[i]; // -1 = 空位（main.c 會忽略）
    }
    return -1;
}

// ===== 工作貓升級按鈕（左下角）=====

#define WORKER_BTN_W 210
#define WORKER_BTN_X 20

// 升級按鈕的矩形（靠左、高度跨兩列出擊按鈕）
static Rectangle worker_button_rect(void)
{
    Rectangle r = { (float)WORKER_BTN_X, (float)BUTTON_Y,
                    (float)WORKER_BTN_W,
                    (float)(BUTTON_H * 2 + BUTTON_ROW_GAP) };
    return r;
}

// 公開給 main.c：判斷滑鼠點到工作貓升級按鈕，回傳 1，無則 -1
int worker_button_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    return CheckCollisionPointRec(p, worker_button_rect()) ? 1 : -1;
}

// 繪製工作貓升級按鈕（顯示等級、目前收入、下次升級費用）
static void draw_worker_button(const Game *g)
{
    Rectangle r = worker_button_rect();
    bool playing = (g->state == STATE_PLAYING);
    int cost = game_worker_upgrade_cost(g);
    bool affordable = (g->money >= cost);
    bool hover = playing && CheckCollisionPointRec(GetMousePosition(), r);
    bool enabled = playing && affordable;

    // 背景與邊框（與出擊按鈕風格一致）
    Color bg = (Color){ 40, 40, 60, 220 };
    if (hover && enabled) bg = (Color){ 75, 75, 105, 235 };
    DrawRectangleRec(r, bg);
    Color border = affordable ? GOLD : GRAY;
    if (hover && enabled) border = WHITE;
    DrawRectangleLinesEx(r, 3, border);

    // 圖示：金色小方塊（代表工作貓）
    int iconSize = 40;
    Rectangle icon = { r.x + 10, r.y + 10, (float)iconSize, (float)iconSize };
    Color iconColor = affordable ? (Color){ 240, 200, 80, 255 }
                                 : (Color){ 90, 90, 90, 255 };
    DrawRectangleRec(icon, iconColor);
    DrawRectangleLinesEx(icon, 2, DARKGRAY);

    // 標題
    draw_text("工作貓升級", (int)(r.x + 58), (int)(r.y + 14), 18,
              enabled ? RAYWHITE : GRAY);

    // 等級與目前收入
    char buf[48];
    snprintf(buf, sizeof(buf), "Lv.%d 收入 %.0f/秒",
             g->workerLevel + 1, game_income_rate(g));
    draw_text(buf, (int)(r.x + 58), (int)(r.y + 46), 14, LIGHTGRAY);

    // 下次升級費用（買不起顯示紅色）
    snprintf(buf, sizeof(buf), "費用 %d", cost);
    Color costColor = affordable ? GOLD : (Color){ 220, 90, 90, 255 };
    draw_text(buf, (int)(r.x + 58), (int)(r.y + 78), 16, costColor);
}

// ===== 關卡選擇畫面 =====

#define LEVEL_BTN_W   240
#define LEVEL_BTN_H   90
#define LEVEL_BTN_GAP 50
#define LEVEL_BTN_Y   300

#define SQUAD_ENTER_W 240
#define SQUAD_ENTER_H 70
#define SQUAD_ENTER_Y 430

// 關卡選擇畫面的「編隊選擇」按鈕矩形
static Rectangle squad_enter_rect(void)
{
    Rectangle r = { (SCREEN_WIDTH - SQUAD_ENTER_W) / 2.0f, (float)SQUAD_ENTER_Y,
                    (float)SQUAD_ENTER_W, (float)SQUAD_ENTER_H };
    return r;
}

// 公開給 main.c：判斷滑鼠點到「編隊選擇」按鈕，回傳 1，無則 -1
int squad_enter_button_hit(float mx, float my)
{
    return CheckCollisionPointRec((Vector2){ mx, my }, squad_enter_rect()) ? 1 : -1;
}

// 第 i 個關卡按鈕的矩形（水平置中排列）
static Rectangle level_button_rect(int i)
{
    int n = game_num_levels();
    float totalW = n * LEVEL_BTN_W + (n - 1) * LEVEL_BTN_GAP;
    float startX = (SCREEN_WIDTH - totalW) / 2.0f;
    float x = startX + i * (LEVEL_BTN_W + LEVEL_BTN_GAP);
    Rectangle r = { x, (float)LEVEL_BTN_Y, (float)LEVEL_BTN_W, (float)LEVEL_BTN_H };
    return r;
}

// 公開給 main.c：判斷滑鼠點到哪個關卡按鈕，回傳關卡索引，無則 -1
int level_button_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < game_num_levels(); i++)
    {
        if (CheckCollisionPointRec(p, level_button_rect(i)))
            return i;
    }
    return -1;
}

// 繪製關卡選擇畫面
static void draw_level_select(void)
{
    ClearBackground((Color){ 30, 30, 50, 255 });

    // 標題
    const char *title = "選擇關卡";
    int tw = measure_text(title, 48);
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 160, 48, GOLD);

    // 關卡按鈕
    for (int i = 0; i < game_num_levels(); i++)
    {
        Rectangle r = level_button_rect(i);
        bool hover = CheckCollisionPointRec(GetMousePosition(), r);

        // 背景與邊框（懸停提亮）
        DrawRectangleRec(r, hover ? (Color){ 75, 75, 105, 255 }
                                  : (Color){ 40, 40, 60, 255 });
        DrawRectangleLinesEx(r, 3, hover ? WHITE : GOLD);

        // 關卡名稱
        char buf[32];
        snprintf(buf, sizeof(buf), "第 %d 關", i + 1);
        int bw = measure_text(buf, 28);
        draw_text(buf, (int)(r.x + (r.width - bw) / 2.0f), (int)(r.y + 14), 28, RAYWHITE);

        // 關卡說明（來自 game.c 的關卡定義）
        const char *desc = game_level_desc(i);
        int dw = measure_text(desc, 16);
        draw_text(desc, (int)(r.x + (r.width - dw) / 2.0f), (int)(r.y + 56), 16, LIGHTGRAY);
    }

    // 「編隊選擇」入口按鈕
    Rectangle sr = squad_enter_rect();
    bool sHover = CheckCollisionPointRec(GetMousePosition(), sr);
    DrawRectangleRec(sr, sHover ? (Color){ 75, 75, 105, 255 }
                                : (Color){ 40, 40, 60, 255 });
    DrawRectangleLinesEx(sr, 3, sHover ? WHITE : GOLD);
    int sw = measure_text("編隊選擇", 24);
    draw_text("編隊選擇", (int)(sr.x + (sr.width - sw) / 2.0f),
              (int)(sr.y + (sr.height - 24) / 2.0f), 24, RAYWHITE);

    // 提示文字
    const char *hint = "點選關卡開始遊戲、或先編隊";
    int hw = measure_text(hint, 20);
    draw_text(hint, (SCREEN_WIDTH - hw) / 2, 560, 20, GRAY);
}

// ===== 編隊選擇畫面 =====
// 上半部：顯示 10 個編隊位置（2 列 × 5 格），點選格子選擇要替換的位置。
// 下半部：輪播——左側卡＝前一隻、中間＝目前選到、右側卡＝後一隻；
// 點側卡／滑動／方向鍵切換，點中間的貓加入編隊。

#define SQUAD_SLOT_W   120
#define SQUAD_SLOT_H   80
#define SQUAD_SLOT_GAP 16
#define SQUAD_ROW1_Y   92
#define SQUAD_ROW2_Y   192

#define SQUAD_CARD_W   300   // 中間（目前選到）卡片
#define SQUAD_CARD_H   200
#define SQUAD_CARD_X   ((SCREEN_WIDTH - SQUAD_CARD_W) / 2)
#define SQUAD_CARD_Y   370

#define SQUAD_SIDE_W   200   // 左右兩側（前／後一隻）卡片
#define SQUAD_SIDE_H   150
#define SQUAD_SIDE_GAP 30

#define SQUAD_BTN_W    160
#define SQUAD_BTN_H    50
#define SQUAD_BTN_Y    645

// 第 i 個編隊格子的矩形（上半部，2 列 × 5 格，水平置中）
static Rectangle squad_slot_rect(int i)
{
    int col = i % 5, row = i / 5;
    float totalW = 5 * SQUAD_SLOT_W + 4 * SQUAD_SLOT_GAP;
    float startX = (SCREEN_WIDTH - totalW) / 2.0f;
    float x = startX + col * (SQUAD_SLOT_W + SQUAD_SLOT_GAP);
    float y = (row == 0) ? SQUAD_ROW1_Y : SQUAD_ROW2_Y;
    Rectangle r = { x, y, (float)SQUAD_SLOT_W, (float)SQUAD_SLOT_H };
    return r;
}

// 下半部瀏覽卡的矩形
static Rectangle squad_browse_rect(void)
{
    Rectangle r = { (float)SQUAD_CARD_X, (float)SQUAD_CARD_Y,
                    (float)SQUAD_CARD_W, (float)SQUAD_CARD_H };
    return r;
}

// 「確定」／「重置」按鈕的矩形（下方置中並排）
static Rectangle squad_confirm_rect(void)
{
    float startX = (SCREEN_WIDTH - (SQUAD_BTN_W * 2 + 40)) / 2.0f;
    Rectangle r = { startX, (float)SQUAD_BTN_Y, (float)SQUAD_BTN_W, (float)SQUAD_BTN_H };
    return r;
}
static Rectangle squad_reset_rect(void)
{
    float startX = (SCREEN_WIDTH - (SQUAD_BTN_W * 2 + 40)) / 2.0f;
    Rectangle r = { startX + SQUAD_BTN_W + 40, (float)SQUAD_BTN_Y,
                    (float)SQUAD_BTN_W, (float)SQUAD_BTN_H };
    return r;
}

// 左／右側卡矩形（前／後一隻貓；點側卡＝直接切換，與貓戰選角相同）
static Rectangle squad_side_left_rect(void)
{
    float y = (float)SQUAD_CARD_Y + (SQUAD_CARD_H - SQUAD_SIDE_H) / 2.0f;
    Rectangle r = { (float)SQUAD_CARD_X - SQUAD_SIDE_GAP - SQUAD_SIDE_W, y,
                    (float)SQUAD_SIDE_W, (float)SQUAD_SIDE_H };
    return r;
}
static Rectangle squad_side_right_rect(void)
{
    float y = (float)SQUAD_CARD_Y + (SQUAD_CARD_H - SQUAD_SIDE_H) / 2.0f;
    Rectangle r = { (float)SQUAD_CARD_X + SQUAD_CARD_W + SQUAD_SIDE_GAP, y,
                    (float)SQUAD_SIDE_W, (float)SQUAD_SIDE_H };
    return r;
}

// 公開給 main.c：編隊畫面各區域的點擊判斷
int squad_slot_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < NUM_SPAWN_BUTTONS; i++)
        if (CheckCollisionPointRec(p, squad_slot_rect(i)))
            return i;
    return -1;
}
int squad_browse_hit(float mx, float my)
{
    return CheckCollisionPointRec((Vector2){ mx, my }, squad_browse_rect()) ? 1 : -1;
}
int squad_confirm_hit(float mx, float my)
{
    return CheckCollisionPointRec((Vector2){ mx, my }, squad_confirm_rect()) ? 1 : -1;
}
int squad_reset_hit(float mx, float my)
{
    return CheckCollisionPointRec((Vector2){ mx, my }, squad_reset_rect()) ? 1 : -1;
}
int squad_arrow_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    if (CheckCollisionPointRec(p, squad_side_left_rect()))  return -1;
    if (CheckCollisionPointRec(p, squad_side_right_rect())) return +1;
    return 0;
}

// 繪製一個編隊格子（有貓：圖示＋名稱＋費用；空位：灰色「空位」）
static void draw_squad_slot(const Game *g, int i)
{
    Rectangle r = squad_slot_rect(i);
    bool hover = CheckCollisionPointRec(GetMousePosition(), r);
    bool selected = (i == g->squadSlot);
    int type = g->squad[i];

    DrawRectangleRec(r, hover ? (Color){ 75, 75, 105, 255 }
                              : (Color){ 40, 40, 60, 255 });
    // 選取中的格子：金框；其餘：有貓用貓咪色、空位用暗色
    Color border = selected ? GOLD
                            : (type >= 0 ? unit_color((UnitType)type)
                                         : (Color){ 70, 70, 80, 255 });
    DrawRectangleLinesEx(r, selected ? 4 : 2, border);

    if (type >= 0)
    {
        // 圖示（置中上方）
        int iconSize = 24;
        Rectangle icon = { r.x + (r.width - iconSize) / 2.0f, r.y + 8,
                           (float)iconSize, (float)iconSize };
        DrawRectangleRec(icon, unit_color((UnitType)type));
        DrawRectangleLinesEx(icon, 2, DARKGRAY);

        // 名稱與費用（置中）
        int nw = measure_text(unit_name((UnitType)type), 14);
        draw_text(unit_name((UnitType)type), (int)(r.x + (r.width - nw) / 2.0f),
                  (int)(r.y + 38), 14, RAYWHITE);
        char buf[16];
        snprintf(buf, sizeof(buf), "%d", unit_cost((UnitType)type));
        int cw = measure_text(buf, 12);
        draw_text(buf, (int)(r.x + (r.width - cw) / 2.0f), (int)(r.y + 58), 12, GOLD);
    }
    else
    {
        int tw = measure_text("空位", 14);
        draw_text("空位", (int)(r.x + (r.width - tw) / 2.0f),
                  (int)(r.y + (r.height - 14) / 2.0f), 14, GRAY);
    }
}

// 繪製一側的卡片（前／後一隻貓：較小、較暗；越界則畫空卡）
// dir: -1＝左側（箭頭朝左）、+1＝右側（箭頭朝右）
static void draw_squad_side_card(Rectangle r, int catIndex, int dir)
{
    bool valid = (catIndex >= 0 && catIndex < game_num_cats());
    bool hover = valid && CheckCollisionPointRec(GetMousePosition(), r);

    // 背景與邊框（有效卡片較亮、懸停提亮）
    DrawRectangleRec(r, valid ? (Color){ 40, 40, 60, hover ? 255 : 210 }
                              : (Color){ 35, 35, 45, 160 });
    Color border = valid ? (hover ? WHITE : unit_color(game_cat_type(catIndex)))
                         : (Color){ 70, 70, 80, 255 };
    DrawRectangleLinesEx(r, hover ? 3 : 2, border);

    if (valid)
    {
        UnitType type = game_cat_type(catIndex);

        // 圖示
        int iconSize = 44;
        Rectangle icon = { r.x + (r.width - iconSize) / 2.0f, r.y + 12,
                           (float)iconSize, (float)iconSize };
        DrawRectangleRec(icon, unit_color(type));
        DrawRectangleLinesEx(icon, 2, DARKGRAY);

        // 名稱與費用
        int nw = measure_text(unit_name(type), 16);
        draw_text(unit_name(type), (int)(r.x + (r.width - nw) / 2.0f),
                  (int)(r.y + 64), 16, RAYWHITE);
        char buf[16];
        snprintf(buf, sizeof(buf), "%d", unit_cost(type));
        int cw = measure_text(buf, 14);
        draw_text(buf, (int)(r.x + (r.width - cw) / 2.0f), (int)(r.y + 88), 14, GOLD);
    }

    // 箭頭三角形（疊在卡片下方中央，提示可切換）
    float cy = r.y + r.height - 20;
    float cx = r.x + r.width / 2.0f;
    Color ac = hover ? WHITE : LIGHTGRAY;
    if (dir < 0)
        DrawTriangle((Vector2){ cx + 10, cy - 10 }, (Vector2){ cx + 10, cy + 10 },
                     (Vector2){ cx - 10, cy }, ac);
    else
        DrawTriangle((Vector2){ cx - 10, cy - 10 }, (Vector2){ cx - 10, cy + 10 },
                     (Vector2){ cx + 10, cy }, ac);
}

// 繪製下半部的輪播：左＝前一隻、中＝目前選到（最大）、右＝後一隻
static void draw_squad_browse(const Game *g)
{
    UnitType type = game_cat_type(g->squadBrowse);
    Rectangle r = squad_browse_rect();
    bool hover = CheckCollisionPointRec(GetMousePosition(), r);

    // 左右側卡（前／後一隻）
    draw_squad_side_card(squad_side_left_rect(),  g->squadBrowse - 1, -1);
    draw_squad_side_card(squad_side_right_rect(), g->squadBrowse + 1, +1);

    // 中間卡片（目前選到的貓，最大）
    DrawRectangleRec(r, (Color){ 40, 40, 60, 255 });
    DrawRectangleLinesEx(r, hover ? 4 : 3, unit_color(type));

    // 大圖示（置中上方）
    int iconSize = 64;
    Rectangle icon = { r.x + (r.width - iconSize) / 2.0f, r.y + 14,
                       (float)iconSize, (float)iconSize };
    DrawRectangleRec(icon, unit_color(type));
    DrawRectangleLinesEx(icon, 3, DARKGRAY);

    // 名稱、費用、提示
    int nw = measure_text(unit_name(type), 28);
    draw_text(unit_name(type), (int)(r.x + (r.width - nw) / 2.0f),
              (int)(r.y + 90), 28, RAYWHITE);
    char buf[32];
    snprintf(buf, sizeof(buf), "費用 %d", unit_cost(type));
    int cw = measure_text(buf, 18);
    draw_text(buf, (int)(r.x + (r.width - cw) / 2.0f), (int)(r.y + 128), 18, GOLD);
    int hw = measure_text("點擊加入編隊", 14);
    draw_text("點擊加入編隊", (int)(r.x + (r.width - hw) / 2.0f),
              (int)(r.y + 162), 14, LIGHTGRAY);

    // 目前瀏覽位置（卡片上方）
    snprintf(buf, sizeof(buf), "目前 %d / %d", g->squadBrowse + 1, game_num_cats());
    int bw = measure_text(buf, 16);
    draw_text(buf, (SCREEN_WIDTH - bw) / 2, SQUAD_CARD_Y - 26, 16, LIGHTGRAY);
}

// 繪製「確定」／「重置」按鈕
static void draw_squad_button(Rectangle r, const char *text, bool hover)
{
    DrawRectangleRec(r, hover ? (Color){ 75, 75, 105, 235 }
                              : (Color){ 40, 40, 60, 220 });
    DrawRectangleLinesEx(r, 3, hover ? WHITE : GOLD);
    int tw = measure_text(text, 20);
    draw_text(text, (int)(r.x + (r.width - tw) / 2.0f),
              (int)(r.y + (r.height - 20) / 2.0f), 20, RAYWHITE);
}

// 繪製整個編隊選擇畫面
static void draw_squad_select(const Game *g)
{
    ClearBackground((Color){ 30, 30, 50, 255 });

    // 標題
    const char *title = "編隊選擇";
    int tw = measure_text(title, 36);
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 16, 36, GOLD);

    // 上半部：編隊格子
    int lw = measure_text("上場編隊", 18);
    draw_text("上場編隊", (SCREEN_WIDTH - lw) / 2, 66, 18, LIGHTGRAY);
    for (int i = 0; i < NUM_SPAWN_BUTTONS; i++)
        draw_squad_slot(g, i);

    // 下半部：瀏覽卡＋箭頭
    draw_squad_browse(g);

    // 提示文字
    const char *hint = "點側卡或滑動切換、點中間的貓加入編隊";
    int hw = measure_text(hint, 18);
    draw_text(hint, (SCREEN_WIDTH - hw) / 2, 612, 18, GRAY);

    // 確定／重置按鈕
    Vector2 mouse = GetMousePosition();
    draw_squad_button(squad_confirm_rect(), "確定",
                      CheckCollisionPointRec(mouse, squad_confirm_rect()));
    draw_squad_button(squad_reset_rect(), "重置",
                      CheckCollisionPointRec(mouse, squad_reset_rect()));
}

void game_render(const Game *g)
{
    init_font();

    // 關卡選擇畫面（不繪製戰場）
    if (g->state == STATE_LEVEL_SELECT)
    {
        draw_level_select();
        return;
    }

    // 編隊選擇畫面（不繪製戰場）
    if (g->state == STATE_SQUAD)
    {
        draw_squad_select(g);
        return;
    }

    // 背景與地面
    ClearBackground((Color){ 200, 230, 255, 255 }); // 天空
    DrawRectangle(0, (int)GROUND_Y, SCREEN_WIDTH, SCREEN_HEIGHT - (int)GROUND_Y,
                  (Color){ 120, 200, 120, 255 }); // 草地
    DrawLine(0, (int)GROUND_Y, SCREEN_WIDTH, (int)GROUND_Y, DARKGREEN);

    // 基地
    draw_base(&g->playerBase);
    draw_base(&g->enemyBase);

    // 單位
    for (int i = 0; i < MAX_UNITS; i++)
        if (g->units[i].alive)
            draw_unit(&g->units[i]);

    // UI 頂部列
    DrawRectangle(0, 0, SCREEN_WIDTH, 44, (Color){ 40, 40, 60, 200 });
    char buf[64];
    snprintf(buf, sizeof(buf), "存活單位: %d", g->unitCount);
    draw_text(buf, 20, 12, 20, LIGHTGRAY);

    snprintf(buf, sizeof(buf), "關卡: %d", g->level + 1);
    draw_text(buf, 170, 12, 20, LIGHTGRAY);

    // 敵方存活數／上限（本關的出擊限制）
    snprintf(buf, sizeof(buf), "敵方: %d/%d", game_enemy_count(g), g->maxEnemies);
    draw_text(buf, 320, 12, 20, LIGHTGRAY);

    // 金錢：右上角
    snprintf(buf, sizeof(buf), "工人貓: %d", g->money);
    int mw = measure_text(buf, 24);
    draw_text(buf, SCREEN_WIDTH - mw - 20, 10, 24, GOLD);

    // 下方出擊按鈕（選擇角色）與左下角工作貓升級按鈕
    draw_spawn_buttons(g);
    draw_worker_button(g);

    // 勝負畫面
    if (g->state == STATE_WIN)
    {
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){ 0, 0, 0, 120 });
        const char *msg = "勝利！按 R 重玩本關、E 回關卡選擇";
        int tw = measure_text(msg, 40);
        draw_text(msg, (SCREEN_WIDTH - tw) / 2, 320, 40, GOLD);
    }
    else if (g->state == STATE_LOSE)
    {
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){ 0, 0, 0, 120 });
        const char *msg = "失敗... 按 R 重玩本關、E 回關卡選擇";
        int tw = measure_text(msg, 40);
        draw_text(msg, (SCREEN_WIDTH - tw) / 2, 320, 40, RED);
    }
}