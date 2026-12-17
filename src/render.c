// render.c - 繪製（Y2K 像素美術＋完整介面）
// 優先載入 assets/ 的 Y2K 像素貼圖（背景、單位、基地、UI）；
// 載入失敗時退回色塊佔位繪製，確保程式永遠能跑。
// 貓咪統一使用「貓臉」風格繪製（圓臉＋耳朵＋鬍鬚），轉蛋／角色選擇／戰鬥場景一致。
#include "raylib.h"
#include "game.h"
#include "difficulty.h"
#include <stdio.h>

// ===== 中文字型 =====
// raylib 預設字型不支援中文，載入系統中文字型（優先自帶 assets/font.ttf）。
// 為了讓文字清晰銳利（不模糊、不像素化），字型依「實際請求的繪製尺寸」各自點陣化
// 一份 atlas，繪製時 1:1 取樣、完全不縮放。相同尺寸只點陣化一次並快取。
#define FONT_CACHE_MAX 32          // 最多快取幾種尺寸的字型
static Font  fontCache[FONT_CACHE_MAX];
static int   fontCacheSizes[FONT_CACHE_MAX];
static int   fontCacheCount = 0;
static bool  fontLoaded = false;   // 是否成功找到可用的中文字型
static char  fontPath[256] = { 0 }; // 實際使用的字型檔案路徑
static int   fontCps[1024];        // 要點陣化的 codepoint（ASCII + UI 字串掃描結果）
static int   fontCpCount = 0;

// 遊戲中所有會繪製的非 ASCII 文字（含標點），供收集 codepoint。
// 注意：新增任何中文 UI 字串都必須加進這裡，否則字型 atlas 缺字會顯示 ?。
static const char *const ui_texts[] = {
    "存活單位", "工人貓", "基本貓", "坦克貓", "遠程貓", "補血貓", "錢不夠！",
    "戰鬥貓", "冰凍貓", "雷擊貓", "擊飛貓", "巨無霸貓", "砲擊貓", "風暴貓", "連擊貓",
    "勝利！", "失敗...",
    // 主選單
    "貓咪大戰爭", "選擇角色", "開始遊戲", "挑好貓咪、選個關卡，出發！",
    // 角色選擇畫面
    "角色選擇", "最多選 5 隻出擊貓咪", "已選", "完成", "點擊卡片查看詳情", "費用",
    // 角色選擇：詳細面板（數值＋特殊技能＋加入／退出隊伍）
    "屬性", "血量", "攻擊", "速度", "射程", "間隔", "特殊技能", "無",
    "緩速：%d%% 機率，持續 %.0f 秒",
    "暫停：%d%% 機率，持續 %.0f 秒",
    "擊飛：%d%% 機率，擊飛距離 100",
    "範圍傷害：一次攻擊範圍內所有敵人",
    "連擊：%.2f 秒後追加第 2 段攻擊",
    "治療：每次回復友軍 %d 點生命",
    "加入隊伍", "退出隊伍", "未解鎖",
    // 關卡（難度）選擇畫面
    "關卡選擇", "用左右箭頭切換關卡", "上一頁",
    "簡單", "普通", "困難", "極限", "噩夢",
    "敵人較弱、出怪較慢、收入較高",
    "基準體驗",
    "敵人更強、出怪更快",
    "敵人很強、節奏緊湊",
    "敵人極強、壓力極大",
    "難度",
    // 勝負畫面按鈕
    "重新開始", "回主選單",
    // 特殊事件橫幅
    "突襲波次！", "精英來襲！", "補血增援！",
    "敵方基地垂死！一口氣打爆它！",
    // 關卡敵人預覽（difficulty_enemy_preview 會組出這些字）
    "敵人：", "、", "～", "嘍", "強", "精英", "王",
    "補血貓", "突進兵", "特殊波次",
    // 抽蛋畫面／解鎖／錢包／勝利結算
    "貓咪抽蛋", "花 10 罐頭隨機解鎖一隻新貓咪", "抽一次", "貓罐頭: ",
    "罐頭不足！", "全部貓咪已解鎖！", "解鎖了：", "尚未解鎖",
    "尚未解鎖，先通關上一個難度", "錢包 Lv", "升級 $", "已滿級",
    "獲得 %d 罐頭，掉落：%s", "獲得 %d 罐頭", "返回",
    // 共用經驗池
    "升級", "經驗不足",
    "獲得 %d 罐頭、%d 經驗", "獲得 %d 罐頭、掉落：%s、%d 經驗",
    // 關卡模式選擇（一般／特殊）
    "選擇關卡模式", "一般關卡", "特殊關卡",
    "五個難度、逐步解鎖", "常設活動關卡、特殊規則",
    // 特殊關卡選擇
    "特殊關卡", "有錢人的遊戲", "收入 x5、敵人血 x3",
    "裸奔關", "只能帶 1 隻貓，該貓全屬性 x2",
    "快節奏", "出怪間隔減半、90 秒生存即勝利",
    "點擊卡片開始",
    "特殊關卡以普通難度為基礎",
    // 掉落預覽
    "掉落預覽", "貓罐頭", "經驗值", "低機率掉落貓咪",
    "掉落預覽：%d 罐頭、%d 經驗、5%% 機率掉貓",
    "掉落：%d 罐頭(x2)、%d 經驗",
    // 裸奔關戰前選擇
    "裸奔關：選擇出擊貓咪", "只能選 1 隻貓", "開始戰鬥", "請選擇一隻貓咪",
    // 升級（角色選擇卡片按鈕）
    "等級", "升級", "經驗不足", "已滿級",
    "升級 %d 經驗",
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
        if (cp > 127 && *n < 1024) cps[(*n)++] = cp;
    }
}

// 收集所有 UI 字串的非 ASCII codepoint（連同 ASCII 可印字字元），供 LoadFontEx 使用。
static void collect_font_codepoints(void)
{
    fontCpCount = 0;
    for (int c = 32; c <= 126; c++)
        if (fontCpCount < 1024) fontCps[fontCpCount++] = c;
    for (unsigned t = 0; t < sizeof(ui_texts) / sizeof(ui_texts[0]); t++)
        collect_cps(ui_texts[t], fontCps, &fontCpCount);
}

// 初始化字型：決定字型檔案路徑（優先自帶 assets/font.ttf），並收集 codepoint。
static void init_font(void)
{
    static bool tried = false;
    if (tried) return;
    tried = true;

    collect_font_codepoints();

    const char *paths[] = {
        "assets/font.ttf",                     // 自帶字型（優先）
        "C:/Windows/Fonts/NotoSansTC-VF.ttf",  // Noto Sans TC（繁中）
    };
    for (int i = 0; i < 2; i++)
    {
        if (!FileExists(paths[i])) continue;
        // 實際試載入一個尺寸，確認字型可用（損毀／不相容時退回下個路徑）
        Font test = LoadFontEx(paths[i], 24, fontCps, fontCpCount);
        if (test.texture.id != 0)
        {
            UnloadFont(test);
            snprintf(fontPath, sizeof(fontPath), "%s", paths[i]);
            fontLoaded = true;
            return;
        }
    }
    fontLoaded = false; // 找不到可用的中文字型（中文會顯示 ?）
}

// 取得「指定尺寸」的字型（1:1 繪製、不縮放，確保清晰）。相同尺寸只載入一次並快取。
static Font get_font(int size)
{
    // 快取中尋找完全符合的尺寸
    for (int i = 0; i < fontCacheCount; i++)
        if (fontCacheSizes[i] == size) return fontCache[i];

    // 快取已滿：退回最接近的尺寸，避免無限載入
    if (fontCacheCount >= FONT_CACHE_MAX)
    {
        int best = 0;
        int bestDiff = fontCacheSizes[0] > size ? fontCacheSizes[0] - size : size - fontCacheSizes[0];
        for (int i = 1; i < fontCacheCount; i++)
        {
            int diff = fontCacheSizes[i] > size ? fontCacheSizes[i] - size : size - fontCacheSizes[i];
            if (diff < bestDiff) { best = i; bestDiff = diff; }
        }
        return fontCache[best];
    }

    // 點陣化新尺寸的字型
    Font f = LoadFontEx(fontPath, size, fontCps, fontCpCount);
    if (f.texture.id == 0)
        return GetFontDefault(); // 載入失敗：退回 raylib 預設字型
    SetTextureFilter(f.texture, TEXTURE_FILTER_POINT);
    fontCache[fontCacheCount] = f;
    fontCacheSizes[fontCacheCount] = size;
    fontCacheCount++;
    return f;
}

// 文字高度（供版面計算）：現在直接以請求尺寸 1:1 繪製，不再放大。
static float font_size_scaled(int fontSize) { return (float)fontSize; }

// 以載入的中文字型繪製文字（1:1、不縮放，確保清晰；找不到字型時退回預設）
static void draw_text(const char *text, int x, int y, int fontSize, Color color)
{
    if (fontLoaded)
    {
        Font f = get_font(fontSize);
        DrawTextEx(f, text, (Vector2){ (float)x, (float)y }, (float)fontSize, 1.0f, color);
    }
    else
        DrawText(text, x, y, fontSize, color);
}

// 量測文字寬度（與 draw_text 一致）
static int measure_text(const char *text, int fontSize)
{
    if (fontLoaded)
    {
        Font f = get_font(fontSize);
        return (int)MeasureTextEx(f, text, (float)fontSize, 1.0f).x;
    }
    return MeasureText(text, fontSize);
}

// 粗體文字：raylib 的字型沒有粗體字重，改用「偽粗體」——
// 把同一行字在上下左右各偏移 1 像素重繪，筆畫疊在一起就看起來變粗。
static void draw_text_bold(const char *text, int x, int y, int fontSize, Color color)
{
    draw_text(text, x - 1, y,     fontSize, color);
    draw_text(text, x + 1, y,     fontSize, color);
    draw_text(text, x,    y - 1,  fontSize, color);
    draw_text(text, x,    y + 1,  fontSize, color);
    draw_text(text, x,    y,      fontSize, color);
}

// 粗體版量測寬度（偽粗體不影響寬度，直接沿用一般量測）
static int measure_text_bold(const char *text, int fontSize)
{
    return measure_text(text, fontSize);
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
    int contentH;   // alpha 內容高（像素），身高正規化用
    float normScale; // 身高正規化縮放（以最高貓為基準，其餘等比例放大）
} Sprite;

static Sprite sprBg;
static Sprite sprBase[2];          // 0=玩家基地, 1=敵方基地
static Sprite sprCat[14];          // 索引 = UnitType（14 種）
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
    out->contentH = 0;
    out->normScale = 1.0f;
    if (img.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8)
    {
        const unsigned char *p = (const unsigned char *)img.data;
        int frameW = img.width / 2;          // 兩幀表：單格寬
        int minX = frameW, maxX = -1;
        int minY = img.height, maxY = -1;
        // 水平範圍沿用 alpha>0（血條貼合貓身）；
        // 垂直範圍用 alpha>=128（實心貓身），避免邊緣半透明雜訊，
        // 供「身高正規化」：所有貓以最高者為基準等比例對齊。
        for (int y = 0; y < img.height; y++)
            for (int x = 0; x < frameW; x++)
            {
                unsigned char a = p[(y * img.width + x) * 4 + 3];
                if (a > 0)  { if (x < minX) minX = x; if (x > maxX) maxX = x; }
                if (a >= 128) { if (y < minY) minY = y; if (y > maxY) maxY = y; }
            }
        if (maxX >= minX)
        {
            out->contentW = maxX - minX + 1;
            out->contentCx = (minX + maxX) / 2;
        }
        else
        {
            out->contentCx = frameW / 2;
        }
        out->contentH = (maxY >= minY) ? (maxY - minY + 1) : 0;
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
    load_sprite("assets/base_player.png", &sprBase[0], false);
    load_sprite("assets/base_enemy.png",  &sprBase[1], false);
    load_sprite("assets/cat_basic.png",   &sprCat[UNIT_CAT_BASIC],  true);
    load_sprite("assets/cat_tank.png",    &sprCat[UNIT_CAT_TANK],   true);
    load_sprite("assets/cat_ranged.png",  &sprCat[UNIT_CAT_RANGED], true);
    load_sprite("assets/cat_healer.png",  &sprCat[UNIT_CAT_HEALER], true);
    load_sprite("assets/cat_battle.png",  &sprCat[UNIT_CAT_BATTLE], true);
    load_sprite("assets/cat_slow.png",    &sprCat[UNIT_CAT_SLOW],   true);
    load_sprite("assets/cat_freeze.png",  &sprCat[UNIT_CAT_FREEZE], true);
    load_sprite("assets/cat_knock.png",   &sprCat[UNIT_CAT_KNOCK],  true);
    load_sprite("assets/cat_heavy.png",   &sprCat[UNIT_CAT_HEAVY],  true);
    load_sprite("assets/cat_aoe.png",     &sprCat[UNIT_CAT_AOE],    true);
    load_sprite("assets/cat_wind.png",    &sprCat[UNIT_CAT_WIND],   true);
    load_sprite("assets/cat_double.png",  &sprCat[UNIT_CAT_DOUBLE], true);
    load_sprite("assets/cat_enemy.png",   &sprCat[UNIT_ENEMY],      true);
    // 菁英（強敵）使用舊灰貓貼圖，與一般敵區分
    load_sprite("assets/cat_enemy_strong.png", &sprCat[UNIT_ENEMY_STRONG], true);

    // 身高正規化：以「最高的貓」為基準，其餘等比例放大到相同可見高度。
    // 取所有已載入貓咪貼圖的最大 contentH 當參考，個別縮放 = ref / 自身。
    int refH = 0;
    for (int i = 0; i < 14; i++)
        if (sprCat[i].ok && sprCat[i].contentH > refH)
            refH = sprCat[i].contentH;
    if (refH > 0)
        for (int i = 0; i < 14; i++)
            if (sprCat[i].ok && sprCat[i].contentH > 0)
                sprCat[i].normScale = (float)refH / (float)sprCat[i].contentH;
}

