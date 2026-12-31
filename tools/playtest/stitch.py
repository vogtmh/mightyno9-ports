#!/usr/bin/python3
"""stitch.py OUT.png MAXW IMG [IMG...] : side-by-side strip, scaled to MAXW wide; 'v:' prefix on OUT stacks vertically"""
import sys
from PIL import Image
out, maxw, files = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
vertical = out.startswith('v:')
out = out[2:] if vertical else out
ims = [Image.open(f).convert('RGB') for f in files]
if vertical:
    w = max(i.width for i in ims)
    ims = [i.resize((w, round(i.height * w / i.width))) for i in ims]
    canvas = Image.new('RGB', (w, sum(i.height for i in ims)))
    y = 0
    for i in ims:
        canvas.paste(i, (0, y)); y += i.height
else:
    h = max(i.height for i in ims)
    ims = [i.resize((round(i.width * h / i.height), h)) for i in ims]
    canvas = Image.new('RGB', (sum(i.width for i in ims), h))
    x = 0
    for i in ims:
        canvas.paste(i, (x, 0)); x += i.width
canvas.thumbnail((maxw, 4000))
canvas.save(out)
print(out)
