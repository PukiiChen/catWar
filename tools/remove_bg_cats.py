# remove_bg_cats.py - 用 rembg 對三張貓咪照片去背，輸出 tools/cat_*_src.png
import os
from PIL import Image, ImageChops, ImageDraw
from rembg import remove

DL = r"C:\Users\iamju\Downloads\iloveimg-compressed"
TOOLS = os.path.dirname(os.path.abspath(__file__))

JOBS = [
    ("pexels-anete-lusina-4790622.jpg", "cat_basic_src.png"),    # 燕尾服貓 -> basic
    ("pexels-cajunguy-19343442.jpg", "cat_tank_src.png"),        # 暹羅 kitten -> tank
    ("pexels-omar-ramadan-1739260-13033506 (1).jpg", "cat_ranged_src.png"),  # 白 kitten -> ranged
]

# 去背後只保留貓本體的區域（裁掉與貓相連的場景物件，如貓爬架）
KEEP = {
    "cat_basic_src.png": [(0, 0, 290, 555), (0, 0, 340, 460)],
}


def clean_platform_gray(cut):
    # 右下角可能殘留灰色貓爬架平台：依亮度移除（黑尾巴與白毛不受影響）
    W, H = cut.size
    px = cut.load()
    for y in range(int(H * 0.82), H):
        for x in range(int(W * 0.70), W):
            r, g, b, a = px[x, y]
            if 60 < (r + g + b) / 3 < 195:
                px[x, y] = (r, g, b, 0)
    return cut


def main():
    for src_name, out_name in JOBS:
        src = os.path.join(DL, src_name)
        out = os.path.join(TOOLS, out_name)
        print("processing", src_name, "...", flush=True)
        im = Image.open(src).convert("RGB")
        im.thumbnail((1200, 1200), Image.LANCZOS)
        cut = remove(im)  # RGBA 去背
        bbox = cut.split()[-1].getbbox()
        if bbox:
            cut = cut.crop(bbox)
        keep = KEEP.get(out_name)  # 座標以裁剪後的尺寸為準
        if keep:
            mask = Image.new("L", cut.size, 0)
            dm = ImageDraw.Draw(mask)
            for rect in keep:
                dm.rectangle(rect, fill=255)
            cut.putalpha(ImageChops.multiply(cut.split()[-1], mask))
        if out_name == "cat_basic_src.png":
            cut = clean_platform_gray(cut)
        bbox = cut.split()[-1].getbbox()
        if bbox:
            cut = cut.crop(bbox)
        cut.save(out)
        print("  ->", out_name, cut.size, flush=True)

    print("done.")


if __name__ == "__main__":
    main()