// 繪製單張貼圖：錨點為底部中心 (cx, bottomY)，dir=-1 水平翻轉。
// frameW/frameH 為單格尺寸（單位為 48x48 兩幀表，基地為整張圖）。
// mod 為整體調色（買不起的按鈕圖示用灰色等）。
static void draw_sprite(const Sprite *s, int frameW, int frameH, int frame,
                        float cx, float bottomY, float scale, int dir,
                        bool useTint, Color mod)
{
    if (!s->ok) return;
    scale *= s->normScale;   // 身高正規化（非貓貼圖 normScale=1，不受影響）
    float w = frameW * scale, h = frameH * scale;
    Rectangle src = { (float)(frame * frameW), 0, (float)frameW, (float)frameH };
    Texture2D t = (useTint && s->tint.id != 0) ? s->tint : s->tex;
    if (dir < 0)
        DrawTexturePro(t, src, (Rectangle){ cx + w / 2, bottomY - h, -w, h },
                       (Vector2){ 0, 0 }, 0.0f, mod);
    else
        DrawTexturePro(t, src, (Rectangle){ cx - w / 2, bottomY - h, w, h },
                       (Vector2){ 0, 0 }, 0.0f, mod);
}

// 依單位類型取得代表色
static Color unit_color(UnitType type)
{
    switch (type)
    {
        case UNIT_CAT_BASIC:  return (Color){ 240, 200, 120, 255 }; // 淺橘
        case UNIT_CAT_TANK:   return (Color){ 180, 120,  60, 255 }; // 深橘
        case UNIT_CAT_RANGED: return (Color){ 250, 230, 180, 255 }; // 奶白
        case UNIT_CAT_HEALER: return (Color){ 140, 225, 150, 255 }; // 補血綠
        case UNIT_CAT_BATTLE: return (Color){ 220,  80,  80, 255 }; // 紅色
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

// 繪製貓咪頭像（供選單／抽蛋／戰鬥退回使用）
// cx, cy: 頭像中心座標；size: 頭像直徑
// 像素貼圖優先（Y2K 美術，顯示使用者貓咪照片），無貼圖時退回幾何貓臉。
static void draw_cat_face(UnitType type, int cx, int cy, int size)
{
    if (type >= 0 && type < 14 && sprCat[type].ok)
    {
        float pscale = (float)size / 48.0f;   // 貼圖格 48px → size
        draw_sprite(&sprCat[type], 48, 48, 0,
                    (float)cx, (float)(cy + size / 2.0f), pscale, 1, false, WHITE);
        return;
    }

    Color c = unit_color(type);
    int r = size / 2;
    
    // 頭部（圓形）
    DrawCircle(cx, cy, r, c);
    DrawCircleLines(cx, cy, r, (Color){ 60, 40, 30, 255 });
    
    // 耳朵（兩個三角形）
    int earSize = r / 3;
    int earOffset = r - earSize / 2;
    // 左耳
    DrawTriangle(
        (Vector2){ cx - earOffset, cy - r + earSize },
        (Vector2){ cx - earOffset + earSize, cy - r + earSize },
        (Vector2){ cx - earOffset + earSize / 2, cy - r - earSize / 2 },
        c);
    DrawTriangleLines(
        (Vector2){ cx - earOffset, cy - r + earSize },
        (Vector2){ cx - earOffset + earSize, cy - r + earSize },
        (Vector2){ cx - earOffset + earSize / 2, cy - r - earSize / 2 },
        (Color){ 60, 40, 30, 255 });
    // 右耳
    DrawTriangle(
        (Vector2){ cx + earOffset - earSize, cy - r + earSize },
        (Vector2){ cx + earOffset, cy - r + earSize },
        (Vector2){ cx + earOffset - earSize / 2, cy - r - earSize / 2 },
        c);
    DrawTriangleLines(
        (Vector2){ cx + earOffset - earSize, cy - r + earSize },
        (Vector2){ cx + earOffset, cy - r + earSize },
        (Vector2){ cx + earOffset - earSize / 2, cy - r - earSize / 2 },
        (Color){ 60, 40, 30, 255 });
    
    // 眼睛（兩個橢圓）
    int eyeY = cy - r / 4;
    int eyeOffset = r / 3;
    int eyeW = r / 5, eyeH = r / 4;
    DrawEllipse(cx - eyeOffset, eyeY, eyeW, eyeH, (Color){ 40, 30, 20, 255 });
    DrawEllipse(cx + eyeOffset, eyeY, eyeW, eyeH, (Color){ 40, 30, 20, 255 });
    
    // 鼻子（倒三角形）
    int noseY = cy + r / 6;
    int noseSize = r / 6;
    DrawTriangle(
        (Vector2){ cx, noseY + noseSize },
        (Vector2){ cx - noseSize, noseY - noseSize / 2 },
        (Vector2){ cx + noseSize, noseY - noseSize / 2 },
        (Color){ 220, 120, 140, 255 });
    
    // 嘴巴（曲線）
    int mouthY = noseY + noseSize + 4;
    int mouthW = r / 3;
    DrawLineEx((Vector2){ cx - mouthW, mouthY }, (Vector2){ cx, mouthY + 6 }, 2.0f, (Color){ 60, 40, 30, 255 });
    DrawLineEx((Vector2){ cx, mouthY + 6 }, (Vector2){ cx + mouthW, mouthY }, 2.0f, (Color){ 60, 40, 30, 255 });
    
    // 鬍鬚（左右各兩條）
    int whiskerY = noseY;
    int whiskerLen = r / 2;
    for (int i = 0; i < 2; i++)
    {
        int yOff = (i == 0) ? -4 : 4;
        DrawLineEx((Vector2){ cx - r / 4, whiskerY + yOff },
                   (Vector2){ cx - r / 4 - whiskerLen, whiskerY + yOff * 1.5f },
                   1.5f, (Color){ 60, 40, 30, 255 });
        DrawLineEx((Vector2){ cx + r / 4, whiskerY + yOff },
                   (Vector2){ cx + r / 4 + whiskerLen, whiskerY + yOff * 1.5f },
                   1.5f, (Color){ 60, 40, 30, 255 });
    }
}

// 繪製單一單位（像素貼圖優先，無貼圖時退回幾何貓臉）＋ 血量條
// 所有貓統一 48px 身高；敵方強弱以行為標記（十字/尖刺/星星）區分。
static void draw_unit(const Unit *u)
{
    if (!u->alive) return;

    // 貓臉尺寸：所有貓（玩家＋敵方）統一 48px，身高一致。
    // 敵方tier的強弱改以顏色區分（enemy_color），不再縮小體型。
    int size = 48;

    // 像素貼圖優先：有對應貼圖時繪製像素貓（保留 Y2K 美術），
    // 否則退回幾何貓臉。貼圖以 48x48 格放大到 size。
    bool hasSprite = (u->type < 14) && sprCat[u->type].ok;
    if (hasSprite)
    {
        // 行走動畫：兩幀循環；攻擊時定格並套紅色調
        int frame = u->isAttacking ? 0
                  : (int)(GetTime() * 4.0f + u->x * 0.1f) % 2;
        float pscale = (float)size / 48.0f;   // 貼圖格 48px → size
        draw_sprite(&sprCat[u->type], 48, 48, frame,
                    u->x, u->y, pscale, u->direction, u->isAttacking, WHITE);
    }
    else
    {
        // 幾何貓臉（無貼圖時）
        int cx = (int)u->x;
        int cy = (int)(u->y - size / 2.0f);
        draw_cat_face(u->type, cx, cy, size);
    }

    // 身體矩形（用於血條、狀態效果、行為標記定位）
    Rectangle body = { u->x - size / 2.0f, u->y - size, (float)size, (float)size };
    int w = size, h = size;

    // 貓可見內容中心的 X（世界座標）：貼圖內容水平中心相對格心的偏移（翻轉時鏡像）。
    float cxOff = 0.0f;
    if (hasSprite && sprCat[u->type].contentW > 0)
        cxOff = (float)(sprCat[u->type].contentCx - 24) * (size / 48.0f)
              * (u->direction < 0 ? -1.0f : 1.0f);
    float contentX = u->x + cxOff;

    // 血條 X 錨點：敵方＝內容中心；玩家貓＝再往右偏移 48px。
    float anchorX = contentX;
    if (u->type != UNIT_ENEMY)
        anchorX += 48;

    // 敵方角色標記：補血→白色十字、突進→頭上尖刺、tier 標記→星星
    // （貼圖與色塊路徑都畫，讓敵方行為一眼可辨）
    if (u->type == UNIT_ENEMY)
    {
        if (u->behavior == BEHAVIOR_HEALER)
        {
            float cx = u->x, cy = body.y + h / 2.0f;
            DrawRectangle((int)(cx - 3), (int)(cy - 9), 6, 18, WHITE);
            DrawRectangle((int)(cx - 9), (int)(cy - 3), 18, 6, WHITE);
        }
        else if (u->behavior == BEHAVIOR_RUSHER)
        {
            Color spike = (Color){ 80, 20, 20, 255 };
            DrawTriangle((Vector2){ u->x - 10, body.y },
                         (Vector2){ u->x - 2, body.y },
                         (Vector2){ u->x - 6, body.y - 10 }, spike);
            DrawTriangle((Vector2){ u->x + 2, body.y },
                         (Vector2){ u->x + 10, body.y },
                         (Vector2){ u->x + 6, body.y - 10 }, spike);
        }
        
        // tier 星星標記：顯示在頭頂（tier0=0星, tier1=1星... tier4=4星）
        int stars = u->tier;
        if (stars > 0)
        {
            int starY = (int)body.y - 16;
            int totalW = stars * 10;
            int startX = (int)u->x - totalW / 2;
            for (int s = 0; s < stars; s++)
            {
                int sx = startX + s * 10;
                // 簡化星星：畫一個小菱形
                DrawRectangle(sx + 3, starY + 1, 4, 4, GOLD);
                DrawRectangle(sx + 2, starY + 2, 6, 2, GOLD);
                DrawRectangle(sx + 4, starY, 2, 6, GOLD);
            }
        }
    }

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

    // 血量條（置中在貓頭正上方；X 錨點與攻擊紅框共用 anchorX）
    float ratio = (float)u->hp / u->maxHp;
    if (ratio < 0.0f) ratio = 0.0f;
    int barW = 48;   // 血條寬度固定 48px（所有貓一致）
    int barH = 4;
    int bx = (int)(anchorX - barW / 2.0f);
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
        draw_sprite(s, 96, 144, 0, b->x, b->y, scale, 1, false, WHITE);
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

// 按鈕索引 -> 單位類型（取自本場 loadout；超出 loadoutCount 回傳 -1 代表空按鈕）
static int button_type(int i, const Game *g)
{
    if (i < g->loadoutCount) return (int)g->loadout[i];
    return -1;
}

// 單位類型 -> 中文名
static const char* unit_name(UnitType type)
{
    switch (type)
    {
        case UNIT_CAT_BASIC:  return "基本貓";
        case UNIT_CAT_TANK:   return "坦克貓";
        case UNIT_CAT_RANGED: return "遠程貓";
        case UNIT_CAT_HEALER: return "補血貓";
        case UNIT_CAT_BATTLE: return "戰鬥貓";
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

// 前向宣告：像素按鈕背景（定義於下方 8-bit helper 區）
static void pixel_button_bg(Rectangle r, Color base, Color light, Color dark,
                            bool hover, bool pressed);

// 繪製所有出擊按鈕（含買得起/買不起、滑鼠懸停狀態；空按鈕畫佔位）
static void draw_spawn_buttons(const Game *g)
{
    Vector2 mouse = GetMousePosition();
    bool playing = (g->state == STATE_PLAYING);

    for (int i = 0; i < NUM_SPAWN_BUTTONS; i++)
    {
        Rectangle r = spawn_button_rect(i);
        int type = button_type(i, g);

        // 空按鈕（loadout 不足 3 隻）：灰色佔位
        if (type < 0)
        {
            DrawRectangleRec(r, (Color){ 30, 30, 40, 180 });
            DrawRectangleLinesEx(r, 3, (Color){ 70, 70, 80, 255 });
            const char *empty = "-";
            int ew = measure_text(empty, 26);
            draw_text(empty, (int)(r.x + r.width/2 - ew/2), (int)(r.y + r.height/2 - 14), 26, GRAY);
            continue;
        }

        UnitType ut = (UnitType)type;
        int cost = unit_cost(ut);
        bool affordable = (g->money >= cost);
        bool hover = playing && CheckCollisionPointRec(mouse, r);
        bool enabled = playing && affordable;
        bool pressed = hover && enabled && IsMouseButtonDown(MOUSE_BUTTON_LEFT);

        // 背景：厚像素按鈕；深木底 + 貓咪代表色亮／深緣，買不起轉灰
        Color base, light, dark;
        if (affordable)
        {
            base  = (Color){ 62, 46, 36, 255 };
            light = ColorLerp(unit_color(ut), WHITE, 0.35f);
            dark  = ColorLerp(unit_color(ut), BLACK, 0.45f);
        }
        else
        {
            base  = (Color){ 90, 84, 80, 255 };
            light = (Color){ 130, 124, 118, 255 };
            dark  = (Color){ 56, 52, 48, 255 };
        }
        pixel_button_bg(r, base, light, dark, hover && enabled, pressed);

        // 貓咪圖示：像素貼圖優先（Y2K 美術），無貼圖時退回幾何貓臉
        int iconSize = 48;
        if (sprCat[ut].ok)
        {
            Color iconMod = affordable ? WHITE : (Color){ 130, 130, 145, 255 };
            draw_sprite(&sprCat[ut], 48, 48, 0,
                        r.x + 12 + iconSize / 2.0f,
                        r.y + (BUTTON_H - iconSize) / 2.0f + iconSize,
                        1.0f, 1, false, iconMod);
        }
        else
        {
            int iconSize2 = 42;
            int iconCx = (int)(r.x + 12 + iconSize2 / 2.0f);
            int iconCy = (int)(r.y + BUTTON_H / 2.0f);
            draw_cat_face(ut, iconCx, iconCy, iconSize2);
            // 買不起：疊加灰色半透明覆蓋，表示無法使用
            if (!affordable)
                DrawCircle(iconCx, iconCy, iconSize2 / 2.0f, (Color){ 90, 90, 90, 120 });
        }

        // 名稱
        draw_text(unit_name(ut), (int)(r.x + 64), (int)(r.y + 8), 20,
                  enabled ? (Color){ 242, 228, 196, 255 } : (Color){ 150, 144, 138, 255 });

        // 費用（名稱下方；買不起顯示紅色）
        char buf[32];
        snprintf(buf, sizeof(buf), "$%d", cost);
        Color costColor = affordable ? (Color){ 222, 176, 92, 255 }
                                     : (Color){ 220, 90, 90, 255 };
        draw_text(buf, (int)(r.x + 64), (int)(r.y + 30), 14, costColor);
    }

    // 「錢不夠！」提示：出擊被拒絕後短暫顯示在按鈕列上方置中
    if (g->denyTimer > 0.0f)
    {
        const char *msg = "錢不夠！";
        int tw = measure_text(msg, 22);
        int tx = (SCREEN_WIDTH - tw) / 2;
        int ty = (int)BUTTON_Y - 34;
        draw_text(msg, tx + 2, ty + 2, 22, (Color){ 26, 18, 14, 200 });
        draw_text(msg, tx, ty, 22, RED);
    }
}

// 公開給 main.c：判斷滑鼠點到哪個出擊按鈕，回傳對應 UnitType，無則 -1
int spawn_button_hit(float mx, float my, const Game *g)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < NUM_SPAWN_BUTTONS; i++)
    {
        if (CheckCollisionPointRec(p, spawn_button_rect(i)))
            return button_type(i, g);
    }
    return -1;
}

// ===== 8-bit 像素 UI helper =====
// 統一風格：階梯狀切角（無圓角）、整數座標、銳利邊緣、無漸層。

// 階梯角像素矩形：四角各切掉 step 像素，形成 8-bit 輪廓
static void pixel_rect(Rectangle r, Color c, int step)
{
    int x = (int)r.x, y = (int)r.y, w = (int)r.width, h = (int)r.height;
    if (step < 1) step = 1;
    DrawRectangle(x + step, y, w - 2 * step, h, c);
    DrawRectangle(x, y + step, w, h - 2 * step, c);
}

// 單個爪印：1 個大肉墊 + 3 趾（約 18x18 像素）
static void draw_paw(int x, int y, Color c)
{
    DrawRectangle(x, y + 6, 16, 12, c);
    DrawRectangle(x - 2, y - 2, 6, 6, c);
    DrawRectangle(x + 6, y - 6, 6, 6, c);
    DrawRectangle(x + 14, y - 2, 6, 6, c);
}

// 深咖啡像素背景：底色 + 稀疏低對比爪印（固定位置，不會閃爍）
static void draw_pixel_bg(void)
{
    ClearBackground((Color){ 40, 30, 26, 255 });
    Color paw = (Color){ 51, 39, 33, 255 };
    static const int pts[][2] = {
        { 90, 590 }, { 230, 110 }, { 380, 630 }, { 540, 80 },
        { 720, 610 }, { 880, 130 }, { 1010, 540 }, { 1160, 190 },
        { 1210, 620 }, { 60, 280 }, { 640, 340 }, { 1090, 380 },
    };
    for (int i = 0; i < (int)(sizeof(pts) / sizeof(pts[0])); i++)
        draw_paw(pts[i][0], pts[i][1], paw);
}

// 像素面板：厚木Gold框 + 奶油底板（供中央面板／模態視窗使用）
static void pixel_panel(Rectangle r, Color frame, Color frameHi, Color base)
{
    pixel_rect(r, frame, 4);
    DrawRectangle((int)r.x + 4, (int)r.y, (int)r.width - 8, 3, frameHi); // 框上緣亮邊
    Rectangle inner = { r.x + 6, r.y + 6, r.width - 12, r.height - 12 };
    pixel_rect(inner, base, 3);
}

// 像素牌匾（資源徽章）：深木底 + 金邊 + 像素圖示 + 文字
// iconType: 0=貓罐頭（罐子）, 1=經驗值（星星）
static void pixel_plaque(Rectangle r, const char *text, int fontSize, Color textColor, int iconType)
{
    pixel_rect(r, (Color){ 26, 18, 14, 255 }, 3);                       // 深色外框
    Rectangle inner = { r.x + 3, r.y + 3, r.width - 6, r.height - 6 };
    pixel_rect(inner, (Color){ 62, 46, 36, 255 }, 2);                   // 深木底
    DrawRectangle((int)r.x + 3, (int)r.y + 3, (int)r.width - 6, 2,
                  (Color){ 222, 176, 92, 255 });                        // 金色上緣
    // 圖示（16x16，左側垂直置中）
    int ix = (int)r.x + 12;
    int iy = (int)r.y + ((int)r.height - 16) / 2;
    if (iconType == 0)
    {
        DrawRectangle(ix, iy, 16, 3, (Color){ 170, 170, 180, 255 });      // 罐蓋
        DrawRectangle(ix + 1, iy + 3, 14, 13, (Color){ 205, 205, 215, 255 }); // 罐身
        DrawRectangle(ix + 1, iy + 7, 14, 5, (Color){ 222, 120, 80, 255 });   // 標籤
    }
    else
    {
        Color star = (Color){ 240, 200, 90, 255 };
        DrawRectangle(ix + 6, iy, 4, 16, star);     // 直線
        DrawRectangle(ix, iy + 6, 16, 4, star);     // 橫線
        DrawRectangle(ix + 2, iy + 2, 3, 3, star);
        DrawRectangle(ix + 11, iy + 2, 3, 3, star);
        DrawRectangle(ix + 2, iy + 11, 3, 3, star);
        DrawRectangle(ix + 11, iy + 11, 3, 3, star);
    }
    // 文字
    draw_text(text, (int)r.x + 36, (int)r.y + ((int)r.height - fontSize) / 2 - 2,
              fontSize, textColor);
}

// 厚像素按鈕背景（無文字）：供出擊按鈕等自訂內容的按鈕使用。
// 亮上緣 + 厚深下緣；懸停提亮；按下整體下移 3px、下緣變薄。
// 只影響視覺，命中矩形不變（hit-test 無需更動）。
static void pixel_button_bg(Rectangle r, Color base, Color light, Color dark,
                            bool hover, bool pressed)
{
    int dy = pressed ? 3 : 0;
    int x = (int)r.x, y = (int)r.y + dy;
    int w = (int)r.width, h = (int)r.height - dy;
    Color b = hover ? ColorLerp(base, WHITE, 0.18f) : base;

    pixel_rect((Rectangle){ (float)x, (float)y, (float)w, (float)h },
               (Color){ 26, 18, 14, 255 }, 4);                          // 深色外框
    pixel_rect((Rectangle){ (float)(x + 4), (float)(y + 4), (float)(w - 8), (float)(h - 8) },
               b, 3);                                                   // 主體
    DrawRectangle(x + 7, y + 4, w - 14, 4, light);                      // 上亮緣
    int botH = pressed ? 5 : 9;
    DrawRectangle(x + 7, y + h - 4 - botH, w - 14, botH, dark);         // 下厚深緣
}

// 厚像素按鈕（含文字）：背景 + 置中文字（1px 深影增加可讀性）
static void pixel_button(Rectangle r, const char *text, int fontSize,
                         Color base, Color light, Color dark, bool hover, bool pressed)
{
    pixel_button_bg(r, base, light, dark, hover, pressed);
    int dy = pressed ? 3 : 0;
    int x = (int)r.x, y = (int)r.y + dy;
    int w = (int)r.width, h = (int)r.height - dy;
    int tw = measure_text(text, fontSize);
    int tx = x + (w - tw) / 2;
    int ty = y + (h - fontSize) / 2 - 2;
    draw_text(text, tx + 2, ty + 2, fontSize, (Color){ 26, 18, 14, 200 });
    draw_text(text, tx, ty, fontSize, WHITE);
}

// 小像素按鈕（卡片內小按鈕用）：更細的框與緣
static void pixel_button_s(Rectangle r, const char *text, int fontSize,
                           Color base, Color light, Color dark, bool hover, bool pressed)
{
    int dy = pressed ? 2 : 0;
    int x = (int)r.x, y = (int)r.y + dy;
    int w = (int)r.width, h = (int)r.height - dy;
    Color b = hover ? ColorLerp(base, WHITE, 0.18f) : base;
    pixel_rect((Rectangle){ (float)x, (float)y, (float)w, (float)h }, (Color){ 26, 18, 14, 255 }, 2);
    pixel_rect((Rectangle){ (float)(x + 2), (float)(y + 2), (float)(w - 4), (float)(h - 4) }, b, 2);
    DrawRectangle(x + 4, y + 2, w - 8, 2, light);
    int botH = pressed ? 3 : 4;
    DrawRectangle(x + 4, y + h - 2 - botH, w - 8, botH, dark);
    int tw = measure_text(text, fontSize);
    int tx = x + (w - tw) / 2;
    int ty = y + (h - fontSize) / 2 - 1;
    draw_text(text, tx, ty, fontSize, WHITE);
}

// ===== 主選單 =====

#define MAIN_BTN_W 440
#define MAIN_BTN_H 80
#define MAIN_BTN_GAP 20
#define MAIN_BTN_Y0 280.0f
#define MAIN_BTN_COUNT 3   // 選擇角色 / 開始遊戲 / 貓咪抽蛋

// 第 i 個主選單按鈕矩形（0=選擇角色, 1=開始遊戲, 2=貓咪抽蛋）
static Rectangle main_button_rect(int i)
{
    float y = MAIN_BTN_Y0 + i * (MAIN_BTN_H + MAIN_BTN_GAP);
    float x = (SCREEN_WIDTH - MAIN_BTN_W) / 2.0f;
    Rectangle r = { x, y, (float)MAIN_BTN_W, (float)MAIN_BTN_H };
    return r;
}

// ===== 角色選擇畫面 =====

#define CAT_CARD_W 200
#define CAT_CARD_H 145
#define CAT_CARD_GAP 16
#define CAT_CARD_GAP_Y 14
#define CAT_CARD_COLS 4
#define CAT_CARD_Y 140.0f
#define DONE_BTN_W 300
#define DONE_BTN_H 64
#define DONE_BTN_Y 616.0f
// 升級按鈕（卡片底部）
#define UPG_BTN_W 160
#define UPG_BTN_H 26

// 第 i 張貓咪卡片矩形（4 欄 × 3 列，水平置中排列；scrollY=捲動偏移）
static Rectangle cat_card_rect(int i, float scrollY)
{
    int col = i % CAT_CARD_COLS;
    int row = i / CAT_CARD_COLS;
    float totalW = CAT_CARD_COLS * CAT_CARD_W + (CAT_CARD_COLS - 1) * CAT_CARD_GAP;
    float startX = (SCREEN_WIDTH - totalW) / 2.0f;
    float x = startX + col * (CAT_CARD_W + CAT_CARD_GAP);
    float y = (float)CAT_CARD_Y + row * (CAT_CARD_H + CAT_CARD_GAP_Y) + scrollY;
    Rectangle r = { x, y, (float)CAT_CARD_W, (float)CAT_CARD_H };
    return r;
}

// 第 i 張卡片底部的升級按鈕矩形（水平置中於卡片內）
static Rectangle cat_card_upgrade_rect(int i, float scrollY)
{
    Rectangle c = cat_card_rect(i, scrollY);
    Rectangle r = {
        c.x + (CAT_CARD_W - UPG_BTN_W) / 2.0f,
        c.y + CAT_CARD_H - UPG_BTN_H - 8.0f,
        (float)UPG_BTN_W, (float)UPG_BTN_H
    };
    return r;
}

// 角色選擇：滑鼠滾輪捲動卡片陣列。內容未超出可見範圍時捲動量維持 0。
float menu_cat_scroll(float cur, float wheel)
{
    int rows = (NUM_PLAYER_CATS + CAT_CARD_COLS - 1) / CAT_CARD_COLS;
    float gridBottom = (float)CAT_CARD_Y + (rows - 1) * (CAT_CARD_H + CAT_CARD_GAP_Y) + CAT_CARD_H;
    float maxUp = gridBottom - (DONE_BTN_Y - 10.0f); // 陣列最多可上推的距離
    if (maxUp < 0) maxUp = 0;
    float s = cur - wheel * 40.0f; // 滾輪上＝內容往上移
    if (s > 0) s = 0;
    if (s < -maxUp) s = -maxUp;
    return s;
}

// 「完成」按鈕矩形
static Rectangle done_button_rect(void)
{
    Rectangle r = { (SCREEN_WIDTH - DONE_BTN_W) / 2.0f, (float)DONE_BTN_Y,
                    (float)DONE_BTN_W, (float)DONE_BTN_H };
    return r;
}

// ===== 角色選擇：詳細面板（點擊卡片開啟的模態視窗） =====

#define DETAIL_PANEL_W 800
#define DETAIL_PANEL_H 424
#define DETAIL_PANEL_Y 118
#define TEAM_BTN_W 300
#define TEAM_BTN_H 58

// 詳細面板矩形（水平置中）
static Rectangle detail_panel_rect(void)
{
    return (Rectangle){ (SCREEN_WIDTH - DETAIL_PANEL_W) / 2.0f, (float)DETAIL_PANEL_Y,
                        (float)DETAIL_PANEL_W, (float)DETAIL_PANEL_H };
}

// 「加入／退出隊伍」按鈕矩形（面板底部）
static Rectangle team_button_rect(void)
{
    Rectangle p = detail_panel_rect();
    return (Rectangle){ p.x + (p.width - TEAM_BTN_W) / 2.0f,
                        p.y + p.height - TEAM_BTN_H - 22.0f,
                        (float)TEAM_BTN_W, (float)TEAM_BTN_H };
}

// 詳細面板右上角像素關閉按鈕矩形
static Rectangle detail_close_rect(void)
{
    Rectangle p = detail_panel_rect();
    return (Rectangle){ p.x + p.width - 46, p.y + 12, 34, 34 };
}

// ===== 關卡（難度）選擇畫面：輪播式選關（左右箭頭切換） =====

#define DIFF_CARD_W   720
#define DIFF_CARD_H   330
#define DIFF_CARD_Y   150
#define DIFF_ARROW_W  96
#define DIFF_ARROW_H  150
#define DIFF_START_W  400
#define DIFF_START_H  84
#define DIFF_BACK_W   240
#define DIFF_BACK_H   64

// 中央大卡片矩形（顯示目前選到的難度）
static Rectangle diff_card_rect(void)
{
    return (Rectangle){ (SCREEN_WIDTH - DIFF_CARD_W) / 2.0f, (float)DIFF_CARD_Y,
                        (float)DIFF_CARD_W, (float)DIFF_CARD_H };
}

// 左右箭頭按鈕矩形（side: 0=左, 1=右），垂直置中於卡片
static Rectangle diff_arrow_rect(int side)
{
    Rectangle card = diff_card_rect();
    const float gap = 36;
    float x = (side == 0) ? card.x - gap - DIFF_ARROW_W
                          : card.x + card.width + gap;
    float y = card.y + (card.height - DIFF_ARROW_H) / 2.0f;
    return (Rectangle){ x, y, (float)DIFF_ARROW_W, (float)DIFF_ARROW_H };
}

// 「開始遊戲」按鈕矩形（卡片下方）
static Rectangle diff_start_rect(void)
{
    Rectangle card = diff_card_rect();
    return (Rectangle){ (SCREEN_WIDTH - DIFF_START_W) / 2.0f,
                        card.y + card.height + 30, (float)DIFF_START_W, (float)DIFF_START_H };
}

// 「回主選單」按鈕矩形（畫面底部）
static Rectangle diff_back_rect(void)
{
    return (Rectangle){ (SCREEN_WIDTH - DIFF_BACK_W) / 2.0f, SCREEN_HEIGHT - 96,
                        (float)DIFF_BACK_W, (float)DIFF_BACK_H };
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

// 繪製主選單畫面（8-bit 風格：深咖啡背景 + 厚像素按鈕 + 資源牌匾）
static void draw_menu_plaques(const Game *g);
static void draw_menu(const Game *g)
{
    Vector2 mouse = GetMousePosition();
    bool lmb = IsMouseButtonDown(MOUSE_BUTTON_LEFT);

    // 標題：深影 + 奶油色主體
    const char *title = "貓咪大戰爭";
    int tw = measure_text(title, 64);
    int tx = (SCREEN_WIDTH - tw) / 2;
    draw_text(title, tx + 3, 123, 64, (Color){ 18, 12, 10, 255 });
    draw_text(title, tx, 120, 64, (Color){ 242, 228, 196, 255 });

    // 副標題
    const char *sub = "挑好貓咪、選個關卡，出發！";
    int sw = measure_text(sub, 24);
    draw_text(sub, (SCREEN_WIDTH - sw) / 2, 232, 24, (Color){ 190, 164, 126, 255 });

    // 三顆大按鈕：選擇角色（綠）／開始遊戲（金）／貓咪抽蛋（紫）
    const char *labels[MAIN_BTN_COUNT] = { "選擇角色", "開始遊戲", "貓咪抽蛋" };
    Color bases[MAIN_BTN_COUNT] = {
        { 96, 170, 88, 255 },   // 綠
        { 222, 176, 92, 255 },  // 金
        { 150, 96, 190, 255 },  // 紫
    };
    Color lights[MAIN_BTN_COUNT] = {
        { 156, 216, 132, 255 },
        { 250, 216, 136, 255 },
        { 198, 150, 232, 255 },
    };
    Color darks[MAIN_BTN_COUNT] = {
        { 46, 96, 44, 255 },
        { 140, 96, 36, 255 },
        { 88, 50, 118, 255 },
    };
    for (int i = 0; i < MAIN_BTN_COUNT; i++)
    {
        Rectangle r = main_button_rect(i);
        bool hover = CheckCollisionPointRec(mouse, r);
        bool pressed = hover && lmb;
        pixel_button(r, labels[i], 34, bases[i], lights[i], darks[i], hover, pressed);
    }

    // 資源徽章（左上角）：貓罐頭 + 經驗值像素牌匾
    draw_menu_plaques(g);
}

// 左上角資源像素牌匾（各選單畫面共用）
static void draw_menu_plaques(const Game *g)
{
    char buf[64];
    snprintf(buf, sizeof(buf), "貓罐頭: %d", g->tokens);
    pixel_plaque((Rectangle){ 16, 14, 224, 42 }, buf, 20, GOLD, 0);
    snprintf(buf, sizeof(buf), "經驗值: %d", g->exp);
    pixel_plaque((Rectangle){ 16, 64, 224, 42 }, buf, 20, (Color){ 120, 220, 190, 255 }, 1);
}

// ===== 角色選擇：詳細面板 =====

// 繪製一行數值：左側標籤、右側數值（右對齊）
static void draw_stat_row(float x, float y, float w, const char *label, const char *value)
{
    draw_text(label, (int)x, (int)y, 19, (Color){ 110, 85, 60, 255 });
    int vw = measure_text(value, 19);
    draw_text(value, (int)(x + w - vw), (int)y, 19, (Color){ 60, 40, 25, 255 });
}

// 繪製貓咪詳細面板（模態）：貓臉＋名稱＋屬性數值＋特殊技能＋加入／退出隊伍按鈕。
// 由 g->catDetail 控制開關（>=0 時顯示對應索引的貓）。
static void draw_cat_detail(const Game *g)
{
    int idx = g->catDetail;
    if (idx < 0 || idx >= NUM_PLAYER_CATS) return;
    UnitType ct = (UnitType)idx;
    Unit st = unit_stats_preview(ct);
    bool unlocked = g->catUnlocked[idx];
    bool picked = g->catPicked[idx];
    Vector2 mouse = GetMousePosition();

    // 半透明背景（壓暗後方的卡片陣列）
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){ 20, 14, 10, 170 });

    Rectangle p = detail_panel_rect();
    pixel_panel(p, (Color){ 150, 100, 50, 255 }, (Color){ 222, 176, 92, 255 },
                (Color){ 242, 228, 196, 255 });

    // 右上角像素關閉按鈕（方形＋×）
    {
        Rectangle cb = detail_close_rect();
        bool cbHover = CheckCollisionPointRec(mouse, cb);
        pixel_rect(cb, (Color){ 26, 18, 14, 255 }, 3);
        pixel_rect((Rectangle){ cb.x + 3, cb.y + 3, cb.width - 6, cb.height - 6 },
                   cbHover ? (Color){ 240, 150, 120, 255 } : (Color){ 200, 90, 70, 255 }, 2);
        DrawLine((int)cb.x + 11, (int)cb.y + 11, (int)cb.x + 23, (int)cb.y + 23, WHITE);
        DrawLine((int)cb.x + 23, (int)cb.y + 11, (int)cb.x + 11, (int)cb.y + 23, WHITE);
    }

    // --- 左欄：貓臉＋名稱＋費用 ---
    int faceCx = (int)(p.x + 165);
    int faceCy = (int)(p.y + 140);
    draw_cat_face(ct, faceCx, faceCy, 160);
    if (!unlocked)
    {
        // 未解鎖：臉上加暗色遮罩（頭部圓＋耳朵的範圍）
        DrawRectangle(faceCx - 82, faceCy - 96, 164, 180, (Color){ 20, 20, 30, 170 });
    }
    const char *name = unit_name(ct);
    int nw = measure_text(name, 30);
    draw_text(name, faceCx - nw / 2, (int)(p.y + 245), 30, (Color){ 60, 40, 25, 255 });

    char buf[64];
    snprintf(buf, sizeof(buf), "費用 %d", st.cost);
    int cw2 = measure_text(buf, 20);
    draw_text(buf, faceCx - cw2 / 2, (int)(p.y + 290), 20, (Color){ 150, 100, 40, 255 });

    // --- 右欄：屬性數值 ---
    float rx = p.x + 320;          // 右欄起始 x
    float rw = p.width - 352;      // 右欄寬度
    draw_text("屬性", (int)rx, (int)(p.y + 22), 21, (Color){ 120, 85, 50, 255 });

    float sy = p.y + 56;           // 數值列起始 y
    const float rowH = 30;
    snprintf(buf, sizeof(buf), "%d", st.maxHp);
    draw_stat_row(rx, sy,               rw, "血量", buf);
    snprintf(buf, sizeof(buf), "%d", st.attack);
    draw_stat_row(rx, sy + rowH,        rw, "攻擊", buf);
    snprintf(buf, sizeof(buf), "%.0f", st.speed);
    draw_stat_row(rx, sy + rowH * 2,    rw, "速度", buf);
    snprintf(buf, sizeof(buf), "%.0f", st.range);
    draw_stat_row(rx, sy + rowH * 3,    rw, "射程", buf);
    snprintf(buf, sizeof(buf), "%.1f 秒", st.cooldown);
    draw_stat_row(rx, sy + rowH * 4,    rw, "間隔", buf);

    // --- 右欄：特殊技能 ---
    float ky = sy + rowH * 5 + 14;
    draw_text("特殊技能", (int)rx, (int)ky, 21, (Color){ 120, 85, 50, 255 });
    ky += 32;
    int skillCount = 0;
    if (st.slowChance > 0.0f)
    {
        snprintf(buf, sizeof(buf), "緩速：%d%% 機率，持續 %.0f 秒",
                 (int)(st.slowChance * 100.0f), st.slowDuration);
        draw_text(buf, (int)rx, (int)ky, 18, (Color){ 60, 110, 170, 255 });
        ky += 26; skillCount++;
    }
    if (st.freezeChance > 0.0f)
    {
        snprintf(buf, sizeof(buf), "暫停：%d%% 機率，持續 %.0f 秒",
                 (int)(st.freezeChance * 100.0f), st.freezeDuration);
        draw_text(buf, (int)rx, (int)ky, 18, (Color){ 110, 80, 180, 255 });
        ky += 26; skillCount++;
    }
    if (st.knockChance > 0.0f)
    {
        snprintf(buf, sizeof(buf), "擊飛：%d%% 機率，擊飛距離 100",
                 (int)(st.knockChance * 100.0f));
        draw_text(buf, (int)rx, (int)ky, 18, (Color){ 170, 100, 40, 255 });
        ky += 26; skillCount++;
    }
    if (st.isAoe)
    {
        draw_text("範圍傷害：一次攻擊範圍內所有敵人", (int)rx, (int)ky, 18,
                  (Color){ 180, 70, 60, 255 });
        ky += 26; skillCount++;
    }
    if (st.hit2Delay > 0.0f)
    {
        snprintf(buf, sizeof(buf), "連擊：%.2f 秒後追加第 2 段攻擊", st.hit2Delay);
        draw_text(buf, (int)rx, (int)ky, 18, (Color){ 60, 130, 70, 255 });
        ky += 26; skillCount++;
    }
    if (st.healPower > 0)
    {
        snprintf(buf, sizeof(buf), "治療：每次回復友軍 %d 點生命", st.healPower);
        draw_text(buf, (int)rx, (int)ky, 18, (Color){ 50, 140, 90, 255 });
        ky += 26; skillCount++;
    }
    if (skillCount == 0)
        draw_text("特殊技能：無", (int)rx, (int)ky, 18, (Color){ 130, 110, 90, 255 });

    // --- 底部：加入／退出隊伍按鈕 ---
    Rectangle tb = team_button_rect();
    if (!unlocked)
    {
        // 未解鎖：灰木禁用狀態
        pixel_rect(tb, (Color){ 90, 80, 70, 255 }, 3);
        pixel_rect((Rectangle){ tb.x + 3, tb.y + 3, tb.width - 6, tb.height - 6 },
                   (Color){ 150, 140, 125, 255 }, 2);
        const char *lockTxt = "未解鎖";
        int lw3 = measure_text(lockTxt, 24);
        draw_text(lockTxt, (int)(tb.x + tb.width / 2 - lw3 / 2),
                  (int)(tb.y + tb.height / 2 - font_size_scaled(24) / 2), 24,
                  (Color){ 90, 80, 70, 255 });
    }
    else
    {
        const char *txt = picked ? "退出隊伍" : "加入隊伍";
        bool tbHover = CheckCollisionPointRec(mouse, tb);
        bool tbPressed = tbHover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        if (picked)
            pixel_button_s(tb, txt, 26, (Color){ 200, 90, 70, 255 },
                           (Color){ 240, 150, 120, 255 }, (Color){ 120, 45, 35, 255 },
                           tbHover, tbPressed);
        else
            pixel_button_s(tb, txt, 26, (Color){ 96, 170, 88, 255 },
                           (Color){ 156, 216, 132, 255 }, (Color){ 46, 96, 44, 255 },
                           tbHover, tbPressed);
    }
}

// 繪製角色選擇畫面（挑最多 10 隻貓 + 完成按鈕）
static void draw_cat_select(const Game *g)
{
    Vector2 mouse = GetMousePosition();

    // 標題：深影 + 奶油色
    const char *title = "角色選擇";
    int tw = measure_text(title, 44);
    draw_text(title, (SCREEN_WIDTH - tw) / 2 + 2, 42, 44, (Color){ 18, 12, 10, 255 });
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 40, 44, (Color){ 242, 228, 196, 255 });

    // 說明 + 目前選取數量（同一行，避免垂直空間不足互相重疊）
    const char *label = "最多選 5 隻出擊貓咪";
    int lw = measure_text(label, 22);

    int picked = 0;
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
        if (g->catPicked[i]) picked++;

    char countBuf[32];
    snprintf(countBuf, sizeof(countBuf), "已選 %d / %d", picked, NUM_SPAWN_BUTTONS);
    int cw = measure_text(countBuf, 20);
    Color countColor = (picked >= NUM_SPAWN_BUTTONS)
                     ? (Color){ 240, 170, 80, 255 }    // 已滿：橘
                     : (Color){ 140, 200, 250, 255 };  // 未滿：亮藍

    int gap = 28;
    int startX = (SCREEN_WIDTH - (lw + gap + cw)) / 2;
    draw_text(label, startX, 96, 22, (Color){ 190, 164, 126, 255 });
    draw_text(countBuf, startX + lw + gap, 98, 20, countColor);

    // 貓咪卡片
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
    {
        UnitType ct = (UnitType)i;
        Rectangle r = cat_card_rect(i, g->catScroll);
        bool isPicked = g->catPicked[i];
        bool unlocked = g->catUnlocked[i];
        bool hover = CheckCollisionPointRec(mouse, r);

        // 未解鎖：整片灰暗，只顯示「尚未解鎖」
        if (!unlocked)
        {
            pixel_rect(r, (Color){ 70, 60, 52, 255 }, 3);
            pixel_rect((Rectangle){ r.x + 3, r.y + 3, r.width - 6, r.height - 6 },
                       (Color){ 44, 38, 34, 255 }, 2);
            const char *lock = "尚未解鎖";
            int lw2 = measure_text(lock, 22);
            draw_text(lock, (int)(r.x + CAT_CARD_W / 2 - lw2 / 2),
                      (int)(r.y + CAT_CARD_H / 2 - font_size_scaled(22) / 2), 22,
                      (Color){ 150, 130, 110, 255 });
            continue;
        }

        // 卡片底：已選偏綠、懸停提亮（階梯切角像素框）
        Color frame = isPicked ? (Color){ 46, 96, 44, 255 } : (Color){ 150, 100, 50, 255 };
        Color bg = isPicked ? (Color){ 214, 232, 196, 255 } : (Color){ 242, 228, 196, 255 };
        if (hover)
        {
            frame = isPicked ? (Color){ 70, 130, 62, 255 } : (Color){ 190, 130, 66, 255 };
            bg = ColorLerp(bg, WHITE, 0.12f);
        }
        pixel_rect(r, frame, 3);
        pixel_rect((Rectangle){ r.x + 3, r.y + 3, r.width - 6, r.height - 6 }, bg, 2);

        // 貓臉圖示（上方置中，直徑 44px）
        {
            int faceSize = 44;
            int faceCx = (int)(r.x + CAT_CARD_W / 2.0f);
            int faceCy = (int)(r.y + 6 + faceSize / 2.0f);
            draw_cat_face(ct, faceCx, faceCy, faceSize);
        }

        // 名稱
        const char *name = unit_name(ct);
        int nw = measure_text(name, 22);
        draw_text(name, (int)(r.x + CAT_CARD_W / 2 - nw / 2), (int)(r.y + 52), 22,
                  (Color){ 60, 40, 25, 255 });

        // 等級＋費用（已選時只顯示「已選」）
        int lv = g->catLevel[i];
        if (lv < 1) lv = 1;  // 防呆：存檔異常時至少顯示 1 級
        if (isPicked)
        {
            const char *p = "已選";
            int pw = measure_text(p, 16);
            draw_text(p, (int)(r.x + CAT_CARD_W / 2 - pw / 2), (int)(r.y + 80), 16,
                      (Color){ 46, 96, 44, 255 });
        }
        else
        {
            char buf[32];
            snprintf(buf, sizeof(buf), "Lv %d  費用 %d", lv, unit_cost(ct));
            int bw = measure_text(buf, 16);
            draw_text(buf, (int)(r.x + CAT_CARD_W / 2 - bw / 2), (int)(r.y + 80), 16,
                      (Color){ 150, 100, 40, 255 });
        }

        // 升級按鈕（卡片底部；升級已合併到角色選擇畫面）
        bool maxed = (lv >= CAT_MAX_LEVEL);
        int upgCost = game_cat_upgrade_cost(g, i);
        bool afford = (g->exp >= upgCost);
        Rectangle ur = cat_card_upgrade_rect(i, g->catScroll);
        bool uHover = CheckCollisionPointRec(mouse, ur);
        bool uPressed = uHover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        if (maxed)
            pixel_button_s(ur, "已滿級", 16, (Color){ 190, 140, 60, 255 },
                           (Color){ 235, 190, 100, 255 }, (Color){ 110, 75, 25, 255 },
                           uHover, uPressed);
        else if (afford)
        {
            char upgBuf[32];
            snprintf(upgBuf, sizeof(upgBuf), "升級 %d 經驗", upgCost);
            pixel_button_s(ur, upgBuf, 16, (Color){ 96, 170, 88, 255 },
                           (Color){ 156, 216, 132, 255 }, (Color){ 46, 96, 44, 255 },
                           uHover, uPressed);
        }
        else
        {
            char upgBuf[32];
            snprintf(upgBuf, sizeof(upgBuf), "升級 %d 經驗", upgCost);
            pixel_button_s(ur, upgBuf, 16, (Color){ 170, 80, 70, 255 },
                           (Color){ 220, 130, 110, 255 }, (Color){ 95, 38, 32, 255 },
                           uHover, uPressed);
        }
    }

    // 完成按鈕（回主選單）
    Rectangle dr = done_button_rect();
    bool doneHover = CheckCollisionPointRec(mouse, dr);
    bool donePressed = doneHover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    pixel_button(dr, "完成", 28, (Color){ 96, 170, 88, 255 },
                 (Color){ 156, 216, 132, 255 }, (Color){ 46, 96, 44, 255 },
                 doneHover, donePressed);

    // 提示（放在完成按鈕左側）
    const char *hint = "點擊卡片查看詳情";
    draw_text(hint, 60, (int)(DONE_BTN_Y + (DONE_BTN_H - 18) / 2), 18,
              (Color){ 190, 164, 126, 255 });

    // 詳細面板（模態覆蓋在卡片陣列之上）
    if (g->catDetail >= 0)
        draw_cat_detail(g);
}

// 繪製關卡（難度）選擇畫面：中央大卡片 + 左右箭頭切換 + 開始／上一頁按鈕
static void draw_difficulty(const Game *g)
{
    Vector2 mouse = GetMousePosition();
    Difficulty d = g->menuDiff;
    Color accent = difficulty_color(d);

    // 標題：深影 + 奶油色
    const char *title = "關卡選擇";
    int tw = measure_text(title, 48);
    draw_text(title, (SCREEN_WIDTH - tw) / 2 + 2, 42, 48, (Color){ 18, 12, 10, 255 });
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 40, 48, (Color){ 242, 228, 196, 255 });

    // 操作提示
    const char *hint = "用左右箭頭切換關卡";
    int hw = measure_text(hint, 22);
    draw_text(hint, (SCREEN_WIDTH - hw) / 2, 104, 22, (Color){ 190, 164, 126, 255 });

    // 中央大卡片：木框（上緣用難度代表色）＋奶油底板
    Rectangle card = diff_card_rect();
    pixel_panel(card, (Color){ 150, 100, 50, 255 }, accent,
                (Color){ 242, 228, 196, 255 });

    // 難度名稱（大字，深影＋代表色）
    const char *name = difficulty_name(d);
    int nw = measure_text(name, 64);
    draw_text(name, (int)(card.x + card.width / 2 - nw / 2) + 2, (int)(card.y + 38), 64,
              (Color){ 26, 18, 14, 200 });
    draw_text(name, (int)(card.x + card.width / 2 - nw / 2), (int)(card.y + 36), 64, accent);

    // 描述（大字）
    const char *desc = difficulty_desc(d);
    int dw2 = measure_text(desc, 30);
    draw_text(desc, (int)(card.x + card.width / 2 - dw2 / 2), (int)(card.y + 142), 30,
              (Color){ 60, 40, 25, 255 });

    // 敵人預覽（大字）
    char preview[128];
    difficulty_enemy_preview(d, preview, sizeof(preview));
    int pw = measure_text(preview, 26);
    draw_text(preview, (int)(card.x + card.width / 2 - pw / 2), (int)(card.y + 198), 26,
              (Color){ 90, 110, 150, 255 });

    // 位置指示（例如 2 / 5）
    char posBuf[16];
    snprintf(posBuf, sizeof(posBuf), "%d / %d", d + 1, NUM_DIFFICULTIES);
    int pw2 = measure_text(posBuf, 24);
    draw_text(posBuf, (int)(card.x + card.width / 2 - pw2 / 2), (int)(card.y + 262), 24,
              (Color){ 130, 110, 90, 255 });

    // 掉落預覽（貓罐頭、經驗值、低機率貓咪）
    int tokens = game_token_reward(d);
    int exp = game_exp_reward(d);
    char rewardBuf[64];
    snprintf(rewardBuf, sizeof(rewardBuf), "掉落預覽：%d 罐頭、%d 經驗、5%% 機率掉貓", tokens, exp);
    int rw = measure_text(rewardBuf, 20);
    draw_text(rewardBuf, (int)(card.x + card.width / 2 - rw / 2), (int)(card.y + 300), 20,
              (Color){ 150, 100, 40, 255 });

    // 左右箭頭按鈕（像素方塊＋三角形，懸停提亮）
    for (int side = 0; side < 2; side++)
    {
        Rectangle ar = diff_arrow_rect(side);
        bool hover = CheckCollisionPointRec(mouse, ar);
        pixel_rect(ar, (Color){ 26, 18, 14, 255 }, 3);
        Color abg = hover ? ColorLerp((Color){ 150, 100, 50, 255 }, WHITE, 0.18f)
                          : (Color){ 150, 100, 50, 255 };
        pixel_rect((Rectangle){ ar.x + 3, ar.y + 3, ar.width - 6, ar.height - 6 }, abg, 2);
        DrawRectangle((int)ar.x + 3, (int)ar.y + 3, (int)ar.width - 6, 2,
                      (Color){ 222, 176, 92, 255 });
        Color tri = hover ? WHITE : (Color){ 242, 228, 196, 255 };
        if (side == 0)
        {
            // 向左三角形（頂點順時針，與右箭頭同向，避免被背面剔除）
            DrawTriangle((Vector2){ ar.x + ar.width * 0.78f, ar.y + ar.height * 0.78f },
                         (Vector2){ ar.x + ar.width * 0.78f, ar.y + ar.height * 0.22f },
                         (Vector2){ ar.x + ar.width * 0.20f, ar.y + ar.height * 0.50f }, tri);
        }
        else
        {
            // 向右三角形
            DrawTriangle((Vector2){ ar.x + ar.width * 0.22f, ar.y + ar.height * 0.22f },
                         (Vector2){ ar.x + ar.width * 0.22f, ar.y + ar.height * 0.78f },
                         (Vector2){ ar.x + ar.width * 0.80f, ar.y + ar.height * 0.50f }, tri);
        }
    }

    // 開始遊戲按鈕（用難度代表色）；未解鎖時變灰、顯示提示
    bool unlocked = game_difficulty_unlocked(g, d);
    Rectangle sr = diff_start_rect();
    bool sHover = CheckCollisionPointRec(mouse, sr) && unlocked;
    bool sPressed = sHover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    if (unlocked)
    {
        Color sDark = ColorLerp(accent, BLACK, 0.55f);
        Color sLight = ColorLerp(accent, WHITE, 0.35f);
        pixel_button(sr, "開始遊戲", 34, accent, sLight, sDark, sHover, sPressed);
    }
    else
    {
        pixel_button(sr, "尚未解鎖", 30, (Color){ 120, 110, 100, 255 },
                     (Color){ 160, 150, 140, 255 }, (Color){ 70, 62, 55, 255 },
                     false, false);
        const char *lockHint = "尚未解鎖，先通關上一個難度";
        int lhw = measure_text(lockHint, 20);
        draw_text(lockHint, (int)(sr.x + sr.width / 2 - lhw / 2),
                  (int)(sr.y + sr.height + 8), 20, (Color){ 190, 164, 126, 255 });
    }

    // 回主選單按鈕
    Rectangle br = diff_back_rect();
    bool bHover = CheckCollisionPointRec(mouse, br);
    bool bPressed = bHover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    pixel_button(br, "回主選單", 26, (Color){ 150, 100, 50, 255 },
                 (Color){ 200, 150, 90, 255 }, (Color){ 85, 55, 28, 255 },
                 bHover, bPressed);
}

