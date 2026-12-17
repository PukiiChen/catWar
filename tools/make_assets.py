# make_assets.py - Cat War Y2K 像素風素材產生器
# 用法: python tools/make_assets.py
# 輸出: assets/*.png（背景、單位、基地、UI）
import math
import os
import random
from PIL import Image, ImageEnhance

random.seed(20260611)  # 固定種子，結果可重現

OUT = os.path.join(os.path.dirname(__file__), "..", "assets")

# ===== Y2K 调色盘 =====
SKY_STOPS = [  # (y, 颜色) 由上至下的天空色带
    (0,   (0x14, 0x10, 0x34)),
    (150, (0x2C, 0x1E, 0x6E)),
    (290, (0x5A, 0x2F, 0xA8)),
    (410, (0xA6, 0x3C, 0xC6)),
    (500, (0xE8, 0x5D, 0x9E)),
    (560, (0xFF, 0x8E, 0x6E)),
]
STAR_COLS = [(255, 255, 255), (0x9E, 0xEF, 0xFF), (0xFF, 0xD1, 0xF4)]
SUN_TOP = (0xFF, 0xE9, 0x5C)
SUN_BOT = (0xFF, 0x5E, 0x8A)
CLOUD_HI = (0xFF, 0xF3, 0xFA)
CLOUD_LO = (0xE8, 0xA8, 0xD0)
HILL_A = (0x3A, 0x25, 0x66)
HILL_B = (0x2A, 0x1A, 0x4E)
GRASS_EDGE = (0x1E, 0x5C, 0x24)
GRASS_HI = (0x6F, 0xD4, 0x4E)
GRASS_MID = (0x4E, 0xB8, 0x3C)
GRASS_DK = (0x2E, 0x8C, 0x34)
FLOWERS = [(0xFF, 0x7E, 0xB0), (0xFF, 0xE9, 0x5C), (0x9E, 0xEF, 0xFF)]

BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


