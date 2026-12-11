// render.c - 繪製（美術音效分支）
// 使用色塊佔位素材繪製：地面、基地、單位、血量條、UI 文字。
// 後續可替換為真正的圖片/動畫素材。
#include "raylib.h"
#include "game.h"
#include "difficulty.h"
#include <stdio.h>

// ===== 中文字型 =====
// raylib 預設字型不支援中文，載入系統中文字型（Noto Sans TC）。
// 由於 LoadFontEx 只載入指定的 codepoints，且手動列舉容易與字串實際碼位不一致，
// 這裡改為「執行期掃描所有 UI 字串」自動收集 codepoint，確保 atlas 與文字完全吻合。
static Font uiFont = { 0 };
static bool fontLoaded = false;

// 遊戲中所有會繪製的非 ASCII 文字（含標點），供收集 codepoint。
static const char *const ui_texts[] = {
    "存活單位", "工人貓", "基本貓", "坦克貓", "遠程貓",
    "勝利！按 R 重新開始", "失敗... 按 R 重新開始",
    // 難度選單
    "貓咪大戰爭", "選擇難度", "點擊難度開始遊戲",
    "簡單", "普通", "困難", "極限", "噩夢",
    "敵人較弱、出怪較慢、收入較高",
    "基準體驗",
    "敵人更強、出怪更快",
    "敵人很強、節奏緊湊",
    "敵人極強、壓力極大",
    "難度", "Esc 回選單", "R 同難度重來",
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
    {
        int idx = 0;
        while (ui_texts[t][idx] != '\0')
        {
            int cp = utf8_decode(ui_texts[t], &idx);
            if (cp > 127 && n < 512) cps[n++] = cp; // 只收集非 ASCII
        }
    }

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
        case UNIT_ENEMY:      return (Color){ 120, 120, 140, 255 }; // 灰紫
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

    // 朝向標記：在「面朝的那一側」畫一個深色小三角（鼻子），
    // 讓角色看得出面對對手的方向。direction<0 朝左、>0 朝右。
    {
        float midY = body.y + h / 2.0f;
        float noseLen = 7.0f;   // 三角突出長度
        float half = 5.0f;      // 三角底邊半高
        Color nose = (Color){ 40, 40, 50, 255 };
        if (u->direction < 0)
        {
            // 朝左：頂點在左側外，底邊貼在左緣
            DrawTriangle(
                (Vector2){ body.x - noseLen, midY },
                (Vector2){ body.x, midY - half },
                (Vector2){ body.x, midY + half },
                nose);
        }
        else
        {
            // 朝右：頂點在右側外，底邊貼在右緣
            DrawTriangle(
                (Vector2){ body.x + w + noseLen, midY },
                (Vector2){ body.x + w, midY - half },
                (Vector2){ body.x + w, midY + half },
                nose);
        }
    }

    // 攻擊狀態提示（紅色邊框）
    if (u->isAttacking)
        DrawRectangleLines((int)body.x - 2, (int)body.y - 2, w + 4, h + 4, RED);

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

// 按鈕索引 -> 單位類型
static UnitType button_type(int i)
{
    switch (i)
    {
        case 0: return UNIT_CAT_BASIC;
        case 1: return UNIT_CAT_TANK;
        case 2: return UNIT_CAT_RANGED;
    }
    return UNIT_ENEMY;
}

// 單位類型 -> 中文名
static const char* unit_name(UnitType type)
{
    switch (type)
    {
        case UNIT_CAT_BASIC:  return "基本貓";
        case UNIT_CAT_TANK:   return "坦克貓";
        case UNIT_CAT_RANGED: return "遠程貓";
        default: return "?";
    }
}

// 第 i 個按鈕的矩形（水平置中排列）
static Rectangle spawn_button_rect(int i)
{
    float totalW = NUM_SPAWN_BUTTONS * BUTTON_W + (NUM_SPAWN_BUTTONS - 1) * BUTTON_GAP;
    float startX = (SCREEN_WIDTH - totalW) / 2.0f;
    float x = startX + i * (BUTTON_W + BUTTON_GAP);
    Rectangle r = { x, (float)BUTTON_Y, BUTTON_W, BUTTON_H };
    return r;
}

// 繪製所有出擊按鈕（含買得起/買不起、滑鼠懸停狀態）
static void draw_spawn_buttons(const Game *g)
{
    Vector2 mouse = GetMousePosition();
    bool playing = (g->state == STATE_PLAYING);

    for (int i = 0; i < NUM_SPAWN_BUTTONS; i++)
    {
        UnitType type = button_type(i);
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

        // 貓咪圖示（色塊）
        int iconSize = 42;
        Rectangle icon = { r.x + 12, r.y + (BUTTON_H - iconSize) / 2.0f,
                           (float)iconSize, (float)iconSize };
        Color iconColor = affordable ? unit_color(type) : (Color){ 90, 90, 90, 255 };
        DrawRectangleRec(icon, iconColor);
        DrawRectangleLinesEx(icon, 2, DARKGRAY);

        // 名稱
        draw_text(unit_name(type), (int)(r.x + 64), (int)(r.y + 12), 20,
                  enabled ? RAYWHITE : GRAY);

        // 費用（右側；買不起顯示紅色）
        char buf[32];
        snprintf(buf, sizeof(buf), "%d", cost);
        Color costColor = affordable ? GOLD : (Color){ 220, 90, 90, 255 };
        int cw = measure_text(buf, 18);
        draw_text(buf, (int)(r.x + r.width - cw - 12), (int)(r.y + 14), 18, costColor);
    }
}

// 公開給 main.c：判斷滑鼠點到哪個出擊按鈕，回傳對應 UnitType，無則 -1
int spawn_button_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < NUM_SPAWN_BUTTONS; i++)
    {
        if (CheckCollisionPointRec(p, spawn_button_rect(i)))
            return button_type(i);
    }
    return -1;
}