// ===== 貓咪抽蛋畫面 =====

#define GACHA_DRAW_W  420
#define GACHA_DRAW_H  96
#define GACHA_BACK_W  240
#define GACHA_BACK_H  64

// 「抽一次」按鈕矩形（畫面中央）
static Rectangle gacha_draw_rect(void)
{
    return (Rectangle){ (SCREEN_WIDTH - GACHA_DRAW_W) / 2.0f, 330,
                        (float)GACHA_DRAW_W, (float)GACHA_DRAW_H };
}

// 「返回」按鈕矩形（畫面底部）
static Rectangle gacha_back_rect(void)
{
    return (Rectangle){ (SCREEN_WIDTH - GACHA_BACK_W) / 2.0f, SCREEN_HEIGHT - 96,
                        (float)GACHA_BACK_W, (float)GACHA_BACK_H };
}

// 繪製抽蛋畫面：罐頭存量 + 抽一次按鈕 + 最近結果 + 返回
static void draw_gacha(const Game *g)
{
    Vector2 mouse = GetMousePosition();

    // 標題：深影 + 奶油色
    const char *title = "貓咪抽蛋";
    int tw = measure_text(title, 48);
    draw_text(title, (SCREEN_WIDTH - tw) / 2 + 2, 62, 48, (Color){ 18, 12, 10, 255 });
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 60, 48, (Color){ 242, 228, 196, 255 });

    // 說明
    const char *desc = "花 10 罐頭隨機解鎖一隻新貓咪";
    int dw = measure_text(desc, 24);
    draw_text(desc, (SCREEN_WIDTH - dw) / 2, 140, 24, (Color){ 190, 164, 126, 255 });

    // 罐頭存量
    char tokBuf[48];
    snprintf(tokBuf, sizeof(tokBuf), "貓罐頭: %d", g->tokens);
    int kw = measure_text(tokBuf, 34);
    draw_text(tokBuf, (SCREEN_WIDTH - kw) / 2, 190, 34, GOLD);

    // 已解鎖統計
    int unlockedCount = 0;
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
        if (g->catUnlocked[i]) unlockedCount++;
    char statBuf[48];
    snprintf(statBuf, sizeof(statBuf), "已解鎖 %d / %d", unlockedCount, NUM_PLAYER_CATS);
    int sw2 = measure_text(statBuf, 22);
    draw_text(statBuf, (SCREEN_WIDTH - sw2) / 2, 244, 22, (Color){ 190, 164, 126, 255 });

    // 抽一次按鈕（紫色厚像素按鈕）
    Rectangle dr = gacha_draw_rect();
    bool hover = CheckCollisionPointRec(mouse, dr);
    bool pressed = hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    pixel_button(dr, "抽一次", 36, (Color){ 150, 96, 190, 255 },
                 (Color){ 198, 150, 232, 255 }, (Color){ 88, 50, 118, 255 },
                 hover, pressed);

    // 最近一次抽蛋結果
    char resBuf[64];
    const char *res = NULL;
    if (g->gachaLast == -1)      res = "罐頭不足！";
    else if (g->gachaLast == -2) res = "全部貓咪已解鎖！";
    else if (g->gachaLast >= 0)
    {
        snprintf(resBuf, sizeof(resBuf), "解鎖了：%s", unit_name((UnitType)g->gachaLast));
        res = resBuf;
    }
    if (res)
    {
        // 如果抽到貓咪，顯示貓咪臉
        if (g->gachaLast >= 0)
        {
            draw_cat_face((UnitType)g->gachaLast, SCREEN_WIDTH / 2, 480, 120);
            draw_text(res, (SCREEN_WIDTH - measure_text(res, 30)) / 2, 560, 30,
                      (Color){ 140, 235, 160, 255 });
        }
        else
        {
            draw_text(res, (SCREEN_WIDTH - measure_text(res, 30)) / 2, 460, 30,
                      (Color){ 240, 120, 100, 255 });
        }
    }

    // 返回按鈕
    Rectangle br = gacha_back_rect();
    bool bHover = CheckCollisionPointRec(mouse, br);
    bool bPressed = bHover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    pixel_button(br, "返回", 26, (Color){ 150, 100, 50, 255 },
                 (Color){ 200, 150, 90, 255 }, (Color){ 85, 55, 28, 255 },
                 bHover, bPressed);
}

