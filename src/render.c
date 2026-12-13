// render.c - 繪製（美術音效分支）
// 優先載入 assets/ 的 Y2K 像素貼圖（背景、單位、基地、UI）；
// 載入失敗時退回色塊佔位繪製，確保程式永遠能跑。
#include "raylib.h"
#include "game.h"
#include "difficulty.h"
#include <stdio.h>

// ===== 中文字型 =====
// raylib 預設字型不支援中文，載入系統中文字型（Noto Sans TC）。
// 由於 LoadFontEx 只載入指定的 codepoints，且手動列舉容易與字串實際碼位不一致，
// 這裡改為「執行期掃描所有 UI 字串」自動收集 codepoint，確保 atlas 與文字完全吻合。
// 字型依 UI 實際使用尺寸各載入一份 atlas，繪製時 1:1 取樣，避免縮放模糊。
#define UI_FONT_SLOTS 8
static Font uiFonts[UI_FONT_SLOTS];
static int uiFontSizes[UI_FONT_SLOTS];
static int uiFontCount = 0;
static bool fontLoaded = false;

static const int UI_FONT_SIZES[] = { 18, 20, 24, 40 };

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
    const int sizeCount = (int)(sizeof(UI_FONT_SIZES) / sizeof(UI_FONT_SIZES[0]));
    for (int i = 0; i < 2; i++)
    {
        if (!FileExists(paths[i])) continue;
        for (int s = 0; s < sizeCount && uiFontCount < UI_FONT_SLOTS; s++)
        {
            Font f = LoadFontEx(paths[i], UI_FONT_SIZES[s], cps, n);
            if (f.texture.id != 0)
            {
                SetTextureFilter(f.texture, TEXTURE_FILTER_POINT);
                uiFonts[uiFontCount] = f;
                uiFontSizes[uiFontCount] = UI_FONT_SIZES[s];
                uiFontCount++;
            }
        }
        if (uiFontCount > 0) { fontLoaded = true; return; }
    }
    fontLoaded = false; // 找不到中文字型，退回預設（中文會顯示 ?）
}

// 選出與要求尺寸最接近的已載入 atlas（皆為 1:1 繪製，避免縮放模糊）
static int pick_font(int fontSize)
{
    int best = 0;
    int bestDiff = uiFontSizes[0] > fontSize ? uiFontSizes[0] - fontSize : fontSize - uiFontSizes[0];
    for (int i = 1; i < uiFontCount; i++)
    {
        int diff = uiFontSizes[i] > fontSize ? uiFontSizes[i] - fontSize : fontSize - uiFontSizes[i];
        if (diff < bestDiff) { best = i; bestDiff = diff; }
    }
    return best;
}

// 以載入的字型繪製文字（自動退回預設字型）
static void draw_text(const char *text, int x, int y, int fontSize, Color color)
{
    if (fontLoaded)
    {
        int fi = pick_font(fontSize);
        DrawTextEx(uiFonts[fi], text, (Vector2){ (float)x, (float)y },
                   (float)uiFontSizes[fi], 1.0f, color);
    }
    else
        DrawText(text, x, y, fontSize, color);
}

// 量測文字寬度（與 draw_text 一致）
static int measure_text(const char *text, int fontSize)
{
    if (fontLoaded)
    {
        int fi = pick_font(fontSize);
        return (int)MeasureTextEx(uiFonts[fi], text, (float)uiFontSizes[fi], 1.0f).x;
    }
    return MeasureText(text, fontSize);
}

// ===== 像素貼圖 =====
// 延遲載入 assets/*.png，使用 POINT 過濾保持像素銳利。
// tint 為攻擊狀態的紅色調色版（載入時一次性產生）。
typedef struct {
    Texture2D tex;
    Texture2D tint;
    bool ok;
    int contentW;   // alpha 內容寬（像素），血條貼合用
    int contentCx;  // alpha 內容水平中心（像素），血條對準頭部用
} Sprite;

static Sprite sprBg, sprTopbar, sprButton;
static Sprite sprBase[2];          // 0=玩家基地, 1=敵方基地
static Sprite sprCat[4];           // 索引 = UnitType
static bool assetsTried = false;