// ===== 難度選單 =====

// 選單難度按鈕的矩形（垂直置中排列）
#define MENU_BTN_W 420
#define MENU_BTN_H 64
#define MENU_BTN_GAP 14
static Rectangle menu_button_rect(int i)
{
    float totalH = NUM_DIFFICULTIES * MENU_BTN_H + (NUM_DIFFICULTIES - 1) * MENU_BTN_GAP;
    float startY = (SCREEN_HEIGHT - totalH) / 2.0f + 40.0f; // 預留標題空間
    float y = startY + i * (MENU_BTN_H + MENU_BTN_GAP);
    float x = (SCREEN_WIDTH - MENU_BTN_W) / 2.0f;
    Rectangle r = { x, y, (float)MENU_BTN_W, (float)MENU_BTN_H };
    return r;
}

// 各難度的簡短描述（供選單顯示）
static const char* difficulty_desc(Difficulty d)
{
    switch (d)
    {
        case DIFF_EASY:      return "敵人較弱、出怪較慢、收入較高";
        case DIFF_NORMAL:    return "基準體驗";
        case DIFF_HARD:      return "敵人更強、出怪更快";
        case DIFF_EXTREME:   return "敵人很強、節奏緊湊";
        case DIFF_NIGHTMARE: return "敵人極強、壓力極大";
    }
    return "";
}

// 難度代表色（由綠到紅，強度遞增）
static Color difficulty_color(Difficulty d)
{
    switch (d)
    {
        case DIFF_EASY:      return (Color){ 90, 200, 110, 255 };  // 綠
        case DIFF_NORMAL:    return (Color){ 90, 160, 230, 255 };  // 藍
        case DIFF_HARD:      return (Color){ 230, 180, 70, 255 };  // 黃
        case DIFF_EXTREME:   return (Color){ 235, 130, 60, 255 };  // 橘
        case DIFF_NIGHTMARE: return (Color){ 210, 70, 70, 255 };   // 紅
    }
    return GRAY;
}

