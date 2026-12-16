import glob
from fontTools.ttLib import TTCollection
from fontTools import subset

# Collect every non-ASCII char used anywhere in the source (superset of all UI strings)
chars = set()
for f in glob.glob('src/*.c') + glob.glob('src/*.h'):
    with open(f, encoding='utf-8', errors='ignore') as fh:
        for ch in fh.read():
            if ord(ch) > 127:
                chars.add(ch)

# ASCII printable range
for c in range(32, 127):
    chars.add(chr(c))

unicodes = sorted(ord(c) for c in chars)
print('subset unicodes:', len(unicodes))

# Extract bold face from TTC and subset it
ttc = TTCollection('C:/Windows/Fonts/msjhbd.ttc')
font = ttc.fonts[0]  # Microsoft JhengHei Bold

opts = subset.Options()
opts.layout_features = ['*']      # keep all OpenType features
opts.name_IDs = ['*']
opts.notdef_outline = True
opts.recalc_bounds = True

ss = subset.Subsetter(options=opts)
ss.populate(unicodes=unicodes)
ss.subset(font)

font.save('assets/font.ttf')
print('saved assets/font.ttf')