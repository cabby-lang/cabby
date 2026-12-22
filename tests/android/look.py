# The screen, as text, for CI's log (tests/android/run_emulator_tests.sh):
# its size, its commonest colours, and a small picture of it in
# characters, darker to lighter, so a layout can be judged from the log.
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("RGB")
w, h = im.size
print(f"screen {w}x{h}")
cols = sorted(im.resize((120, 240)).getcolors(1 << 20), reverse=True)[:6]
print("commonest colours:", ", ".join("#%02x%02x%02x %d%%" % (c[1] + (100 * c[0] // (120 * 240),)) for c in cols))
W = 72
H = int(W * h / w / 2)
g = im.convert("L").resize((W, H))
ramp = " .:-=+*#%@"
dark = sum(g.getdata()) / (W * H) < 128
for y in range(H):
    row = ""
    for x in range(W):
        v = g.getpixel((x, y))
        if dark:
            v = 255 - v
        row += ramp[min(9, (255 - v) * 10 // 256)]
    print("|" + row + "|")