// 繪製難度選單畫面
static void draw_menu(void)
{
    Vector2 mouse = GetMousePosition();

    // 標題
    const char *title = "貓咪大戰爭";
    int tw = measure_text(title, 56);
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 90, 56, (Color){ 60, 60, 90, 255 });

    const char *sub = "選擇難度";
    int sw = measure_text(sub, 30);
    draw_text(sub, (SCREEN_WIDTH - sw) / 2, 170, 30, (Color){ 90, 90, 120, 255 });

    // 難度按鈕
    for (int i = 0; i < NUM_DIFFICULTIES; i++)
    {
        Difficulty d = (Difficulty)i;
        Rectangle r = menu_button_rect(i);
        bool hover = CheckCollisionPointRec(mouse, r);
        Color accent = difficulty_color(d);

        // 背景（懸停提亮）
        Color bg = (Color){ 45, 45, 65, 235 };
        if (hover) bg = (Color){ 70, 70, 100, 245 };
        DrawRectangleRec(r, bg);
        DrawRectangleLinesEx(r, 3, hover ? WHITE : accent);

        // 左側色條（難度代表色）
        DrawRectangle((int)r.x, (int)r.y, 8, (int)r.height, accent);

        // 難度名稱
        draw_text(difficulty_name(d), (int)(r.x + 24), (int)(r.y + 8), 26,
                  hover ? WHITE : RAYWHITE);

        // 描述（右側較小字）
        draw_text(difficulty_desc(d), (int)(r.x + 24), (int)(r.y + 38), 15, GRAY);
    }

    // 底部提示
    const char *hint = "點擊難度開始遊戲";
    int hw = measure_text(hint, 18);
    draw_text(hint, (SCREEN_WIDTH - hw) / 2, SCREEN_HEIGHT - 40, 18, (Color){ 120, 120, 150, 255 });
}

// 公開給 main.c：判斷滑鼠點到哪個難度按鈕，回傳 Difficulty，無則 -1
int menu_difficulty_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < NUM_DIFFICULTIES; i++)
    {
        if (CheckCollisionPointRec(p, menu_button_rect(i)))
            return i;
    }
    return -1;
}

void game_render(const Game *g)
{
    init_font();

    // 選單畫面：只畫選單，不畫戰場
    if (g->state == STATE_MENU)
    {
        ClearBackground((Color){ 235, 235, 245, 255 });
        draw_menu();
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

    // 難度顯示（頂部中央）
    snprintf(buf, sizeof(buf), "難度：%s", difficulty_name(g->difficulty));
    int dw = measure_text(buf, 20);
    draw_text(buf, (SCREEN_WIDTH - dw) / 2, 12, 20, difficulty_color(g->difficulty));

    // 金錢：右上角
    snprintf(buf, sizeof(buf), "工人貓: %d", g->money);
    int mw = measure_text(buf, 24);
    draw_text(buf, SCREEN_WIDTH - mw - 20, 10, 24, GOLD);

    // 下方出擊按鈕（選擇角色）
    draw_spawn_buttons(g);

    // 勝負畫面
    if (g->state == STATE_WIN)
    {
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){ 0, 0, 0, 120 });
        const char *msg = "勝利！按 R 重新開始";
        int tw = measure_text(msg, 40);
        draw_text(msg, (SCREEN_WIDTH - tw) / 2, 300, 40, GOLD);
        const char *hint = "Esc 回選單";
        int hw = measure_text(hint, 22);
        draw_text(hint, (SCREEN_WIDTH - hw) / 2, 370, 22, LIGHTGRAY);
    }
    else if (g->state == STATE_LOSE)
    {
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){ 0, 0, 0, 120 });
        const char *msg = "失敗... 按 R 重新開始";
        int tw = measure_text(msg, 40);
        draw_text(msg, (SCREEN_WIDTH - tw) / 2, 300, 40, RED);
        const char *hint = "Esc 回選單";
        int hw = measure_text(hint, 22);
        draw_text(hint, (SCREEN_WIDTH - hw) / 2, 370, 22, LIGHTGRAY);
    }
}