static bool load_sprite(const char *path, Sprite *out, bool makeTint)
{
    if (!FileExists(path)) return false;
    Image img = LoadImage(path);
    if (img.data == NULL) { UnloadImage(img); return false; }

    out->tex = LoadTextureFromImage(img);
    SetTextureFilter(out->tex, TEXTURE_FILTER_POINT);

    // 計算貼圖實際內容範圍（alpha bbox），血條貼合貓身、對準頭部用。
    // 注意：貓咪表為兩幀（左 48px、右 48px），只取第一幀計算，
    // 否則寬度會變成兩幀合計。
    // 僅對帶 alpha 通道（R8G8B8A8，每像素 4 bytes）的圖計算；
    // 其他格式（如 bg 的 R8G8B8，3 bytes/像素）若照 4 bytes 讀會越界。
    out->contentW = 0;
    out->contentCx = 0;
    if (img.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8)
    {
        const unsigned char *p = (const unsigned char *)img.data;
        int frameW = img.width / 2;          // 兩幀表：單格寬
        int minX = frameW, maxX = -1;
        for (int y = 0; y < img.height; y++)
            for (int x = 0; x < frameW; x++)
                if (p[(y * img.width + x) * 4 + 3] > 0)
                { if (x < minX) minX = x; if (x > maxX) maxX = x; }
        out->contentW = (maxX >= minX) ? (maxX - minX + 1) : 0;
        out->contentCx = (maxX >= minX) ? (minX + maxX) / 2 : frameW / 2;
    }

    if (makeTint)
    {
        unsigned char *px = (unsigned char *)img.data;
        for (int i = 0; i < img.width * img.height * 4; i += 4)
        {
            px[i]     = (unsigned char)(px[i]     * 0.55f + 255 * 0.45f);
            px[i + 1] = (unsigned char)(px[i + 1] * 0.40f + 70 * 0.45f);
            px[i + 2] = (unsigned char)(px[i + 2] * 0.40f + 70 * 0.45f);
        }
        out->tint = LoadTextureFromImage(img);
        SetTextureFilter(out->tint, TEXTURE_FILTER_POINT);
    }
    UnloadImage(img);
    out->ok = true;
    return true;
}

static void init_assets(void)
{
    if (assetsTried) return;
    assetsTried = true;
    load_sprite("assets/bg.png",          &sprBg,      false);
    load_sprite("assets/ui_topbar.png",   &sprTopbar,  false);
    load_sprite("assets/ui_button.png",   &sprButton,  false);
    load_sprite("assets/base_player.png", &sprBase[0], false);
    load_sprite("assets/base_enemy.png",  &sprBase[1], false);
    load_sprite("assets/cat_basic.png",   &sprCat[UNIT_CAT_BASIC],  true);
    load_sprite("assets/cat_tank.png",    &sprCat[UNIT_CAT_TANK],   true);
    load_sprite("assets/cat_ranged.png",  &sprCat[UNIT_CAT_RANGED], true);
    load_sprite("assets/cat_enemy.png",   &sprCat[UNIT_ENEMY],      true);
}

