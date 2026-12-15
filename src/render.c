// render.c - 繪製
// 像素貼圖（assets/*.png）優先：背景、基地、貓咪、UI 按鈕/頂部列；
// 無貼圖的類型（其他 8 種玩家貓、強敵）退回色塊繪製。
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
// 注意：新增任何中文 UI 字串都必須加進這裡，否則字型 atlas 缺字會顯示 ?。
static const char *const ui_texts[] = {
    "存活單位", "工人貓", "基本貓", "坦克貓", "遠程貓", "補血貓", "錢不夠！",
    "戰鬥貓", "冰凍貓", "雷擊貓", "擊飛貓", "巨無霸貓", "砲擊貓", "風暴貓", "連擊貓",
    "勝利！按 R 重新開始", "失敗... 按 R 重新開始",
    // 主選單
    "貓咪大戰爭", "選擇角色", "開始遊戲", "挑好貓咪、選個關卡，出發！",
    // 角色選擇畫面
    "角色選擇", "最多選 5 隻出擊貓咪", "已選", "完成", "Esc 返回", "點擊卡片選／取消", "費用",
    // 關卡（難度）選擇畫面
    "關卡選擇", "用左右箭頭切換關卡", "上一頁",
    "簡單", "普通", "困難", "極限", "噩夢",
    "敵人較弱、出怪較慢、收入較高",
    "基準體驗",
    "敵人更強、出怪更快",
    "敵人很強、節奏緊湊",
    "敵人極強、壓力極大",
    "難度", "Esc 回選單", "R 同難度重來",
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
    "獲得 %d 罐頭，掉落：%s", "獲得 %d 罐頭", "返回", "Esc 回選單",
    // 升級畫面／經驗池
    "升級", "貓咪升級", "花經驗幫貓咪升級，每級 HP +%d、攻擊 +%d",
    "經驗: ", "經驗池: ", "攻擊", "→", "經驗不足",
    "點擊卡片花經驗升級", "Lv ", "HP ", "已滿級",
    "獲得 %d 罐頭、%d 經驗", "獲得 %d 罐頭、掉落：%s、%d 經驗",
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
} Sprite;

