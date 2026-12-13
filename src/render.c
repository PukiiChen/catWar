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
// 注意：新增任何中文 UI 字串都必須加進這裡，否則字型 atlas 缺字會顯示 ?。
static const char *const ui_texts[] = {
    "我方單位", "工人貓", "基本貓", "坦克貓", "遠程貓",
    "勝利！按 R 重新開始", "失敗... 按 R 重新開始",
    "貓咪大戰爭", "按 空白鍵 / Enter / 滑鼠左鍵 開始",
    "摧毀敵方基地即可獲勝", "錢不夠！", "ESC 結束遊戲",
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

    // 「錢不夠！」提示：出擊被拒絕後短暫顯示在按鈕列上方置中
    if (g->denyTimer > 0.0f)
    {
        const char *msg = "錢不夠！";
        int tw = measure_text(msg, 22);
        int tx = (SCREEN_WIDTH - tw) / 2;
        int ty = (int)BUTTON_Y - 34;
        draw_text(msg, tx, ty, 22, RED);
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

// ===== 標題畫面 =====

// 繪製一隻簡易裝飾用貓咪（色塊 + 耳朵 + 眼睛），x 為水平中心、y 為頭頂
static void draw_deco_cat(float x, float y, Color c)
{
    int size = 40;
    int bx = (int)(x - size / 2.0f);
    int by = (int)y;
    // 耳朵
    DrawRectangle(bx + 4, by - 8, 10, 10, c);
    DrawRectangle(bx + size - 14, by - 8, 10, 10, c);
    // 身體
    DrawRectangle(bx, by, size, size, c);
    DrawRectangleLines(bx, by, size, size, DARKGRAY);
    // 眼睛
    DrawRectangle(bx + 10, by + 14, 6, 6, BLACK);
    DrawRectangle(bx + 24, by + 14, 6, 6, BLACK);
}

// 標題畫面：天空、 Ground、大標題、裝飾貓、開始提示（閃爍）
static void draw_title_screen(void)
{
    ClearBackground((Color){ 135, 206, 235, 255 }); // 天空藍
    DrawRectangle(0, (int)GROUND_Y, SCREEN_WIDTH, SCREEN_HEIGHT - (int)GROUND_Y,
                  (Color){ 120, 200, 120, 255 });   // 草地
    DrawLine(0, (int)GROUND_Y, SCREEN_WIDTH, (int)GROUND_Y, DARKGREEN);

    // 主標題
    const char *title = "Cat War";
    int tw = measure_text(title, 72);
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 150, 72, (Color){ 60, 60, 90, 255 });

    // 副標題
    const char *sub = "貓咪大戰爭";
    int sw = measure_text(sub, 40);
    draw_text(sub, (SCREEN_WIDTH - sw) / 2, 250, 40, (Color){ 90, 90, 120, 255 });

    // 裝飾貓（站在地面上）
    float catY = GROUND_Y - 40;
    draw_deco_cat(SCREEN_WIDTH / 2.0f - 80, catY, (Color){ 240, 200, 120, 255 });
    draw_deco_cat(SCREEN_WIDTH / 2.0f,      catY, (Color){ 180, 120,  60, 255 });
    draw_deco_cat(SCREEN_WIDTH / 2.0f + 80, catY, (Color){ 250, 230, 180, 255 });

    // 開始提示（閃爍）
    if ((int)(GetTime() * 2.0f) % 2 == 0)
    {
        const char *start = "按 空白鍵 / Enter / 滑鼠左鍵 開始";
        int stw = measure_text(start, 24);
        draw_text(start, (SCREEN_WIDTH - stw) / 2, 430, 24, (Color){ 40, 40, 60, 255 });
    }

    // 玩法提示
    const char *hint = "摧毀敵方基地即可獲勝";
    int hw = measure_text(hint, 20);
    draw_text(hint, (SCREEN_WIDTH - hw) / 2, 480, 20, GRAY);

    // ESC 提示（右下角）
    const char *escHint = "ESC 結束遊戲";
    int ew = measure_text(escHint, 16);
    draw_text(escHint, SCREEN_WIDTH - ew - 16, SCREEN_HEIGHT - 28, 16, GRAY);
}

void game_render(const Game *g)
{
    init_font();

    // 標題畫面直接覆蓋整個畫面
    if (g->state == STATE_TITLE)
    {
        draw_title_screen();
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
    snprintf(buf, sizeof(buf), "我方單位: %d", g->unitCount);
    draw_text(buf, 20, 12, 20, LIGHTGRAY);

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