// 公開給 main.c：抽蛋畫面點到哪個按鈕？0=抽一次, 1=返回, 無則 -1
int menu_gacha_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    if (CheckCollisionPointRec(p, gacha_draw_rect())) return 0;
    if (CheckCollisionPointRec(p, gacha_back_rect())) return 1;
    return -1;
}

// 公開給 main.c：判斷滑鼠點到哪個主選單按鈕，
// 0=選擇角色, 1=開始遊戲, 2=貓咪抽蛋, 無則 -1
int menu_main_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < MAIN_BTN_COUNT; i++)
    {
        if (CheckCollisionPointRec(p, main_button_rect(i)))
            return i;
    }
    return -1;
}

// 公開給 main.c：判斷滑鼠點到哪個貓咪卡片，回傳索引 0~3，無則 -1
int menu_cat_hit(float mx, float my, float scrollY)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
    {
        if (CheckCollisionPointRec(p, cat_card_rect(i, scrollY)))
            return i;
    }
    return -1;
}

// 公開給 main.c：判斷滑鼠點到哪個卡片的「升級」按鈕，回傳索引，無則 -1
int menu_cat_upgrade_hit(float mx, float my, float scrollY)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
    {
        if (CheckCollisionPointRec(p, cat_card_upgrade_rect(i, scrollY)))
            return i;
    }
    return -1;
}