// 繪製單張貼圖：錨點為底部中心 (cx, bottomY)，dir=-1 水平翻轉。
// frameW/frameH 為單格尺寸（單位為 48x48 兩幀表，基地為整張圖）。
static void draw_sprite(const Sprite *s, int frameW, int frameH, int frame,
                        float cx, float bottomY, float scale, int dir, bool useTint)
{
    if (!s->ok) return;
    float w = frameW * scale, h = frameH * scale;
    Rectangle src = { (float)(frame * frameW), 0, (float)frameW, (float)frameH };
    Texture2D t = (useTint && s->tint.id != 0) ? s->tint : s->tex;
    if (dir < 0)
        DrawTexturePro(t, src, (Rectangle){ cx + w / 2, bottomY - h, -w, h },
                       (Vector2){ 0, 0 }, 0.0f, WHITE);
    else
        DrawTexturePro(t, src, (Rectangle){ cx - w / 2, bottomY - h, w, h },
                       (Vector2){ 0, 0 }, 0.0f, WHITE);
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

// 繪製單一單位（貼圖 + 血量條；無貼圖時退回色塊）
static void draw_unit(const Unit *u)
{
    if (!u->alive) return;

    const float scale = 2.0f;              // 48x48 -> 96x96
    float w = 48 * scale, h = 48 * scale;

    if (sprCat[u->type].ok)
    {
        // 行走動畫：兩幀循環；攻擊時定格並套紅色調
        int frame = u->isAttacking ? 0
                  : (int)(GetTime() * 4.0f + u->x * 0.1f) % 2;
        draw_sprite(&sprCat[u->type], 48, 48, frame,
                    u->x, u->y, scale, u->direction, u->isAttacking);
    }
    else
    {
        Rectangle body = { u->x - w/2, u->y - h, w, h };
        DrawRectangleRec(body, unit_color(u->type));
        DrawRectangleLines((int)body.x, (int)body.y, (int)w, (int)h, DARKGRAY);
        if (u->isAttacking)
            DrawRectangleLines((int)body.x - 2, (int)body.y - 2,
                               (int)w + 4, (int)h + 4, RED);
    }

    // 血量條（寬度貼合貼圖實際內容，水平對準貓頭正上方）
    float ratio = (float)u->hp / u->maxHp;
    if (ratio < 0.0f) ratio = 0.0f;
    int barW = (sprCat[u->type].ok && sprCat[u->type].contentW > 0)
             ? sprCat[u->type].contentW * (int)scale : (int)w;
    int barH = 4;
    // 貼圖內容中心相對格心的偏移（翻轉時鏡像），讓血條正好在頭上
    float cxOff = 0.0f;
    if (sprCat[u->type].ok && sprCat[u->type].contentW > 0)
        cxOff = (float)(sprCat[u->type].contentCx - 24) * scale
              * (u->direction < 0 ? -1.0f : 1.0f);
    int bx = (int)(u->x + cxOff - barW / 2.0f);
    int by = (int)(u->y - h) - 8;
    DrawRectangle(bx, by, barW, barH, DARKGRAY);
    DrawRectangle(bx, by, (int)(barW * ratio), barH, GREEN);
}

// 繪製基地（貼圖 + 血量條；無貼圖時退回色塊）
static void draw_base(const Base *b)
{
    const Sprite *s = &sprBase[b->isPlayerBase ? 0 : 1];
    const float scale = 2.0f;              // 96x144 -> 192x288
    float w = 96 * scale, h = 144 * scale;

    if (s->ok)
        draw_sprite(s, 96, 144, 0, b->x, b->y, scale, 1, false);
    else
    {
        Rectangle body = { b->x - w/2, b->y - h, w, h };
        DrawRectangleRec(body, b->isPlayerBase ? BLUE : MAROON);
        DrawRectangleLines((int)body.x, (int)body.y, (int)w, (int)h, BLACK);
    }

    // 血量條
    float ratio = (float)b->hp / b->maxHp;
    if (ratio < 0.0f) ratio = 0.0f;
    int barW = (int)w, barH = 8;
    int bx = (int)(b->x - w/2), by = (int)(b->y - h) - 14;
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
        case 1: return UNIT_CAT_RANGED;
        case 2: return UNIT_CAT_TANK;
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

        // 按鈕底圖（無貼圖時退回色塊 + 邊框）
        if (sprButton.ok)
            DrawTexturePro(sprButton.tex, (Rectangle){ 0, 0, 170, 70 },
                           (Rectangle){ r.x, r.y, r.width, r.height },
                           (Vector2){ 0, 0 }, 0.0f, WHITE);
        else
        {
            Color bg = (Color){ 40, 40, 60, 220 };
            if (hover && enabled) bg = (Color){ 75, 75, 105, 235 };
            DrawRectangleRec(r, bg);
            Color border = affordable ? unit_color(type) : GRAY;
            if (hover && enabled) border = WHITE;
            DrawRectangleLinesEx(r, 3, border);
        }

        // 狀態疊加：買不起壓暗、懸停提亮
        if (!affordable)
            DrawRectangleRec(r, (Color){ 0, 0, 0, 110 });
        else if (hover)
            DrawRectangleRec(r, (Color){ 255, 255, 255, 45 });

        // 貓咪圖示（貼圖第一幀；無貼圖時退回色塊）
        int iconSize = 48;
        if (sprCat[type].ok)
        {
            draw_sprite(&sprCat[type], 48, 48, 0,
                        r.x + 12 + iconSize / 2.0f,
                        r.y + (BUTTON_H - iconSize) / 2.0f + iconSize,
                        1.0f, 1, false);
        }
        else
        {
            Rectangle icon = { r.x + 12, r.y + (BUTTON_H - iconSize) / 2.0f,
                               (float)iconSize, (float)iconSize };
            Color iconColor = affordable ? unit_color(type) : (Color){ 90, 90, 90, 255 };
            DrawRectangleRec(icon, iconColor);
            DrawRectangleLinesEx(icon, 2, DARKGRAY);
        }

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
    init_assets();

    // 選單畫面：只畫選單，不畫戰場
    if (g->state == STATE_MENU)
    {
        ClearBackground((Color){ 235, 235, 245, 255 });
        draw_menu();
        return;
    }

    // 背景（無貼圖時退回天空 + 草地色塊）
    if (sprBg.ok)
        DrawTexturePro(sprBg.tex, (Rectangle){ 0, 0, (float)SCREEN_WIDTH, (float)SCREEN_HEIGHT },
                       (Rectangle){ 0, 0, (float)SCREEN_WIDTH, (float)SCREEN_HEIGHT },
                       (Vector2){ 0, 0 }, 0.0f, WHITE);
    else
    {
        ClearBackground((Color){ 200, 230, 255, 255 }); // 天空
        DrawRectangle(0, (int)GROUND_Y, SCREEN_WIDTH, SCREEN_HEIGHT - (int)GROUND_Y,
                      (Color){ 120, 200, 120, 255 }); // 草地
        DrawLine(0, (int)GROUND_Y, SCREEN_WIDTH, (int)GROUND_Y, DARKGREEN);
    }

    // 基地
    draw_base(&g->playerBase);
    draw_base(&g->enemyBase);

    // 單位
    for (int i = 0; i < MAX_UNITS; i++)
        if (g->units[i].alive)
            draw_unit(&g->units[i]);

    // UI 頂部列
    if (sprTopbar.ok)
        DrawTexturePro(sprTopbar.tex, (Rectangle){ 0, 0, (float)SCREEN_WIDTH, 44 },
                       (Rectangle){ 0, 0, (float)SCREEN_WIDTH, 44 },
                       (Vector2){ 0, 0 }, 0.0f, WHITE);
    else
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