static Sprite sprBg, sprTopbar, sprButton;
static Sprite sprBase[2];          // 0=玩家基地, 1=敵方基地
static Sprite sprCat[4];           // 索引 = UnitType（basic/tank/ranged/enemy）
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
// mod 為整體調色（買不起的按鈕圖示用灰色等）。
static void draw_sprite(const Sprite *s, int frameW, int frameH, int frame,
                        float cx, float bottomY, float scale, int dir,
                        bool useTint, Color mod)
{
    if (!s->ok) return;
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

// 繪製貓咪臉（供抽蛋結果顯示）
// cx, cy: 臉中心座標；size: 臉的直徑
static void draw_cat_face(UnitType type, int cx, int cy, int size)
{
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

// 敵方單位外觀色：依「行為」明顯區分（補血/突進/戰鬥），
// 戰鬥型再依 tier 使用完全不同的顏色（每級差異明顯）。
static Color enemy_color(const Unit *u)
{
    switch (u->behavior)
    {
        case BEHAVIOR_HEALER: return (Color){ 50, 180, 90, 255 };   // 鮮綠（比玩家補血貓深）
        case BEHAVIOR_RUSHER: return (Color){ 220, 60, 60, 255 };   // 鮮紅
        case BEHAVIOR_FIGHTER:
        default: break;
    }
    // 戰鬥型：每級使用完全不同的顏色
    int t = u->tier; // 0~4
    if (t < 0) t = 0;
    if (t > 4) t = 4;
    static const Color tierColors[5] = {
        { 180, 180, 200, 255 },  // tier0 嘍嘍：淺灰藍
        { 140, 140, 180, 255 },  // tier1 普通：灰藍
        { 100, 100, 150, 255 },  // tier2 強：深藍紫
        { 70, 70, 120, 255 },    // tier3 精英：暗紫
        { 40, 40, 80, 255 }      // tier4 王：深黑紫
    };
    return tierColors[t];
}

// 繪製單一單位（貼圖優先，無貼圖退回色塊）＋ 血量條
// 敵方：體型隨 tier 變大（tier1 最小～王最大），行為標記（十字/尖刺/星星）疊在貼圖上。
// 有貼圖的類型：basic/tank/ranged/enemy（兩幀行走動畫、攻擊時定格＋紅色調）。
static void draw_unit(const Unit *u)
{
    if (!u->alive) return;

    const Sprite *spr = &sprCat[u->type];
    bool hasSpr = spr->ok;

    // 身體尺寸：貼圖類型用貼圖格尺寸（敵方隨 tier 縮放）；色塊類型沿用原尺寸。
    int w, h;
    if (u->type == UNIT_ENEMY)
    {
        w = h = 26 + u->tier * 5;   // tier1=26 ... 王=46
    }
    else if (hasSpr)
    {
        w = h = 48;                 // 貼圖格 48x48
    }
    else
    {
        w = h = 30;
    }
    Rectangle body = { u->x - w / 2.0f, u->y - h, (float)w, (float)h };

    if (hasSpr)
    {
        // 行走動畫：兩幀循環；攻擊時定格並套紅色調
        int frame = u->isAttacking ? 0
                  : (int)(GetTime() * 4.0f + u->x * 0.1f) % 2;
        float scale = (float)w / 48.0f;
        draw_sprite(spr, 48, 48, frame, u->x, u->y, scale,
                    u->direction < 0 ? -1 : 1, u->isAttacking, WHITE);
    }
    else
    {
        Color c = (u->type == UNIT_ENEMY) ? enemy_color(u) : unit_color(u->type);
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
                // 朝左：頂點在左側外，底邊貼在左緣（頂點順時針，避免背面剔除）
                DrawTriangle(
                    (Vector2){ body.x - noseLen, midY },
                    (Vector2){ body.x, midY + half },
                    (Vector2){ body.x, midY - half },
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
    }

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

    // 血量條（貼圖時寬度貼合實際內容、水平對準貓頭正上方）
    float ratio = (float)u->hp / u->maxHp;
    if (ratio < 0.0f) ratio = 0.0f;
    int barW = w;
    int barH = 4;
    float cxOff = 0.0f;
    if (hasSpr && spr->contentW > 0)
    {
        barW = spr->contentW * (int)((float)w / 48.0f);
        // 貼圖內容中心相對格心的偏移（翻轉時鏡像），讓血條正好在頭上
        cxOff = (float)(spr->contentCx - 24) * ((float)w / 48.0f)
              * (u->direction < 0 ? -1.0f : 1.0f);
    }
    int bx = (int)(u->x + cxOff - barW / 2.0f);
    int by = (int)(u->y - h) - 8;
    DrawRectangle(bx, by, barW, barH, DARKGRAY);
    DrawRectangle(bx, by, (int)(barW * ratio), barH, GREEN);
}

// 繪製基地（貼圖優先，無貼圖退回色塊）＋ 血量條
static void draw_base(const Base *b)
{
    const Sprite *s = &sprBase[b->isPlayerBase ? 0 : 1];
    int w = 96, h = 144;   // 貼圖尺寸（色塊退回時略縮小）

    if (s->ok)
    {
        draw_sprite(s, 96, 144, 0, b->x, b->y, 1.0f, 1, false, WHITE);
    }
    else
    {
        w = 80; h = 120;
        Rectangle body = { b->x - w/2, b->y - h, w, h };
        Color c = b->isPlayerBase ? BLUE : MAROON;
        DrawRectangleRec(body, c);
        DrawRectangleLines((int)body.x, (int)body.y, w, h, BLACK);
    }

    // 血量條
    float ratio = (float)b->hp / b->maxHp;
    if (ratio < 0.0f) ratio = 0.0f;
    int barW = w, barH = 8;
    int bx = (int)(b->x - w / 2.0f), by = (int)(b->y - h) - 14;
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

        // 背景：按鈕貼圖拉伸填滿（無貼圖退回色塊）
        if (sprButton.ok)
        {
            Color mod = WHITE;
            if (!affordable)                mod = (Color){ 130, 130, 145, 255 };
            else if (hover && enabled)      mod = (Color){ 255, 255, 225, 255 };
            DrawTexturePro(sprButton.tex,
                           (Rectangle){ 0, 0, 170, 70 }, r,
                           (Vector2){ 0, 0 }, 0.0f, mod);
        }
        else
        {
            Color bg = (Color){ 40, 40, 60, 220 };
            if (hover && enabled) bg = (Color){ 75, 75, 105, 235 };
            DrawRectangleRec(r, bg);
        }

        // 邊框：買得起用貓咪代表色，買不起灰色，懸停白色
        Color border = affordable ? unit_color(ut) : GRAY;
        if (hover && enabled) border = WHITE;
        DrawRectangleLinesEx(r, 3, border);

        // 貓咪圖示：有貼圖用第一幀（48x48），無貼圖退回色塊
        if (sprCat[ut].ok)
        {
            float iconCx = r.x + 8 + 24;                    // 圖示區左側置中
            float iconBottom = r.y + (BUTTON_H - 48) / 2.0f + 48;
            Color mod = affordable ? WHITE : (Color){ 110, 110, 120, 255 };
            draw_sprite(&sprCat[ut], 48, 48, 0, iconCx, iconBottom,
                        1.0f, 1, false, mod);
        }
        else
        {
            int iconSize = 42;
            Rectangle icon = { r.x + 12, r.y + (BUTTON_H - iconSize) / 2.0f,
                               (float)iconSize, (float)iconSize };
            Color iconColor = affordable ? unit_color(ut) : (Color){ 90, 90, 90, 255 };
            DrawRectangleRec(icon, iconColor);
            DrawRectangleLinesEx(icon, 2, DARKGRAY);
        }

        // 名稱
        draw_text(unit_name(ut), (int)(r.x + 64), (int)(r.y + 12), 20,
                  enabled ? RAYWHITE : GRAY);

        // 費用（名稱下方；買不起顯示紅色）
        char buf[32];
        snprintf(buf, sizeof(buf), "$%d", cost);
        Color costColor = affordable ? GOLD : (Color){ 220, 90, 90, 255 };
        draw_text(buf, (int)(r.x + 64), (int)(r.y + 34), 14, costColor);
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

// ===== 主選單 =====

#define MAIN_BTN_W 440
#define MAIN_BTN_H 84
#define MAIN_BTN_GAP 20
#define MAIN_BTN_Y0 290.0f
#define MAIN_BTN_COUNT 4   // 選擇角色 / 開始遊戲 / 貓咪抽蛋 / 升級

// 第 i 個主選單按鈕矩形（0=選擇角色, 1=開始遊戲, 2=貓咪抽蛋, 3=升級）
static Rectangle main_button_rect(int i)
{
    float y = MAIN_BTN_Y0 + i * (MAIN_BTN_H + MAIN_BTN_GAP);
    float x = (SCREEN_WIDTH - MAIN_BTN_W) / 2.0f;
    Rectangle r = { x, y, (float)MAIN_BTN_W, (float)MAIN_BTN_H };
    return r;
}

// ===== 角色選擇畫面 =====

#define CAT_CARD_W 200
#define CAT_CARD_H 120
#define CAT_CARD_GAP 16
#define CAT_CARD_GAP_Y 14
#define CAT_CARD_COLS 4
#define CAT_CARD_Y 140.0f
#define DONE_BTN_W 300
#define DONE_BTN_H 64
#define DONE_BTN_Y 550.0f

// 第 i 張貓咪卡片矩形（4 欄 × 3 列，水平置中排列）
static Rectangle cat_card_rect(int i)
{
    int col = i % CAT_CARD_COLS;
    int row = i / CAT_CARD_COLS;
    float totalW = CAT_CARD_COLS * CAT_CARD_W + (CAT_CARD_COLS - 1) * CAT_CARD_GAP;
    float startX = (SCREEN_WIDTH - totalW) / 2.0f;
    float x = startX + col * (CAT_CARD_W + CAT_CARD_GAP);
    float y = (float)CAT_CARD_Y + row * (CAT_CARD_H + CAT_CARD_GAP_Y);
    Rectangle r = { x, y, (float)CAT_CARD_W, (float)CAT_CARD_H };
    return r;
}

// 「完成」按鈕矩形
static Rectangle done_button_rect(void)
{
    Rectangle r = { (SCREEN_WIDTH - DONE_BTN_W) / 2.0f, (float)DONE_BTN_Y,
                    (float)DONE_BTN_W, (float)DONE_BTN_H };
    return r;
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

// 繪製帶懸停效果的大按鈕（滑鼠移上去：背景提亮 + 白框 + 文字變白）
static void draw_hover_button(Rectangle r, const char *text, int fontSize, Color accent, bool hover)
{
    Color bg = hover ? (Color){ 75, 75, 110, 245 } : (Color){ 48, 48, 70, 235 };
    DrawRectangleRec(r, bg);
    DrawRectangleLinesEx(r, 3, hover ? WHITE : accent);
    int tw = measure_text(text, fontSize);
    draw_text(text, (int)(r.x + r.width / 2 - tw / 2),
              (int)(r.y + r.height / 2 - fontSize / 2 - 2), fontSize,
              hover ? WHITE : RAYWHITE);
}

// 繪製主選單畫面（標題 + 大按鈕，滑鼠懸停效果）
static void draw_menu(const Game *g)
{
    Vector2 mouse = GetMousePosition();

    // 標題
    const char *title = "貓咪大戰爭";
    int tw = measure_text(title, 64);
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 120, 64, (Color){ 60, 60, 90, 255 });

    // 副標題
    const char *sub = "挑好貓咪、選個關卡，出發！";
    int sw = measure_text(sub, 24);
    draw_text(sub, (SCREEN_WIDTH - sw) / 2, 232, 24, (Color){ 110, 110, 140, 255 });

    // 四顆大按鈕：選擇角色 / 開始遊戲 / 貓咪抽蛋 / 升級
    const char *labels[MAIN_BTN_COUNT] = { "選擇角色", "開始遊戲", "貓咪抽蛋", "升級" };
    Color accents[MAIN_BTN_COUNT] = {
        { 120, 200, 140, 255 },  // 選擇角色：綠
        { 90, 160, 230, 255 },   // 開始遊戲：藍
        { 175, 115, 220, 255 },  // 貓咪抽蛋：紫
        { 230, 175, 80, 255 },   // 升級：橘金
    };
    for (int i = 0; i < MAIN_BTN_COUNT; i++)
    {
        Rectangle r = main_button_rect(i);
        bool hover = CheckCollisionPointRec(mouse, r);
        draw_hover_button(r, labels[i], 34, accents[i], hover);
    }

    // 右上角：共用經驗池（粗體，讓玩家一眼看到累積多少經驗）
    char expBuf[48];
    snprintf(expBuf, sizeof(expBuf), "經驗: %d", g->exp);
    int ew = measure_text_bold(expBuf, 26);
    draw_text_bold(expBuf, SCREEN_WIDTH - ew - 24, 24, 26, (Color){ 90, 200, 170, 255 });
}

// ===== 貓咪升級畫面 =====
// 12 張卡片排 4 欄 × 3 列；點卡片花共用經驗幫該貓升級。

#define UP_CARD_W 280
#define UP_CARD_H 150
#define UP_CARD_GAP 16
#define UP_CARD_COLS 4
#define UP_CARD_Y0 130.0f

// 第 i 張升級卡片的矩形
static Rectangle upgrade_card_rect(int i)
{
    int col = i % UP_CARD_COLS;
    int row = i / UP_CARD_COLS;
    float totalW = UP_CARD_COLS * UP_CARD_W + (UP_CARD_COLS - 1) * UP_CARD_GAP;
    float startX = (SCREEN_WIDTH - totalW) / 2.0f;
    Rectangle r = {
        startX + col * (UP_CARD_W + UP_CARD_GAP),
        UP_CARD_Y0 + row * (UP_CARD_H + UP_CARD_GAP),
        (float)UP_CARD_W, (float)UP_CARD_H
    };
    return r;
}

// 取某隻貓 1 級（原始、未升級）的 HP／攻擊，供升級預覽顯示。
static void unit_base_stats(UnitType type, int *hp, int *atk)
{
    Unit tmp;
    unit_init(&tmp, type, 1, 0.0f, 0.0f);
    *hp = tmp.maxHp;
    *atk = tmp.attack;
}

// 繪製升級畫面（標題 + 經驗池 + 12 張貓咪卡片 + 說明）
static void draw_upgrade(const Game *g)
{
    Vector2 mouse = GetMousePosition();

    // 標題
    const char *title = "貓咪升級";
    int tw = measure_text(title, 44);
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 30, 44, (Color){ 60, 60, 90, 255 });

    // 說明（數字隨 unit.c 的 healthPerLevel／attackPerLevel 自動更新）
    int hpPer = 0, atkPer = 0;
    unit_level_bonus_per(&hpPer, &atkPer);
    char subBuf[64];
    snprintf(subBuf, sizeof(subBuf), "花經驗幫貓咪升級，每級 HP +%d、攻擊 +%d", hpPer, atkPer);
    int sw = measure_text(subBuf, 22);
    draw_text(subBuf, (SCREEN_WIDTH - sw) / 2, 88, 22, (Color){ 110, 110, 140, 255 });

    // 右上角：共用經驗池（粗體）
    char poolBuf[48];
    snprintf(poolBuf, sizeof(poolBuf), "經驗池: %d", g->exp);
    int pw = measure_text_bold(poolBuf, 30);
    draw_text_bold(poolBuf, SCREEN_WIDTH - pw - 24, 30, 30, (Color){ 90, 200, 170, 255 });

    for (int i = 0; i < NUM_PLAYER_CATS; i++)
    {
        UnitType ct = (UnitType)i;
        Rectangle r = upgrade_card_rect(i);
        bool unlocked = g->catUnlocked[i];
        int lv = g->catLevel[i];
        if (lv < 1) lv = 1;  // 防呆：存檔異常時至少顯示 1 級
        bool maxed = (lv >= CAT_MAX_LEVEL);
        int cost = game_cat_upgrade_cost(g, i);
        bool hover = CheckCollisionPointRec(mouse, r);

        // 未解鎖：整片灰暗
        if (!unlocked)
        {
            DrawRectangleRec(r, (Color){ 40, 40, 52, 235 });
            DrawRectangleLinesEx(r, 3, (Color){ 70, 70, 90, 255 });
            const char *lock = "尚未解鎖";
            int lw = measure_text(lock, 22);
            draw_text(lock, (int)(r.x + UP_CARD_W / 2 - lw / 2),
                      (int)(r.y + UP_CARD_H / 2 - 13), 22, (Color){ 130, 130, 155, 255 });
            continue;
        }

        // 背景：滿級偏金、懸停提亮
        Color bg = maxed ? (Color){ 88, 76, 46, 245 } : (Color){ 48, 48, 70, 235 };
        if (hover) bg = maxed ? (Color){ 112, 98, 60, 250 } : (Color){ 72, 72, 104, 245 };
        DrawRectangleRec(r, bg);
        Color border = maxed ? (Color){ 230, 175, 80, 255 } : (Color){ 95, 95, 115, 255 };
        if (hover) border = WHITE;
        DrawRectangleLinesEx(r, 3, border);

        // 色塊圖示（左上）
        int swatch = 40;
        Rectangle sw = { r.x + 14, r.y + 14, (float)swatch, (float)swatch };
        DrawRectangleRec(sw, unit_color(ct));
        DrawRectangleLinesEx(sw, 2, DARKGRAY);

        // 名稱（圖示右側）＋ 等級（右上）
        const char *name = unit_name(ct);
        draw_text(name, (int)(r.x + 66), (int)(r.y + 18), 26, RAYWHITE);

        char lvBuf[24];
        snprintf(lvBuf, sizeof(lvBuf), "Lv %d/%d", lv, CAT_MAX_LEVEL);
        int lvw = measure_text(lvBuf, 22);
        draw_text(lvBuf, (int)(r.x + UP_CARD_W - lvw - 14), (int)(r.y + 20), 22,
                  maxed ? (Color){ 230, 175, 80, 255 } : (Color){ 150, 200, 255, 255 });

        // HP／攻擊預覽：目前 → 下一級（滿級只顯示目前值）。
        // 固定加成：每級 +hpPer／+atkPer（數值來自 unit.c）。補血貓不攻擊，只顯示 HP。
        int baseHp = 0, baseAtk = 0;
        unit_base_stats(ct, &baseHp, &baseAtk);
        int hpNow  = baseHp + (lv - 1) * hpPer;
        int atkNow = baseAtk + (lv - 1) * atkPer;

        char statBuf[64];
        if (ct == UNIT_CAT_HEALER)
        {
            if (maxed) snprintf(statBuf, sizeof(statBuf), "HP %d", hpNow);
            else       snprintf(statBuf, sizeof(statBuf), "HP %d→%d", hpNow, hpNow + hpPer);
        }
        else if (maxed)
        {
            snprintf(statBuf, sizeof(statBuf), "HP %d   攻擊 %d", hpNow, atkNow);
        }
        else
        {
            snprintf(statBuf, sizeof(statBuf), "HP %d→%d  攻擊 %d→%d",
                     hpNow, hpNow + hpPer, atkNow, atkNow + atkPer);
        }
        draw_text(statBuf, (int)(r.x + 14), (int)(r.y + 68), 19, LIGHTGRAY);

        // 費用／滿級／經驗不足
        int cy = (int)(r.y + 104);
        if (maxed)
        {
            const char *m = "已滿級";
            int mw = measure_text(m, 24);
            draw_text(m, (int)(r.x + UP_CARD_W / 2 - mw / 2), cy, 24,
                      (Color){ 230, 175, 80, 255 });
        }
        else
        {
            char costBuf[32];
            snprintf(costBuf, sizeof(costBuf), "升級 %d 經驗", cost);
            bool afford = (g->exp >= cost);
            int cw2 = measure_text(costBuf, 22);
            draw_text(costBuf, (int)(r.x + UP_CARD_W / 2 - cw2 / 2), cy, 22,
                      afford ? (Color){ 120, 220, 140, 255 }   // 付得起：綠
                             : (Color){ 200, 100, 100, 255 }); // 付不起：紅
        }
    }

    // 底部說明
    const char *hint = "點擊卡片花經驗升級";
    int hw = measure_text(hint, 20);
    draw_text(hint, (SCREEN_WIDTH - hw) / 2, 640, 20, (Color){ 130, 130, 155, 255 });
    const char *hint2 = "E 返回";
    int h2w = measure_text(hint2, 20);
    draw_text(hint2, (SCREEN_WIDTH - h2w) / 2, 668, 20, (Color){ 130, 130, 155, 255 });
}

// 公開給 main.c：升級畫面點到哪個貓咪卡片？回傳索引 0～NUM_PLAYER_CATS-1，無則 -1
int menu_upgrade_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
    {
        if (CheckCollisionPointRec(p, upgrade_card_rect(i)))
            return i;
    }
    return -1;
}

// 繪製角色選擇畫面（挑最多 10 隻貓 + 完成按鈕）
static void draw_cat_select(const Game *g)
{
    Vector2 mouse = GetMousePosition();

    // 標題
    const char *title = "角色選擇";
    int tw = measure_text(title, 44);
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 40, 44, (Color){ 60, 60, 90, 255 });

    // 說明 + 目前選取數量
    const char *label = "最多選 5 隻出擊貓咪";
    int lw = measure_text(label, 22);
    draw_text(label, (SCREEN_WIDTH - lw) / 2, 96, 22, (Color){ 110, 110, 140, 255 });

    int picked = 0;
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
        if (g->catPicked[i]) picked++;

    char countBuf[32];
    snprintf(countBuf, sizeof(countBuf), "已選 %d / %d", picked, NUM_SPAWN_BUTTONS);
    int cw = measure_text(countBuf, 24);
    Color countColor = (picked >= NUM_SPAWN_BUTTONS)
                     ? (Color){ 220, 140, 60, 255 }   // 已滿：橘
                     : (Color){ 90, 160, 230, 255 };  // 未滿：藍
    draw_text(countBuf, (SCREEN_WIDTH - cw) / 2, 118, 24, countColor);

    // 貓咪卡片
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
    {
        UnitType ct = (UnitType)i;
        Rectangle r = cat_card_rect(i);
        bool isPicked = g->catPicked[i];
        bool unlocked = g->catUnlocked[i];
        bool hover = CheckCollisionPointRec(mouse, r);

        // 未解鎖：整片灰暗，只顯示「尚未解鎖」
        if (!unlocked)
        {
            DrawRectangleRec(r, (Color){ 40, 40, 52, 235 });
            DrawRectangleLinesEx(r, 3, (Color){ 70, 70, 90, 255 });
            const char *lock = "尚未解鎖";
            int lw2 = measure_text(lock, 22);
            draw_text(lock, (int)(r.x + CAT_CARD_W / 2 - lw2 / 2),
                      (int)(r.y + CAT_CARD_H / 2 - 13), 22, (Color){ 130, 130, 155, 255 });
            continue;
        }

        // 背景：已選偏綠、懸停提亮
        Color bg = isPicked ? (Color){ 60, 95, 72, 245 } : (Color){ 48, 48, 70, 235 };
        if (hover) bg = isPicked ? (Color){ 82, 125, 98, 250 } : (Color){ 72, 72, 104, 245 };
        DrawRectangleRec(r, bg);
        Color border = isPicked ? (Color){ 120, 220, 140, 255 } : (Color){ 95, 95, 115, 255 };
        if (hover) border = WHITE;
        DrawRectangleLinesEx(r, 3, border);

        // 色塊圖示（上方置中）
        int sw = 44;
        Rectangle swatch = { r.x + (CAT_CARD_W - sw) / 2.0f, r.y + 12, (float)sw, (float)sw };
        DrawRectangleRec(swatch, unit_color(ct));
        DrawRectangleLinesEx(swatch, 2, DARKGRAY);

        // 名稱
        const char *name = unit_name(ct);
        int nw = measure_text(name, 24);
        draw_text(name, (int)(r.x + CAT_CARD_W / 2 - nw / 2), (int)(r.y + 62), 24, RAYWHITE);

        // 等級（右上角）：讓玩家一眼看出哪隻貓練等了
        char lvBuf[16];
        snprintf(lvBuf, sizeof(lvBuf), "Lv %d", g->catLevel[i]);
        int lvw = measure_text(lvBuf, 18);
        draw_text(lvBuf, (int)(r.x + CAT_CARD_W - lvw - 8), (int)(r.y + 8), 18,
                  (Color){ 150, 200, 255, 255 });

        // 費用 或 已選
        if (isPicked)
        {
            const char *p = "已選";
            int pw = measure_text(p, 20);
            draw_text(p, (int)(r.x + CAT_CARD_W / 2 - pw / 2), (int)(r.y + 92), 20,
                      (Color){ 120, 220, 140, 255 });
        }
        else
        {
            char buf[24];
            snprintf(buf, sizeof(buf), "費用 %d", unit_cost(ct));
            int bw = measure_text(buf, 18);
            draw_text(buf, (int)(r.x + CAT_CARD_W / 2 - bw / 2), (int)(r.y + 94), 18, GOLD);
        }
    }

    // 完成按鈕（回主選單）
    Rectangle dr = done_button_rect();
    bool doneHover = CheckCollisionPointRec(mouse, dr);
    draw_hover_button(dr, "完成", 28, (Color){ 120, 200, 140, 255 }, doneHover);

    // 提示
    const char *hint = "Esc 返回";
    int hw = measure_text(hint, 18);
    draw_text(hint, (SCREEN_WIDTH - hw) / 2, 648, 18, (Color){ 130, 130, 160, 255 });
}

// 繪製關卡（難度）選擇畫面：中央大卡片 + 左右箭頭切換 + 開始／上一頁按鈕
static void draw_difficulty(const Game *g)
{
    Vector2 mouse = GetMousePosition();
    Difficulty d = g->menuDiff;
    Color accent = difficulty_color(d);

    // 標題
    const char *title = "關卡選擇";
    int tw = measure_text(title, 48);
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 40, 48, (Color){ 60, 60, 90, 255 });

    // 操作提示
    const char *hint = "用左右箭頭切換關卡";
    int hw = measure_text(hint, 22);
    draw_text(hint, (SCREEN_WIDTH - hw) / 2, 104, 22, (Color){ 120, 120, 150, 255 });

    // 中央大卡片（難度代表色框）
    Rectangle card = diff_card_rect();
    DrawRectangleRec(card, (Color){ 48, 48, 70, 240 });
    DrawRectangleLinesEx(card, 4, accent);

    // 難度名稱（大字）
    const char *name = difficulty_name(d);
    int nw = measure_text(name, 64);
    draw_text(name, (int)(card.x + card.width / 2 - nw / 2), (int)(card.y + 36), 64, accent);

    // 描述（大字）
    const char *desc = difficulty_desc(d);
    int dw2 = measure_text(desc, 30);
    draw_text(desc, (int)(card.x + card.width / 2 - dw2 / 2), (int)(card.y + 142), 30, RAYWHITE);

    // 敵人預覽（大字）
    char preview[128];
    difficulty_enemy_preview(d, preview, sizeof(preview));
    int pw = measure_text(preview, 26);
    draw_text(preview, (int)(card.x + card.width / 2 - pw / 2), (int)(card.y + 198), 26,
              (Color){ 150, 190, 230, 255 });

    // 位置指示（例如 2 / 5）
    char posBuf[16];
    snprintf(posBuf, sizeof(posBuf), "%d / %d", d + 1, NUM_DIFFICULTIES);
    int pw2 = measure_text(posBuf, 24);
    draw_text(posBuf, (int)(card.x + card.width / 2 - pw2 / 2), (int)(card.y + 262), 24, GRAY);

    // 左右箭頭按鈕（三角形，懸停提亮）
    for (int side = 0; side < 2; side++)
    {
        Rectangle ar = diff_arrow_rect(side);
        bool hover = CheckCollisionPointRec(mouse, ar);
        DrawRectangleRec(ar, hover ? (Color){ 75, 75, 110, 245 } : (Color){ 48, 48, 70, 235 });
        DrawRectangleLinesEx(ar, 3, hover ? WHITE : accent);
        Color tri = hover ? WHITE : accent;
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
    if (unlocked)
        draw_hover_button(sr, "開始遊戲", 34, accent, sHover);
    else
    {
        draw_hover_button(sr, "尚未解鎖", 30, (Color){ 110, 110, 130, 255 }, false);
        const char *lockHint = "尚未解鎖，先通關上一個難度";
        int lhw = measure_text(lockHint, 20);
        draw_text(lockHint, (int)(sr.x + sr.width / 2 - lhw / 2),
                  (int)(sr.y + sr.height + 8), 20, (Color){ 150, 150, 175, 255 });
    }

    // 回主選單按鈕
    Rectangle br = diff_back_rect();
    bool bHover = CheckCollisionPointRec(mouse, br);
    draw_hover_button(br, "回主選單", 26, (Color){ 150, 150, 180, 255 }, bHover);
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

    // 標題
    const char *title = "貓咪抽蛋";
    int tw = measure_text(title, 48);
    draw_text(title, (SCREEN_WIDTH - tw) / 2, 60, 48, (Color){ 60, 60, 90, 255 });

    // 說明
    const char *desc = "花 10 罐頭隨機解鎖一隻新貓咪";
    int dw = measure_text(desc, 24);
    draw_text(desc, (SCREEN_WIDTH - dw) / 2, 140, 24, (Color){ 110, 110, 140, 255 });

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
    draw_text(statBuf, (SCREEN_WIDTH - sw2) / 2, 244, 22, (Color){ 110, 110, 140, 255 });

    // 抽一次按鈕
    Rectangle dr = gacha_draw_rect();
    bool hover = CheckCollisionPointRec(mouse, dr);
    draw_hover_button(dr, "抽一次", 36, (Color){ 175, 115, 220, 255 }, hover);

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
                      (Color){ 120, 220, 140, 255 });
        }
        else
        {
            draw_text(res, (SCREEN_WIDTH - measure_text(res, 30)) / 2, 460, 30, RED);
        }
    }

    // 返回按鈕
    Rectangle br = gacha_back_rect();
    bool bHover = CheckCollisionPointRec(mouse, br);
    draw_hover_button(br, "返回", 26, (Color){ 150, 150, 180, 255 }, bHover);

    // 提示
    const char *hint = "Esc 回選單";
    int hw = measure_text(hint, 18);
    draw_text(hint, (SCREEN_WIDTH - hw) / 2, SCREEN_HEIGHT - 28, 18,
              (Color){ 130, 130, 160, 255 });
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
// 0=選擇角色, 1=開始遊戲, 2=貓咪抽蛋, 3=升級, 無則 -1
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
int menu_cat_hit(float mx, float my)
{
    Vector2 p = { mx, my };
    for (int i = 0; i < NUM_PLAYER_CATS; i++)
    {
        if (CheckCollisionPointRec(p, cat_card_rect(i)))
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

// 公開給 main.c：點到錢包升級按鈕？0=是, -1=否
int menu_wallet_hit(float mx, float my)
{
    float dx = mx - WALLET_CX;
    float dy = my - WALLET_CY;
    if (dx * dx + dy * dy <= WALLET_RADIUS * WALLET_RADIUS) return 0;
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

void game_render(const Game *g)
{
    init_font();
    init_assets();

    // 選單類狀態各畫各的，不進戰場
    if (g->state == STATE_MENU)
    {
        ClearBackground((Color){ 235, 235, 245, 255 });
        draw_menu(g);
        return;
    }
    if (g->state == STATE_CAT_SELECT)
    {
        ClearBackground((Color){ 235, 235, 245, 255 });
        draw_cat_select(g);
        return;
    }
    if (g->state == STATE_DIFFICULTY)
    {
        ClearBackground((Color){ 235, 235, 245, 255 });
        draw_difficulty(g);
        return;
    }
    if (g->state == STATE_GACHA)
    {
        ClearBackground((Color){ 235, 235, 245, 255 });
        draw_gacha(g);
        return;
    }
    if (g->state == STATE_UPGRADE)
    {
        ClearBackground((Color){ 235, 235, 245, 255 });
        draw_upgrade(g);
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

    // UI 頂部列：優先使用頂部列貼圖（1280x44），無圖退回深色半透明列
    if (sprTopbar.ok)
    {
        DrawTexturePro(sprTopbar.tex,
                       (Rectangle){ 0, 0, (float)SCREEN_WIDTH, 44 },
                       (Rectangle){ 0, 0, (float)SCREEN_WIDTH, 44 },
                       (Vector2){ 0, 0 }, 0.0f, WHITE);
    }
    else
    {
        DrawRectangle(0, 0, SCREEN_WIDTH, 44, (Color){ 40, 40, 60, 200 });
    }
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

    // 共用經驗池：右上角、金錢下方（粗體）
    snprintf(buf, sizeof(buf), "經驗: %d", g->exp);
    int ew2 = measure_text_bold(buf, 20);
    draw_text_bold(buf, SCREEN_WIDTH - ew2 - 20, 42, 20, (Color){ 90, 200, 170, 255 });

    // 錢包升級按鈕（左下角圓形）：顯示等級與下一級費用
    {
        Vector2 wmouse = GetMousePosition();
        float dx = wmouse.x - WALLET_CX;
        float dy = wmouse.y - WALLET_CY;
        bool wHover = (dx * dx + dy * dy) <= WALLET_RADIUS * WALLET_RADIUS;
        
        // 圓形背景
        Color circleColor = wHover ? (Color){ 250, 210, 110, 255 } : (Color){ 230, 190, 90, 255 };
        DrawCircle((int)WALLET_CX, (int)WALLET_CY, (int)WALLET_RADIUS, circleColor);
        DrawCircleLines((int)WALLET_CX, (int)WALLET_CY, (int)WALLET_RADIUS, 
                        wHover ? WHITE : (Color){ 180, 140, 60, 255 });
        
        // 等級文字（圓形中央）
        char lvBuf[16];
        snprintf(lvBuf, sizeof(lvBuf), "Lv%d", g->walletLevel);
        int lw = measure_text(lvBuf, 20);
        draw_text(lvBuf, (int)(WALLET_CX - lw / 2), (int)(WALLET_CY - 12), 20, 
                  (Color){ 60, 40, 20, 255 });
        
        // 升級費用（圓形下方）
        char costBuf[32];
        if (g->walletLevel >= WALLET_MAX_LEVEL)
            snprintf(costBuf, sizeof(costBuf), "已滿級");
        else
            snprintf(costBuf, sizeof(costBuf), "$%d", game_wallet_next_cost(g));
        int cw = measure_text(costBuf, 16);
        draw_text(costBuf, (int)(WALLET_CX - cw / 2), (int)(WALLET_CY + 10), 16, 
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
        DrawRectangle(bx - 24, by - 10, bw + 48, 54, (Color){ 200, 60, 60, 190 });
        DrawRectangleLines(bx - 24, by - 10, bw + 48, 54, WHITE);
        draw_text(eventText, bx, by, 34, WHITE);
    }

    // 勝負畫面（訊息 + 提示 + 兩顆按鈕：重新開始／回主選單）
    if (g->state == STATE_WIN || g->state == STATE_LOSE)
    {
        bool win = (g->state == STATE_WIN);
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){ 0, 0, 0, 120 });
        const char *msg = win ? "勝利！按 R 重新開始" : "失敗... 按 R 重新開始";
        int tw = measure_text(msg, 40);
        draw_text(msg, (SCREEN_WIDTH - tw) / 2, 280, 40, win ? GOLD : RED);
        const char *hint = "按 R 重新開始／Esc 回主選單";
        int hw = measure_text(hint, 22);
        draw_text(hint, (SCREEN_WIDTH - hw) / 2, 356, 22, LIGHTGRAY);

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
            draw_text(rBuf, (SCREEN_WIDTH - rw) / 2, 392, 26, GOLD);
        }

        // 按鈕（滑鼠點按亦可，與 R／Esc 等效）
        Vector2 mouse = GetMousePosition();
        const char *labels[2] = { "重新開始", "回主選單" };
        for (int i = 0; i < 2; i++)
        {
            Rectangle r = result_button_rect(i);
            bool hover = CheckCollisionPointRec(mouse, r);
            draw_hover_button(r, labels[i], 28,
                              i == 0 ? (Color){ 90, 160, 230, 255 }
                                     : (Color){ 150, 150, 180, 255 },
                              hover);
        }
    }
}