// 公開給 main.c：判斷滑鼠點到「完成」按鈕，0=是, -1=否
int menu_done_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    if (CheckCollisionPointRec(p, done_button_rect()))
        return 0;
    return -1;
}

// 公開給 main.c：詳細面板開啟時，點到「加入／退出隊伍」按鈕？0=是, -1=否
int menu_team_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    if (CheckCollisionPointRec(p, team_button_rect()))
        return 0;
    return -1;
}

// 公開給 main.c：詳細面板開啟時，點到面板外部（關閉面板）？1=是, 0=否
int menu_detail_close_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    if (CheckCollisionPointRec(p, detail_panel_rect()))
    {
        // 點到右上角關閉按鈕＝關閉
        if (CheckCollisionPointRec(p, detail_close_rect())) return 1;
        return 0;
    }
    return 1;
}

// 公開給 main.c：關卡畫面點到哪個箭頭？0=左, 1=右, 無則 -1
int menu_diff_arrow_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    if (CheckCollisionPointRec(p, diff_arrow_rect(0))) return 0;
    if (CheckCollisionPointRec(p, diff_arrow_rect(1))) return 1;
    return -1;
}

// 公開給 main.c：關卡畫面點到「開始遊戲」？0=是, -1=否
int menu_diff_start_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    if (CheckCollisionPointRec(p, diff_start_rect())) return 0;
    return -1;
}