class C:
    """小型像素画布"""

    def __init__(self, w, h):
        self.w, self.h = w, h
        self.im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        self.px = self.im.load()

    def set(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[x, y] = c if len(c) == 4 else c + (255,)

    def rect(self, x, y, w, h, c):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                self.set(xx, yy, c)

    def hline(self, x, y, w, c):
        self.rect(x, y, w, 1, c)

    def vline(self, x, y, h, c):
        self.rect(x, y, 1, h, c)

    def ellipse(self, cx, cy, rx, ry, c):
        for yy in range(cy - ry, cy + ry + 1):
            for xx in range(cx - rx, cx + rx + 1):
                if ((xx - cx) / rx) ** 2 + ((yy - cy) / ry) ** 2 <= 1.0:
                    self.set(xx, yy, c)

    def tri(self, x0, y0, x1, y1, x2, y2, c):
        """简单填充三角形（扫描线）"""
        pts = sorted([(y0, x0), (y1, x1), (y2, x2)])
        for yy in range(pts[0][0], pts[2][0] + 1):
            xs = []
            for a, b in ((pts[0], pts[1]), (pts[1], pts[2]), (pts[0], pts[2])):
                if a[0] == b[0]:
                    continue
                if a[0] <= yy <= b[0]:
                    t = (yy - a[0]) / (b[0] - a[0])
                    xs.append(a[1] + t * (b[1] - a[1]))
            if len(xs) >= 2:
                self.hline(int(min(xs)), yy, int(max(xs) - min(xs) + 1), c)

    def outline(self, c):
        """自动描边：与已填像素相邻的透明像素上颜色"""
        filled = {(x, y) for y in range(self.h) for x in range(self.w)
                  if self.px[x, y][3] > 0}
        add = []
        for (x, y) in filled:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                n = (x + dx, y + dy)
                if n not in filled and 0 <= n[0] < self.w and 0 <= n[1] < self.h:
                    add.append(n)
        for (x, y) in add:
            self.px[x, y] = c

    def paste(self, other, dx, dy):
        for y in range(other.h):
            for x in range(other.w):
                p = other.px[x, y]
                if p[3] > 0:
                    self.set(dx + x, dy + y, p)

    def save(self, path):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        self.im.save(path)
        print("  ->", os.path.relpath(path))


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


# ===== 背景 1280x720 =====
def make_bg():
    # 优先使用使用者提供的照片 (tools/bg_source.jpg) 做像素化背景
    src = os.path.join(os.path.dirname(__file__), "bg_source.jpg")
    if os.path.exists(src):
        img = Image.open(src).convert("RGB")
        w, h = img.size
        target = 1280 / 720
        if w / h > target:  # 裁切置中至 16:9
            nw = int(h * target)
            img = img.crop(((w - nw) // 2, 0, (w + nw) // 2, h))
        else:
            nh = int(w / target)
            img = img.crop((0, (h - nh) // 2, w, (h + nh) // 2))
        scale = 4  # 像素化: 縮小 -> 放大 -> 色階量化
        small = img.resize((1280 // scale, 720 // scale), Image.LANCZOS)
        img = small.resize((1280, 720), Image.NEAREST)
        img = img.quantize(colors=48, method=Image.MEDIANCUT, dither=Image.Dither.NONE)
        img = img.convert("RGB")
        path = os.path.join(OUT, "bg.png")
        img.save(path)
        print("  ->", os.path.relpath(path))
        return
    c = C(1280, 720)
    ground_y = 560

    # 天空：色带之间用 Bayer 4x4 抖动渐变
    for y in range(ground_y):
        for i in range(len(SKY_STOPS) - 1):
            y0, c0 = SKY_STOPS[i]
            y1, c1 = SKY_STOPS[i + 1]
            if y0 <= y <= y1:
                t = (y - y0) / (y1 - y0)
                for x in range(1280):
                    th = (BAYER[y % 4][x % 4] + 0.5) / 16.0
                    c.set(x, y, c1 if t > th else c0)
                break

    # 星星（上半部）+ 十字闪光
    for _ in range(140):
        x, y = random.randrange(1280), random.randrange(10, 300)
        c.set(x, y, random.choice(STAR_COLS))
    for _ in range(9):
        x, y = random.randrange(20, 1260), random.randrange(20, 260)
        col = random.choice(STAR_COLS)
        for dx, dy in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)):
            c.set(x + dx, y + dy, col)

    # 复古太阳：黄→粉渐变，下半部横纹镂空
    scx, scy, r = 640, 505, 85
    for y in range(scy - r, scy + r + 1):
        if y > scy and (y % 8) < 3:
            continue  # 横纹缝隙
        half = int(math.sqrt(max(0, r * r - (y - scy) ** 2)))
        col = lerp(SUN_TOP, SUN_BOT, (y - (scy - r)) / (2.0 * r))
        c.hline(scx - half, y, half * 2 + 1, col)

    # 远山两层剪影
    for x in range(1280):
        h1 = 34 + 22 * math.sin(x * 0.006 + 1.2) + 10 * math.sin(x * 0.017)
        h2 = 20 + 14 * math.sin(x * 0.009 + 4.0) + 7 * math.sin(x * 0.023 + 2)
        for y in range(int(ground_y - h1), ground_y):
            c.set(x, y, HILL_A)
        for y in range(int(ground_y - h2), ground_y):
            c.set(x, y, HILL_B)

    # 像素云（平顶、双色）
    def cloud(cx, cy, w):
        rows = [(int(w * 0.55), 3, -int(w * 0.27)), (w, 4, -w // 2),
                (int(w * 0.8), 3, -int(w * 0.4))]
        yy = cy
        for i, (rw, rh, off) in enumerate(rows):
            col = CLOUD_HI if i < 2 else CLOUD_LO
            c.rect(cx + off, yy, rw, rh, col)
            yy += rh

    cloud(210, 120, 120)
    cloud(520, 78, 90)
    cloud(920, 150, 140)
    cloud(1120, 66, 80)
    cloud(720, 230, 100)

    # 地面：上缘深色线 + 高光，草地棋盘抖动渐深
    c.hline(0, ground_y, 1280, GRASS_EDGE)
    c.hline(0, ground_y + 1, 1280, GRASS_HI)
    for y in range(ground_y + 2, 720):
        t = (y - ground_y) / 160.0
        for x in range(1280):
            base = GRASS_MID if (x + y) % 2 == 0 else GRASS_HI
            dk = GRASS_DK if (x + y) % 2 == 0 else GRASS_MID
            th = (BAYER[y % 4][x % 4] + 0.5) / 16.0
            c.set(x, y, dk if t > th + 0.35 else base)

    # 草簇与小花
    for _ in range(220):
        x, y = random.randrange(1280), random.randrange(575, 715)
        c.vline(x, y, random.randrange(2, 4), GRASS_DK if random.random() < 0.6 else GRASS_HI)
    for _ in range(46):
        x, y = random.randrange(10, 1270), random.randrange(580, 712)
        col = random.choice(FLOWERS)
        c.set(x, y, col)
        c.set(x, y + 1, GRASS_DK)

    c.save(os.path.join(OUT, "bg.png"))


# ===== 单位猫（32x32，向右，2 帧走路）=====
# 每种猫一组配色；tank/ranged/enemy 在基本造型上加配件
CAT_PAL = {
    "basic":  dict(out=(0x3A, 0x24, 0x17), body=(0xF5, 0xA2, 0x4B),
                   belly=(0xFF, 0xE3, 0xB8), stripe=(0xD9, 0x7F, 0x2E),
                   eye=(0x2A, 0x1A, 0x10), nose=(0xE8, 0x5D, 0x75),
                   ear_in=(0xFF, 0xB3, 0xC0)),
    "tank":   dict(out=(0x33, 0x20, 0x12), body=(0xC9, 0x7A, 0x3A),
                   belly=(0xF0, 0xC8, 0x90), stripe=(0x9E, 0x5A, 0x26),
                   eye=(0x2A, 0x1A, 0x10), nose=(0xE8, 0x5D, 0x75),
                   ear_in=(0xFF, 0xB3, 0xC0)),
    "ranged": dict(out=(0x4A, 0x3A, 0x2A), body=(0xF7, 0xF3, 0xE8),
                   belly=(0xFF, 0xFF, 0xFF), stripe=(0xE0, 0xD4, 0xC0),
                   eye=(0x2A, 0x1A, 0x10), nose=(0xE8, 0x5D, 0x75),
                   ear_in=(0xFF, 0xB3, 0xC0)),
    "enemy":  dict(out=(0x24, 0x20, 0x34), body=(0x8E, 0x8A, 0xA8),
                   belly=(0xC8, 0xC4, 0xD8), stripe=(0x6A, 0x5A, 0x9E),
                   eye=(0xFF, 0x4E, 0x5A), nose=(0x3A, 0x34, 0x50),
                   ear_in=(0x6A, 0x5A, 0x9E)),
}


def make_cat(kind, frame):
    p = CAT_PAL[kind]
    c = C(32, 32)
    enemy = (kind == "enemy")

    # 頭（大、chibi）與身體
    hx, hy, hr = (21, 13, 6) if enemy else (21, 12, 7)
    bx, by = 12, 23
    brx, bry = (10, 7) if (enemy or kind == "tank") else (9, 6)
    c.ellipse(bx, by, brx, bry, p["body"])
    c.ellipse(hx, hy, hr, hr, p["body"])

    # 耳朵（往下延伸接到頭頂）
    if not enemy:
        for ex in (15, 24):
            c.set(ex + 1, 2, p["body"])
            c.hline(ex, 3, 3, p["body"])
            for yy in range(4, 8):
                c.hline(ex, yy, 4, p["body"])
            c.set(ex + 1, 4, p["ear_in"])
            c.set(ex + 1, 5, p["ear_in"])
    else:  # 敵人小耳
        c.hline(16, 8, 3, p["body"])
        c.hline(16, 9, 3, p["body"])
        c.hline(24, 8, 3, p["body"])
        c.hline(24, 9, 3, p["body"])

    # 尾巴（往後上捲，逐列連續）
    for ty, tx, tw in ((21, 3, 2), (20, 2, 2), (19, 2, 2), (18, 2, 2),
                       (17, 2, 2), (16, 2, 2), (15, 3, 2), (14, 4, 2), (13, 5, 2)):
        c.hline(tx, ty, tw, p["body"])
    c.set(5, 13, p["stripe"])
    c.set(6, 13, p["stripe"])

    # 肚皮與背紋
    c.ellipse(bx - 1, by + 2, 6, 3, p["belly"])
    c.hline(8, 18, 3, p["stripe"])
    c.hline(12, 17, 3, p["stripe"])

    # 腿（2px 寬，兩幀交替抬起）
    lifts = [0, 1, 0, 1] if frame == 0 else [1, 0, 1, 0]
    for lx, lift in zip((5, 9, 15, 18), lifts):
        c.rect(lx, 27, 2, 5 - lift, p["body"])
        c.rect(lx, 31 - lift, 2, 1, p["stripe"])

    # 臉：眼、鼻、嘴
    ey = 11 if not enemy else 12
    c.rect(23, ey, 2, 2, p["eye"])
    c.set(23, ey, (255, 255, 255))  # 眼神光
    if enemy:  # 憤怒眉毛
        c.set(22, ey - 2, p["out"])
        c.set(23, ey - 2, p["out"])
        c.set(24, ey - 1, p["out"])
    if enemy:
        c.set(27, ey + 2, p["nose"])
        c.hline(24, ey + 4, 2, p["out"])
        c.hline(24, ey + 5, 2, (255, 255, 255))  # 尖牙
    else:
        c.set(28, ey + 2, p["nose"])
        c.hline(26, ey + 4, 2, p["out"])

    # 配件
    if kind == "tank":  # 頭盔
        for yy in range(5, 10):
            half = int(math.sqrt(max(0, hr * hr - (yy - hy) ** 2)))
            if half > 0:
                c.hline(hx - half, yy, half * 2 + 1, (0xB8, 0xC4, 0xD4))
        c.hline(hx - hr, 10, hr * 2 + 1, (0x7A, 0x86, 0x98))  # 帽簷
        c.set(19, 6, (0xE8, 0xEE, 0xF6))
        c.set(20, 6, (0xE8, 0xEE, 0xF6))
        c.set(16, 10, (0x5A, 0x64, 0x72))  # 鉚釘
        c.set(26, 10, (0x5A, 0x64, 0x72))
    if kind == "ranged":  # 圍巾 + 星星法杖
        c.hline(15, 18, 5, (0x46, 0xC8, 0xE8))
        c.vline(15, 19, 3, (0x2A, 0x90, 0xB0))
        c.vline(30, 6, 12, (0x8A, 0x5A, 0x30))  # 杖
        c.set(29, 14, p["body"])  # 握杖的手
        c.set(29, 15, p["body"])
        for dx, dy in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)):
            c.set(30 + dx, 5 + dy, (0xFF, 0xD2, 0x3E))
        c.set(30, 5, (0xFF, 0xFF, 0xFF))

    c.outline(p["out"])
    return c


CAT_FRAME = 48  # 單位單格尺寸（表為 96x48 兩幀）


def _cat_from_photo(src, w=CAT_FRAME, h=CAT_FRAME):
    """去背貓咪照片 -> 裁切置中(底部錨點) -> 增艷+量化，符合 Y2K 風格。"""
    img = Image.open(src).convert("RGBA")
    # 慣例：來源照片朝右、成品一律水平翻轉朝左（與 222dfe1 翻轉後的現有
    # asset 一致；遊戲內玩家 dir=-1 再翻回朝右、敵方 dir=1 朝左）。
    img = img.transpose(Image.FLIP_LEFT_RIGHT)
    bbox = img.split()[-1].getbbox()
    if bbox:
        img = img.crop(bbox)
    alpha = img.split()[-1]
    rgb = img.convert("RGB")
    rgb = ImageEnhance.Color(rgb).enhance(1.15)   # 增艷
    rgb = ImageEnhance.Contrast(rgb).enhance(1.06)
    img = rgb
    img.putalpha(alpha)
    iw, ih = img.size
    s = min(w / iw, h / ih)
    nw, nh = max(1, int(iw * s)), max(1, int(ih * s))
    img = img.resize((nw, nh), Image.LANCZOS)
    canvas = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    canvas.paste(img, ((w - nw) // 2, h - nh), img)
    rgb = canvas.convert("RGB").quantize(colors=48, method=Image.MEDIANCUT,
                                         dither=Image.Dither.NONE).convert("RGB")
    out = Image.new("RGBA", (w, h))
    out.paste(rgb, (0, 0))
    out.putalpha(canvas.split()[-1])
    c = C(w, h)
    c.im = out
    c.px = out.load()
    return c


def make_unit_sheet(kind):
    """96x48：左幀0、右幀1。有去背照片來源時用照片，否則程序化繪製。"""
    src = os.path.join(os.path.dirname(__file__), f"cat_{kind}_src.png")
    sheet = C(2 * CAT_FRAME, CAT_FRAME)
    if os.path.exists(src):
        cat = _cat_from_photo(src)
        sheet.paste(cat, 0, 0)
        bob = C(CAT_FRAME, CAT_FRAME)   # 第二幀：整體上移 1px 的踏步感
        bob.paste(cat, 0, -1)
        sheet.paste(bob, CAT_FRAME, 0)
    else:
        ox, oy = (CAT_FRAME - 32) // 2, CAT_FRAME - 32
        sheet.paste(make_cat(kind, 0), ox, oy)
        sheet.paste(make_cat(kind, 1), ox, oy)
    sheet.save(os.path.join(OUT, f"cat_{kind}.png"))


# ===== 基地（96x144，底部为锚点）=====
def _base_from_photo(src, w=96, h=144):
    """塔照片去背裁切 -> 縮放置中(底部錨點) -> 像素化+量化，符合 Y2K 風格。"""
    img = Image.open(src).convert("RGBA")
    bbox = img.split()[-1].getbbox()
    if bbox:
        img = img.crop(bbox)
    iw, ih = img.size
    s = min(w / iw, h / ih)
    nw, nh = max(1, int(iw * s)), max(1, int(ih * s))
    img = img.resize((nw, nh), Image.LANCZOS)
    canvas = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    canvas.paste(img, ((w - nw) // 2, h - nh), img)
    # 像素化: 縮小 2 倍 -> NEAREST 放大 -> 色盤量化
    small = canvas.resize((w // 2, h // 2), Image.LANCZOS)
    canvas = small.resize((w, h), Image.NEAREST)
    rgb = canvas.convert("RGB").quantize(colors=48, method=Image.MEDIANCUT,
                                         dither=Image.Dither.NONE).convert("RGB")
    out = Image.new("RGBA", (w, h))
    out.paste(rgb, (0, 0))
    out.putalpha(canvas.split()[-1])
    c = C(w, h)
    c.im = out
    c.px = out.load()
    return c


def make_base_player():
    src = os.path.join(os.path.dirname(__file__), "tower_player_src.png")
    if os.path.exists(src):
        return _base_from_photo(src)
    c = C(96, 144)
    wall, trim = (0xE8, 0xF0, 0xFA), (0x46, 0x88, 0xD8)
    roof, roof_hi, roof_dk = (0x3A, 0x6A, 0xD8), (0x5A, 0x8A, 0xE8), (0x2A, 0x4A, 0xA8)
    stone, stone_dk = (0x8A, 0x94, 0xA8), (0x6A, 0x74, 0x88)

    # 石砌地基
    c.rect(8, 128, 80, 16, stone)
    for yy in range(128, 144, 4):
        c.hline(8, yy, 80, stone_dk)
    for i, xx in enumerate(range(12, 88, 12)):
        c.vline(xx + (6 if (i // 4) % 2 else 0), 128 + (i % 2) * 4, 8, stone_dk)

    # 主堡墙体 + 侧柱
    c.rect(16, 48, 64, 80, wall)
    c.rect(16, 48, 4, 80, trim)
    c.rect(76, 48, 4, 80, trim)
    c.hline(16, 48, 64, trim)

    # 屋顶（梯形）+ 猫耳
    for yy in range(28, 48):
        t = (yy - 28) / 20.0
        half = int(16 + t * 32)
        c.hline(48 - half, yy, half * 2 + 1, roof)
    c.hline(32, 28, 32, roof_hi)
    c.hline(8, 47, 80, roof_dk)
    for ex in (30, 54):  # 屋顶猫耳
        c.tri(ex, 14, ex + 12, 28, ex, 28, roof)
        c.tri(ex + 3, 18, ex + 9, 27, ex + 3, 27, (0xFF, 0xB3, 0xC0))

    # 大门（拱形）+ 把手
    c.rect(38, 96, 20, 32, (0x2A, 0x3A, 0x5A))
    c.ellipse(48, 96, 10, 8, (0x2A, 0x3A, 0x5A))
    c.rect(36, 96, 2, 32, (0xC8, 0xD4, 0xE4))
    c.rect(58, 96, 2, 32, (0xC8, 0xD4, 0xE4))
    c.set(54, 110, (0xFF, 0xD2, 0x3E))

    # 圆窗（发光）
    for wx in (28, 68):
        c.ellipse(wx, 66, 6, 6, (0x9E, 0xEF, 0xFF))
        c.ellipse(wx, 66, 7, 7, trim)
        c.ellipse(wx, 66, 6, 6, (0x9E, 0xEF, 0xFF))
        c.vline(wx, 60, 13, trim)
        c.hline(wx - 6, 66, 13, trim)

    # 爪印徽章
    c.set(48, 78, (0xFF, 0xFF, 0xFF))
    c.set(47, 79, (0xFF, 0xFF, 0xFF)); c.set(49, 79, (0xFF, 0xFF, 0xFF))
    c.set(46, 77, (0xFF, 0xFF, 0xFF)); c.set(50, 77, (0xFF, 0xFF, 0xFF))

    # 旗帜
    c.vline(48, 0, 16, stone_dk)
    c.rect(49, 2, 20, 12, (0xFF, 0x5E, 0x8A))
    c.set(69, 2, (0, 0, 0, 0)); c.set(69, 13, (0, 0, 0, 0))
    c.set(53, 6, (0xFF, 0xFF, 0xFF)); c.set(56, 6, (0xFF, 0xFF, 0xFF))
    c.set(54, 8, (0xFF, 0xFF, 0xFF)); c.set(55, 8, (0xFF, 0xFF, 0xFF))

    c.outline((0x1A, 0x24, 0x3A))
    return c


def make_base_enemy():
    src = os.path.join(os.path.dirname(__file__), "tower_enemy_src.png")
    if os.path.exists(src):
        return _base_from_photo(src)
    c = C(96, 144)
    wall, trim = (0x4A, 0x3A, 0x6E), (0x2A, 0x20, 0x48)
    stone, stone_dk = (0x3A, 0x30, 0x50), (0x2A, 0x20, 0x40)
    spike = (0x2A, 0x20, 0x48)

    # 地基
    c.rect(8, 128, 80, 16, stone)
    for yy in range(128, 144, 4):
        c.hline(8, yy, 80, stone_dk)

    # 主堡
    c.rect(16, 40, 64, 88, wall)
    c.rect(16, 40, 4, 88, trim)
    c.rect(76, 40, 4, 88, trim)
    c.hline(16, 40, 64, trim)

    # 尖刺屋顶（中央大尖 + 两侧小尖）
    c.tri(48, 4, 36, 40, 60, 40, spike)
    c.tri(24, 22, 16, 40, 32, 40, spike)
    c.tri(72, 22, 64, 40, 80, 40, spike)
    c.tri(48, 8, 42, 38, 54, 38, (0x6A, 0x5A, 0x9E))  # 中央尖高光

    # 红色发光窗（竖长 slit）
    for wx in (30, 62):
        c.rect(wx, 58, 6, 18, (0xFF, 0x4E, 0x5A))
        c.rect(wx - 1, 57, 8, 20, trim)
        c.rect(wx, 58, 6, 18, (0xFF, 0x4E, 0x5A))
        c.set(wx + 2, 62, (0xFF, 0xD1, 0xD6))

    # 大门
    c.rect(38, 96, 20, 32, (0x1A, 0x14, 0x28))
    c.ellipse(48, 96, 10, 8, (0x1A, 0x14, 0x28))
    c.rect(36, 96, 2, 32, (0x6A, 0x5A, 0x9E))
    c.rect(58, 96, 2, 32, (0x6A, 0x5A, 0x9E))

    # 愤怒猫脸徽章
    y0 = 74
    c.rect(43, y0, 10, 8, (0xFF, 0xD2, 0x3E))
    c.tri(43, y0 - 4, 46, y0, 43, y0, (0xFF, 0xD2, 0x3E))
    c.tri(53, y0 - 4, 50, y0, 53, y0, (0xFF, 0xD2, 0x3E))
    c.set(45, y0 + 2, (0x1A, 0x14, 0x28)); c.set(46, y0 + 3, (0x1A, 0x14, 0x28))
    c.set(51, y0 + 2, (0x1A, 0x14, 0x28)); c.set(50, y0 + 3, (0x1A, 0x14, 0x28))
    c.hline(45, y0 + 6, 6, (0x1A, 0x14, 0x28))

    # 两侧黑旗
    for fx in (20, 76):
        c.vline(fx, 8, 32, stone_dk)
        c.rect(fx + 1, 10, 14, 10, (0x1A, 0x14, 0x28))
        c.set(fx + 5, 14, (0xFF, 0x4E, 0x5A))
        c.set(fx + 9, 14, (0xFF, 0x4E, 0x5A))

    c.outline((0x12, 0x0E, 0x20))
    return c


# ===== UI =====
def make_topbar():
    c = C(1280, 44)
    for y in range(44):
        t = y / 44.0
        col = lerp((0x3A, 0x3A, 0x64), (0x22, 0x22, 0x3E), t)
        c.hline(0, y, 1280, col)
    c.hline(0, 0, 1280, (0x9E, 0x9E, 0xD8))
    c.hline(0, 1, 1280, (0x6A, 0x6A, 0xA8))
    c.hline(0, 43, 1280, (0x14, 0x14, 0x2A))
    for x in range(0, 1280, 160):  # 菱形装饰
        for dx, dy in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)):
            c.set(80 + x + dx * 2, 22 + dy, (0x8A, 0x8A, 0xC8))
    return c


def make_button():
    c = C(170, 70)
    c.rect(3, 0, 164, 70, (0x34, 0x34, 0x5A))
    c.rect(0, 3, 170, 64, (0x34, 0x34, 0x5A))
    c.rect(1, 1, 168, 68, (0x34, 0x34, 0x5A))
    # 边框
    c.rect(0, 3, 2, 64, (0xB8, 0xB8, 0xE8)); c.rect(168, 3, 2, 64, (0xB8, 0xB8, 0xE8))
    c.rect(3, 0, 164, 2, (0xB8, 0xB8, 0xE8)); c.rect(3, 68, 164, 2, (0xB8, 0xB8, 0xE8))
    for (cx, cy) in ((3, 3), (166, 3), (3, 66), (166, 66)):
        c.set(cx, cy, (0, 0, 0, 0))
    # 内高光/阴影 + 铆钉
    c.hline(4, 3, 162, (0x4A, 0x4A, 0x7A))
    c.hline(4, 66, 162, (0x22, 0x22, 0x3E))
    for (rx, ry) in ((8, 8), (160, 8), (8, 60), (160, 60)):
        c.rect(rx, ry, 2, 2, (0x8A, 0x8A, 0xC8))
    return c


# ===== 預覽合成（模擬遊戲畫面，供 QA）=====
def make_preview():
    bg = Image.open(os.path.join(OUT, "bg.png")).convert("RGBA")
    bp = Image.open(os.path.join(OUT, "base_player.png")).convert("RGBA")
    be = Image.open(os.path.join(OUT, "base_enemy.png")).convert("RGBA")
    bg.paste(bp, (100 - 48, 560 - 144), bp)
    bg.paste(be, (1180 - 48, 560 - 144), be)

    def put_unit(kind, x, y, frame, flip=False, hp=1.0):
        sheet = Image.open(os.path.join(OUT, f"cat_{kind}.png")).convert("RGBA")
        f = sheet.crop((frame * 48, 0, frame * 48 + 48, 48))
        if flip:
            f = f.transpose(Image.FLIP_LEFT_RIGHT)
        bg.paste(f, (int(x) - 24, int(y) - 48), f)
        # 血量條
        w = 40
        bg.paste(Image.new("RGBA", (w, 4), (0x30, 0x30, 0x30, 255)),
                 (int(x) - 20, int(y) - 56))
        bg.paste(Image.new("RGBA", (int(w * hp), 4), (0x4E, 0xD8, 0x4E, 255)),
                 (int(x) - 20, int(y) - 56))

    put_unit("basic", 300, 560, 0)
    put_unit("basic", 340, 560, 1)
    put_unit("tank", 420, 560, 0)
    put_unit("ranged", 500, 560, 1)
    put_unit("enemy", 800, 560, 0, flip=True, hp=0.6)
    put_unit("enemy", 860, 560, 1, flip=True, hp=0.85)
    put_unit("basic", 950, 560, 0, flip=True)

    tb = Image.open(os.path.join(OUT, "ui_topbar.png")).convert("RGBA")
    bg.paste(tb, (0, 0), tb)
    btn = Image.open(os.path.join(OUT, "ui_button.png")).convert("RGBA")
    total = 3 * 170 + 2 * 30
    x0 = (1280 - total) // 2
    for i, kind in enumerate(("basic", "tank", "ranged")):
        bg.paste(btn, (x0 + i * 200, 630), btn)
        sheet = Image.open(os.path.join(OUT, f"cat_{kind}.png")).convert("RGBA")
        f = sheet.crop((0, 0, 48, 48))
        bg.paste(f, (x0 + i * 200 + 9, 641), f)

    prev = os.path.join(os.path.dirname(__file__), "preview.png")
    bg.save(prev)
    print("  ->", os.path.relpath(prev))


def main():
    print("產生素材...")
    make_bg()
    for kind in ("basic", "tank", "ranged", "enemy", "enemy_strong",
                 "healer", "battle", "slow", "freeze", "knock",
                 "heavy", "aoe", "wind", "double"):
        make_unit_sheet(kind)
    make_base_player().save(os.path.join(OUT, "base_player.png"))
    make_base_enemy().save(os.path.join(OUT, "base_enemy.png"))
    make_topbar().save(os.path.join(OUT, "ui_topbar.png"))
    make_button().save(os.path.join(OUT, "ui_button.png"))
    make_preview()
    print("完成。")


if __name__ == "__main__":
    main()
