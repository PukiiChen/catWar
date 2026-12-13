// render.c - 繪製（角色分支：角色＋工作貓升級，無關卡/編隊 UI）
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
    "冰凍貓", "雷擊貓", "擊飛貓", "巨無霸貓", "砲擊貓", "風暴貓", "連擊貓",
    "工作貓升級", "收入", "費用",
    "勝利！按 R 重新開始", "失敗... 按 R 重新開始",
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

// 繪製所有出擊按鈕（顯示固定出擊表 game_spawn_type(i)；含買得起/買不起、滑鼠懸停狀態）
static void draw_spawn_buttons(const Game *g)
{
    Vector2 mouse = GetMousePosition();
    bool playing = (g->state == STATE_PLAYING);

    for (int i = 0; i < NUM_SPAWN_BUTTONS; i++)
    {
        UnitType type = game_spawn_type(i);   // 固定出擊類型（快捷鍵 1～0 也對應同一張表）
        int cost = unit_cost(type);
        bool affordable = (g->money >= cost);
        Rectangle r = spawn_button_rect(i);

        bool hover = playing && CheckCollisionPointRec(mouse, r);
        bool enabled = playing && affordable;

        // 背景（懸停時提亮）
        Color bg = (Color){ 40, 40, 60, 220 };
        if (hover && enabled) bg = (Color){ 75, 75, 105, 235 };
        DrawRectangleRec(r, bg);

        // 邊框：買得起用貓咪代表色，買不起灰色，懸停白色
        Color border = affordable ? unit_color(type) : GRAY;
        if (hover && enabled) border = WHITE;
        DrawRectangleLinesEx(r, 3, border);

        // 貓咪圖示（色塊，較小以配合兩列佈局）
        int iconSize = 30;
        Rectangle icon = { r.x + 8, r.y + (BUTTON_H - iconSize) / 2.0f,
                           (float)iconSize, (float)iconSize };
        Color iconColor = affordable ? unit_color(type)
                                     : (Color){ 90, 90, 90, 255 };
        DrawRectangleRec(icon, iconColor);
        DrawRectangleLinesEx(icon, 2, DARKGRAY);

        // 名稱
        draw_text(unit_name(type), (int)(r.x + 46), (int)(r.y + 8), 16,
                  enabled ? RAYWHITE : GRAY);

        // 費用（名稱下方；買不起顯示紅色）
        char buf[32];
        snprintf(buf, sizeof(buf), "%d", cost);
        Color costColor = affordable ? GOLD : (Color){ 220, 90, 90, 255 };
        draw_text(buf, (int)(r.x + 46), (int)(r.y + 32), 14, costColor);
    }
}

// 公開給 main.c：判斷滑鼠點到哪個出擊按鈕，回傳固定出擊的 UnitType，無則 -1
int spawn_button_hit(const Game *g, float mx, float my)
{
    (void)g;
    Vector2 p = { mx, my };
    for (int i = 0; i < NUM_SPAWN_BUTTONS; i++)
    {
        if (CheckCollisionPointRec(p, spawn_button_rect(i)))
            return game_spawn_type(i);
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

void game_render(const Game *g)
{
    init_font();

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

    // 金錢：右上角
    snprintf(buf, sizeof(buf), "工人貓: %d", g->money);
    int mw = measure_text(buf, 24);
    draw_text(buf, SCREEN_WIDTH - mw - 20, 10, 24, GOLD);

    // 下方出擊按鈕（固定 10 隻）與左下角工作貓升級按鈕
    draw_spawn_buttons(g);
    draw_worker_button(g);

    // 勝負畫面
    if (g->state == STATE_WIN)
    {
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){ 0, 0, 0, 120 });
        const char *msg = "勝利！按 R 重新開始";
        int tw = measure_text(msg, 40);
        draw_text(msg, (SCREEN_WIDTH - tw) / 2, 320, 40, GOLD);
    }
    else if (g->state == STATE_LOSE)
    {
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){ 0, 0, 0, 120 });
        const char *msg = "失敗... 按 R 重新開始";
        int tw = measure_text(msg, 40);
        draw_text(msg, (SCREEN_WIDTH - tw) / 2, 320, 40, RED);
    }
}