// 公開給 main.c：關卡畫面點到「上一頁」？0=是, -1=否
int menu_diff_back_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    if (CheckCollisionPointRec(p, diff_back_rect())) return 0;
    return -1;
}

// ===== 戰鬥中錢包升級按鈕（左下角圓形） =====

// 錢包按鈕圓心與半徑
#define WALLET_CX 74.0f
#define WALLET_CY 668.0f
#define WALLET_RADIUS 40.0f

// 公開給 main.c：點到錢包升級按鈕？0=是, -1=否（像素牌匾為方形，命中同步改方形）
int menu_wallet_hit(float mx, float my)
{
    Rectangle wr = { WALLET_CX - WALLET_RADIUS, WALLET_CY - WALLET_RADIUS,
                     WALLET_RADIUS * 2, WALLET_RADIUS * 2 };
    if (CheckCollisionPointRec((Vector2){ mx, my }, wr)) return 0;
    return -1;
}

// ===== 勝負畫面按鈕（重新開始／回主選單） =====

#define RESULT_BTN_W 300
#define RESULT_BTN_H 76

// 勝負畫面按鈕矩形（0=重新開始, 1=回主選單），兩顆並排置中
static Rectangle result_button_rect(int i)
{
    float x = (SCREEN_WIDTH - (RESULT_BTN_W * 2 + 40)) / 2.0f + i * (RESULT_BTN_W + 40);
    return (Rectangle){ x, 430, (float)RESULT_BTN_W, (float)RESULT_BTN_H };
}

// 公開給 main.c：勝負畫面點到哪個按鈕？0=重新開始, 1=回主選單, 無則 -1
int menu_result_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < 2; i++)
        if (CheckCollisionPointRec(p, result_button_rect(i)))
            return i;
    return -1;
}

// ===== 關卡模式選擇（一般／特殊）=====

#define STAGEMODE_CARD_W 380
#define STAGEMODE_CARD_H 280
#define STAGEMODE_CARD_Y 220
#define STAGEMODE_CARD_GAP 60
#define STAGEMODE_BACK_W 240
#define STAGEMODE_BACK_H 64

// 兩張大卡片：0=一般關卡, 1=特殊關卡
static Rectangle stage_mode_card_rect(int i)
{
    float totalW = STAGEMODE_CARD_W * 2 + STAGEMODE_CARD_GAP;
    float x0 = (SCREEN_WIDTH - totalW) / 2.0f;
    float x = x0 + i * (STAGEMODE_CARD_W + STAGEMODE_CARD_GAP);
    return (Rectangle){ x, (float)STAGEMODE_CARD_Y, (float)STAGEMODE_CARD_W, (float)STAGEMODE_CARD_H };
}

// 「回主選單」按鈕矩形
static Rectangle stage_mode_back_rect(void)
{
    return (Rectangle){ (SCREEN_WIDTH - STAGEMODE_BACK_W) / 2.0f, SCREEN_HEIGHT - 110,
                        (float)STAGEMODE_BACK_W, (float)STAGEMODE_BACK_H };
}

static void draw_stage_mode(const Game *g)
{
    (void)g;
    Vector2 mouse = GetMousePosition();

    // 標題：深影 + 奶油色
    const char *title = "選擇關卡模式";
    int tw = measure_text(title, 48);
    draw_text(title, (SCREEN_WIDTH - tw) / 2 + 2, 82, 48, (Color){ 18, 12, 10, 255 });
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 80, 48, (Color){ 242, 228, 196, 255 });

    // 兩張卡片
    const char *names[2] = { "一般關卡", "特殊關卡" };
    const char *descs[2] = { "五個難度、逐步解鎖", "常設活動關卡、特殊規則" };
    Color accents[2] = {
        { 96, 170, 88, 255 },   // 一般：綠
        { 222, 140, 70, 255 },  // 特殊：橘
    };

    for (int i = 0; i < 2; i++)
    {
        Rectangle r = stage_mode_card_rect(i);
        bool hover = CheckCollisionPointRec(mouse, r);
        Color frame = accents[i];
        if (hover) frame = ColorLerp(frame, WHITE, 0.25f);

        // 像素面板：代表色框 + 奶油底板
        Color base = (Color){ 242, 228, 196, 255 };
        if (hover) base = ColorLerp(base, WHITE, 0.10f);
        pixel_panel(r, frame, ColorLerp(frame, WHITE, 0.45f), base);

        // 名稱（大字，代表色加深以維持奶油底可讀性）
        Color nameColor = ColorLerp(accents[i], BLACK, 0.40f);
        int nw = measure_text(names[i], 44);
        draw_text(names[i], (int)(r.x + r.width / 2 - nw / 2) + 2, (int)(r.y + 62), 44,
                  (Color){ 26, 18, 14, 120 });
        draw_text(names[i], (int)(r.x + r.width / 2 - nw / 2), (int)(r.y + 60), 44, nameColor);

        // 描述
        int dw = measure_text(descs[i], 24);
        draw_text(descs[i], (int)(r.x + r.width / 2 - dw / 2), (int)(r.y + 150), 24,
                  (Color){ 90, 65, 40, 255 });
    }

    // 「回主選單」按鈕（像素厚按鈕）
    Rectangle br = stage_mode_back_rect();
    bool bHover = CheckCollisionPointRec(mouse, br);
    bool bPressed = bHover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    pixel_button(br, "回主選單", 26, (Color){ 150, 100, 50, 255 },
                 (Color){ 200, 150, 90, 255 }, (Color){ 85, 55, 28, 255 },
                 bHover, bPressed);
}

// 公開給 main.c：關卡模式選擇點到哪張？0=一般, 1=特殊, -1=無
int menu_stage_mode_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < 2; i++)
        if (CheckCollisionPointRec(p, stage_mode_card_rect(i)))
            return i;
    return -1;
}

// 公開給 main.c：關卡模式選擇的「回主選單」按鈕是否被點到？
bool menu_stage_mode_back_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    return CheckCollisionPointRec(p, stage_mode_back_rect());
}

// ===== 特殊關卡選擇 =====

#define SPECIAL_CARD_W 360
#define SPECIAL_CARD_H 380
#define SPECIAL_CARD_Y 160
#define SPECIAL_CARD_GAP 40
#define SPECIAL_BACK_W 240
#define SPECIAL_BACK_H 64

// 三張特殊關卡卡片：0=有錢人的遊戲, 1=裸奔關, 2=快節奏
static Rectangle special_card_rect(int i)
{
    float totalW = SPECIAL_CARD_W * 3 + SPECIAL_CARD_GAP * 2;
    float x0 = (SCREEN_WIDTH - totalW) / 2.0f;
    float x = x0 + i * (SPECIAL_CARD_W + SPECIAL_CARD_GAP);
    return (Rectangle){ x, (float)SPECIAL_CARD_Y, (float)SPECIAL_CARD_W, (float)SPECIAL_CARD_H };
}

static Rectangle special_back_rect(void)
{
    return (Rectangle){ (SCREEN_WIDTH - SPECIAL_BACK_W) / 2.0f, SCREEN_HEIGHT - 90,
                        (float)SPECIAL_BACK_W, (float)SPECIAL_BACK_H };
}

static void draw_special(const Game *g)
{
    (void)g;
    Vector2 mouse = GetMousePosition();

    // 標題：深影 + 奶油色
    const char *title = "特殊關卡";
    int tw = measure_text(title, 48);
    draw_text(title, (SCREEN_WIDTH - tw) / 2 + 2, 52, 48, (Color){ 18, 12, 10, 255 });
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 50, 48, (Color){ 242, 228, 196, 255 });

    // 副標題
    const char *sub = "特殊關卡以普通難度為基礎";
    int sw = measure_text(sub, 22);
    draw_text(sub, (SCREEN_WIDTH - sw) / 2, 110, 22, (Color){ 190, 164, 126, 255 });

    // 三張卡片
    SpecialStage stages[3] = { SPECIAL_RICH, SPECIAL_NAKED, SPECIAL_FAST };
    Color accents[3] = {
        { 250, 200, 80, 255 },   // 有錢人：金
        { 220, 100, 100, 255 },  // 裸奔：紅
        { 100, 180, 250, 255 },  // 快節奏：藍
    };

    for (int i = 0; i < 3; i++)
    {
        Rectangle r = special_card_rect(i);
        bool hover = CheckCollisionPointRec(mouse, r);
        Color frame = accents[i];
        if (hover) frame = ColorLerp(frame, WHITE, 0.25f);

        // 像素面板：代表色框 + 奶油底板
        Color base = (Color){ 242, 228, 196, 255 };
        if (hover) base = ColorLerp(base, WHITE, 0.10f);
        pixel_panel(r, frame, ColorLerp(frame, WHITE, 0.45f), base);

        // 關卡名稱（代表色加深）
        Color nameColor = ColorLerp(accents[i], BLACK, 0.45f);
        const char *name = special_stage_name(stages[i]);
        int nw = measure_text(name, 36);
        draw_text(name, (int)(r.x + r.width / 2 - nw / 2), (int)(r.y + 30), 36, nameColor);

        // 規則描述
        const char *rules = special_stage_rules(stages[i]);
        int rw = measure_text(rules, 22);
        draw_text(rules, (int)(r.x + r.width / 2 - rw / 2), (int)(r.y + 100), 22,
                  (Color){ 90, 65, 40, 255 });

        // 敵人預覽（以普通難度為基礎）
        char preview[256];
        difficulty_enemy_preview(DIFF_NORMAL, preview, sizeof(preview));
        // 預覽可能很長，取前 40 個字元顯示（UTF-8 安全：非 continuation byte 才算新字元）
        int plen = 0;
        const char *p = preview;
        int idx = 0;
        while (p[idx] && plen < 40) {
            idx++;
            // 只有非 UTF-8 continuation byte (0x80~0xBF) 才計為新字元
            if ((p[idx - 1] & 0xC0) != 0x80) plen++;
        }
        char shortPreview[64];
        for (int j = 0; j < idx && j < 60; j++) shortPreview[j] = p[j];
        shortPreview[idx] = '\0';
        if (p[idx]) // 還有更多，加省略號（UTF-8 3 bytes）
        {
            if (idx < 57)
            {
                shortPreview[idx] = (char)0xE2;
                shortPreview[idx+1] = (char)0x80;
                shortPreview[idx+2] = (char)0xA6;
                shortPreview[idx+3] = '\0';
            }
        }

        int pw = measure_text(shortPreview, 18);
        draw_text(shortPreview, (int)(r.x + r.width / 2 - pw / 2), (int)(r.y + 160), 18,
                  (Color){ 130, 110, 90, 255 });

        // 掉落預覽（特殊關卡罐頭 x2）
        int tokens = game_token_reward(DIFF_NORMAL) * 2;  // 特殊關卡罐頭加倍
        int exp = game_exp_reward(DIFF_NORMAL);
        char rewardBuf[64];
        snprintf(rewardBuf, sizeof(rewardBuf), "掉落：%d 罐頭(x2)、%d 經驗", tokens, exp);
        int rw2 = measure_text(rewardBuf, 18);
        draw_text(rewardBuf, (int)(r.x + r.width / 2 - rw2 / 2), (int)(r.y + 200), 18,
                  (Color){ 150, 100, 40, 255 });
    }

    // 底部提示
    const char *hint = "點擊卡片開始";
    int hw = measure_text(hint, 22);
    draw_text(hint, (SCREEN_WIDTH - hw) / 2, SCREEN_HEIGHT - 140, 22, (Color){ 190, 164, 126, 255 });

    // 回主選單按鈕（像素厚按鈕）
    Rectangle br = special_back_rect();
    bool bHover = CheckCollisionPointRec(mouse, br);
    bool bPressed = bHover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    pixel_button(br, "回主選單", 26, (Color){ 150, 100, 50, 255 },
                 (Color){ 200, 150, 90, 255 }, (Color){ 85, 55, 28, 255 },
                 bHover, bPressed);
}

// 公開給 main.c：特殊關卡選擇點到哪張卡片？0~2, -1=無
int menu_special_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < 3; i++)
        if (CheckCollisionPointRec(p, special_card_rect(i)))
            return i;
    return -1;
}

// 公開給 main.c：特殊關卡選擇點到「回主選單」？0=是, -1=否
int menu_special_back_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    if (CheckCollisionPointRec(p, special_back_rect())) return 0;
    return -1;
}

// ===== 裸奔關戰前選擇 =====

#define NAKED_SELECT_Y 140.0f
#define NAKED_START_W 300
#define NAKED_START_H 64
#define NAKED_START_Y 616.0f  // 移到卡片陣列（底 603）下方，避免重疊
#define NAKED_BACK_W 240
#define NAKED_BACK_H 64

// 裸奔關：貓咪卡片矩形（與角色選擇相同排列）
static Rectangle naked_cat_rect(int i, float scrollY)
{
    return cat_card_rect(i, scrollY);
}

// 裸奔關：「開始戰鬥」按鈕矩形
static Rectangle naked_start_rect(void)
{
    return (Rectangle){ (SCREEN_WIDTH - NAKED_START_W) / 2.0f, NAKED_START_Y,
                        (float)NAKED_START_W, (float)NAKED_START_H };
}

// 裸奔關：「返回」按鈕矩形（右上角，避免被左上角 HUD 面板遮住）
static Rectangle naked_back_rect(void)
{
    return (Rectangle){ SCREEN_WIDTH - NAKED_BACK_W - 20, 20,
                        (float)NAKED_BACK_W, (float)NAKED_BACK_H };
}

// 繪製裸奔關戰前選擇畫面：只能選 1 隻貓
static void draw_naked_select(const Game *g)
{
    Vector2 mouse = GetMousePosition();

    // 標題：深影 + 奶油色
    const char *title = "裸奔關：選擇出擊貓咪";
    int tw = measure_text(title, 42);
    draw_text(title, (SCREEN_WIDTH - tw) / 2 + 2, 42, 42, (Color){ 18, 12, 10, 255 });
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 40, 42, (Color){ 242, 228, 196, 255 });

    // 副標題
    const char *sub = "只能選 1 隻貓";
    int sw = measure_text(sub, 24);
    draw_text(sub, (SCREEN_WIDTH - sw) / 2, 95, 24, (Color){ 190, 164, 126, 255 });

    // 貓咪卡片（只顯示已解鎖的）
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
    {
        if (!g->catUnlocked[i]) continue;  // 只顯示已解鎖

        Rectangle r = naked_cat_rect(i, g->catScroll);
        if (r.y + r.height < 0 || r.y > SCREEN_HEIGHT) continue;  // 超出畫面

        UnitType ct = (UnitType)i;
        bool selected = (g->nakedCat == i);
        bool hover = CheckCollisionPointRec(mouse, r);

        // 卡片：選中偏綠、其餘木框奶油底；懸停提亮（階梯切角像素框）
        Color frame = selected ? (Color){ 46, 96, 44, 255 } : (Color){ 150, 100, 50, 255 };
        Color bg = selected ? (Color){ 214, 232, 196, 255 } : (Color){ 242, 228, 196, 255 };
        if (hover)
        {
            frame = selected ? (Color){ 70, 130, 62, 255 } : (Color){ 190, 130, 66, 255 };
            bg = ColorLerp(bg, WHITE, 0.12f);
        }
        pixel_rect(r, frame, 3);
        pixel_rect((Rectangle){ r.x + 3, r.y + 3, r.width - 6, r.height - 6 }, bg, 2);

        // 貓臉
        int faceCx = (int)(r.x + r.width / 2);
        int faceCy = (int)(r.y + 45);
        draw_cat_face(ct, faceCx, faceCy, 70);

        // 名稱
        const char *name = unit_name(ct);
        int nw = measure_text(name, 22);
        draw_text(name, faceCx - nw / 2, (int)(r.y + 85), 22, (Color){ 60, 40, 25, 255 });

        // 費用
        char costBuf[32];
        snprintf(costBuf, sizeof(costBuf), "費用 %d", unit_cost(ct));
        int cw = measure_text(costBuf, 16);
        draw_text(costBuf, faceCx - cw / 2, (int)(r.y + 105), 16, (Color){ 150, 100, 40, 255 });
    }

    // 「開始戰鬥」按鈕（必須選了貓才能按）
    bool canStart = (g->nakedCat >= 0);
    Rectangle sr = naked_start_rect();
    bool sHover = CheckCollisionPointRec(mouse, sr) && canStart;
    bool sPressed = sHover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    if (canStart)
        pixel_button(sr, "開始戰鬥", 28, (Color){ 96, 170, 88, 255 },
                     (Color){ 156, 216, 132, 255 }, (Color){ 46, 96, 44, 255 },
                     sHover, sPressed);
    else
        pixel_button(sr, "請選擇一隻貓咪", 22, (Color){ 120, 110, 100, 255 },
                     (Color){ 160, 150, 140, 255 }, (Color){ 70, 62, 55, 255 },
                     false, false);

    // 「返回」按鈕（像素厚按鈕）
    Rectangle br = naked_back_rect();
    bool bHover = CheckCollisionPointRec(mouse, br);
    bool bPressed = bHover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    pixel_button(br, "返回", 24, (Color){ 150, 100, 50, 255 },
                 (Color){ 200, 150, 90, 255 }, (Color){ 85, 55, 28, 255 },
                 bHover, bPressed);
}

// 公開給 main.c：裸奔關選擇點到哪隻貓？0~NUM_PLAYER_CATS-1, -1=無
int menu_naked_cat_hit(float mx, float my, float scrollY)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
    {
        Rectangle r = naked_cat_rect(i, scrollY);
        if (CheckCollisionPointRec(p, r))
            return i;
    }
    return -1;
}

// 公開給 main.c：裸奔關點到「開始戰鬥」？0=是, -1=否
int menu_naked_start_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    if (CheckCollisionPointRec(p, naked_start_rect())) return 0;
    return -1;
}

// 公開給 main.c：裸奔關點到「返回」？0=是, -1=否
int menu_naked_back_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    if (CheckCollisionPointRec(p, naked_back_rect())) return 0;
    return -1;
}

void game_render(const Game *g)
{
    init_font();
    init_assets();

    // 選單類狀態各畫各的，不進戰場
    if (g->state == STATE_MENU)
    {
        draw_pixel_bg();
        draw_menu(g);
        return;
    }
    if (g->state == STATE_CAT_SELECT)
    {
        draw_pixel_bg();
        draw_cat_select(g);
        draw_menu_plaques(g);
        return;
    }
    if (g->state == STATE_DIFFICULTY)
    {
        draw_pixel_bg();
        draw_difficulty(g);
        draw_menu_plaques(g);
        return;
    }
    if (g->state == STATE_STAGE_MODE)
    {
        draw_pixel_bg();
        draw_stage_mode(g);
        draw_menu_plaques(g);
        return;
    }
    if (g->state == STATE_SPECIAL)
    {
        draw_pixel_bg();
        draw_special(g);
        draw_menu_plaques(g);
        return;
    }
    if (g->state == STATE_NAKED_SELECT)
    {
        draw_pixel_bg();
        draw_naked_select(g);
        draw_menu_plaques(g);
        return;
    }
    if (g->state == STATE_GACHA)
    {
        draw_pixel_bg();
        draw_gacha(g);
        draw_menu_plaques(g);
        return;
    }

    // 背景與地面：優先使用像素背景圖（1280x720 全畫面），無圖退回天空＋草地
    if (sprBg.ok)
    {
        DrawTexturePro(sprBg.tex,
                       (Rectangle){ 0, 0, (float)SCREEN_WIDTH, (float)SCREEN_HEIGHT },
                       (Rectangle){ 0, 0, (float)SCREEN_WIDTH, (float)SCREEN_HEIGHT },
                       (Vector2){ 0, 0 }, 0.0f, WHITE);
    }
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

    // UI 頂部列：像素木紋頂欄（深木底 + 金上緣 + 深下緣，全寬 44px）
    DrawRectangle(0, 0, SCREEN_WIDTH, 44, (Color){ 62, 46, 36, 255 });
    DrawRectangle(0, 0, SCREEN_WIDTH, 3, (Color){ 222, 176, 92, 255 });
    DrawRectangle(0, 41, SCREEN_WIDTH, 3, (Color){ 26, 18, 14, 255 });
    char buf[64];
    snprintf(buf, sizeof(buf), "存活單位: %d", g->unitCount);
    draw_text(buf, 20, 12, 20, (Color){ 242, 228, 196, 255 });

    // 難度顯示（頂部中央）
    snprintf(buf, sizeof(buf), "難度：%s", difficulty_name(g->difficulty));
    int dw = measure_text(buf, 20);
    draw_text(buf, (SCREEN_WIDTH - dw) / 2, 12, 20, difficulty_color(g->difficulty));

    // 金錢：右上角
    snprintf(buf, sizeof(buf), "工人貓: %d", g->money);
    int mw = measure_text(buf, 24);
    draw_text(buf, SCREEN_WIDTH - mw - 20, 10, 24, (Color){ 222, 176, 92, 255 });

    // 共用經驗池：右上角、金錢下方（粗體；深影增加可讀性）
    snprintf(buf, sizeof(buf), "經驗: %d", g->exp);
    int ew2 = measure_text_bold(buf, 20);
    int ex = SCREEN_WIDTH - ew2 - 20;
    draw_text_bold(buf, ex + 2, 44, 20, (Color){ 18, 12, 10, 200 });
    draw_text_bold(buf, ex, 42, 20, (Color){ 90, 200, 170, 255 });

    // 錢包升級按鈕（左下角像素牌匾）：顯示等級與下一級費用
    {
        Rectangle wr = { WALLET_CX - WALLET_RADIUS, WALLET_CY - WALLET_RADIUS,
                         WALLET_RADIUS * 2, WALLET_RADIUS * 2 };
        bool wHover = CheckCollisionPointRec(GetMousePosition(), wr);
        bool wPressed = wHover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        pixel_button_bg(wr, (Color){ 222, 176, 92, 255 },   // 金底
                        (Color){ 250, 216, 136, 255 },      // 亮上緣
                        (Color){ 140, 96, 36, 255 },        // 深下緣
                        wHover, wPressed);

        // 等級文字（牌匾上半）
        char lvBuf[16];
        snprintf(lvBuf, sizeof(lvBuf), "Lv%d", g->walletLevel);
        int lw = measure_text(lvBuf, 20);
        draw_text(lvBuf, (int)(WALLET_CX - lw / 2), (int)(WALLET_CY - 28), 20, 
                  (Color){ 60, 40, 20, 255 });
        
        // 升級費用（牌匾下半）
        char costBuf[32];
        if (g->walletLevel >= WALLET_MAX_LEVEL)
            snprintf(costBuf, sizeof(costBuf), "已滿級");
        else
            snprintf(costBuf, sizeof(costBuf), "$%d", game_wallet_next_cost(g));
        int cw = measure_text(costBuf, 16);
        draw_text(costBuf, (int)(WALLET_CX - cw / 2), (int)(WALLET_CY - 2), 16, 
                  (Color){ 60, 40, 20, 255 });
    }

    // 下方出擊按鈕（選擇角色）
    draw_spawn_buttons(g);

    // 特殊事件橫幅（B）：觸發後顯示 3 秒
    if (g->eventBannerTime > 0.0f && g->activeEvent >= 0)
    {
        const char *eventText = "";
        switch (g->activeEvent)
        {
            case EVENT_RAID:      eventText = "突襲波次！"; break;
            case EVENT_ELITE:     eventText = "精英來襲！"; break;
            case EVENT_HEAL_WAVE: eventText = "補血增援！"; break;
            case EVENT_FINAL_PHASE: eventText = "敵方基地垂死！一口氣打爆它！"; break;
        }
        int bw = measure_text(eventText, 34);
        int bx = (SCREEN_WIDTH - bw) / 2;
        int by = 60;
        Rectangle br = { (float)(bx - 24), (float)(by - 10), (float)(bw + 48), 54 };
        pixel_rect(br, (Color){ 26, 18, 14, 230 }, 3);                      // 深色外框
        Rectangle inner = { br.x + 3, br.y + 3, br.width - 6, br.height - 6 };
        pixel_rect(inner, (Color){ 190, 70, 60, 230 }, 2);                  // 紅底
        DrawRectangle((int)br.x + 3, (int)br.y + 3, (int)br.width - 6, 2,
                      (Color){ 222, 176, 92, 255 });                        // 金上緣
        draw_text(eventText, bx + 2, by + 2, 34, (Color){ 26, 18, 14, 200 });
        draw_text(eventText, bx, by, 34, WHITE);
    }

    // 勝負畫面（像素面板 + 兩顆厚像素按鈕：重新開始／回主選單）
    if (g->state == STATE_WIN || g->state == STATE_LOSE)
    {
        bool win = (g->state == STATE_WIN);
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){ 20, 14, 10, 170 });

        // 結算面板：木框 + 奶油底板
        Rectangle panel = { (SCREEN_WIDTH - 700) / 2.0f, 240, 700, 320 };
        pixel_panel(panel, (Color){ 150, 100, 50, 255 }, (Color){ 222, 176, 92, 255 },
                    (Color){ 242, 228, 196, 255 });

        const char *msg = win ? "勝利！" : "失敗...";
        int tw = measure_text(msg, 40);
        Color titleColor = win ? ColorLerp((Color){ 222, 176, 92, 255 }, BLACK, 0.45f)
                               : ColorLerp((Color){ 210, 70, 70, 255 }, BLACK, 0.35f);
        draw_text(msg, (SCREEN_WIDTH - tw) / 2, 280, 40, titleColor);

        // 勝利結算：顯示本次獲得的貓罐頭＋經驗（及極低機率掉落的角色）
        if (win)
        {
            char rBuf[128];
            if (g->rewardCat >= 0)
                snprintf(rBuf, sizeof(rBuf), "獲得 %d 罐頭、掉落：%s、%d 經驗",
                         g->rewardTokens, unit_name((UnitType)g->rewardCat), g->rewardExp);
            else
                snprintf(rBuf, sizeof(rBuf), "獲得 %d 罐頭、%d 經驗",
                         g->rewardTokens, g->rewardExp);
            int rw = measure_text(rBuf, 26);
            draw_text(rBuf, (SCREEN_WIDTH - rw) / 2, 392, 26, (Color){ 90, 65, 40, 255 });
        }

        // 按鈕（重新開始＝綠／回主選單＝木色；命中矩形不變）
        Vector2 mouse = GetMousePosition();
        bool lmb = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        const char *labels[2] = { "重新開始", "回主選單" };
        Color bases[2] = { { 96, 170, 88, 255 }, { 150, 100, 50, 255 } };
        Color lights[2] = { { 156, 216, 132, 255 }, { 222, 176, 92, 255 } };
        Color darks[2] = { { 46, 96, 44, 255 }, { 90, 60, 30, 255 } };
        for (int i = 0; i < 2; i++)
        {
            Rectangle r = result_button_rect(i);
            bool hover = CheckCollisionPointRec(mouse, r);
            bool pressed = hover && lmb;
            pixel_button(r, labels[i], 28, bases[i], lights[i], darks[i], hover, pressed);
        }
    }
}
