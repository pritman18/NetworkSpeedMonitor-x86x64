from PIL import Image, ImageDraw
import math
from pathlib import Path

SIZE = 1024
im = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
px = im.load()

# Deep navy rounded-square tile with a restrained blue/purple edge glow.
for y in range(SIZE):
    for x in range(SIZE):
        nx, ny = x / (SIZE - 1), y / (SIZE - 1)
        edge = min(x, y, SIZE - 1 - x, SIZE - 1 - y)
        if edge < 72:
            continue
        r = math.sqrt((nx - .5) ** 2 + (ny - .5) ** 2)
        glow = max(0.0, 1.0 - r * 1.35)
        px[x, y] = (
            int(5 + 4 * glow),
            int(13 + 12 * glow),
            int(37 + 32 * glow),
            255
        )

# Use a rounded rectangle mask to make the outer tile clean at all resolutions.
mask = Image.new("L", (SIZE, SIZE), 0)
ImageDraw.Draw(mask).rounded_rectangle((28, 28, 996, 996), radius=190, fill=255)
im.putalpha(mask)
d = ImageDraw.Draw(im)

def gradient_line(draw, box, start, end, width):
    x0, y0, x1, y1 = box
    length = max(1, int(math.hypot(x1-x0, y1-y0)))
    for i in range(length + 1):
        t = i / length
        col = tuple(int(start[k] * (1-t) + end[k] * t) for k in range(3))
        x = x0 + (x1-x0) * t
        y = y0 + (y1-y0) * t
        draw.ellipse((x-width/2, y-width/2, x+width/2, y+width/2), fill=col+(255,))

# Glowing speedometer ring, open at the bottom.
for w, alpha in [(82, 35), (58, 70), (36, 255)]:
    layer = Image.new("RGBA", (SIZE, SIZE), (0,0,0,0))
    ld = ImageDraw.Draw(layer)
    ld.arc((190, 170, 834, 814), start=138, end=402, fill=(0, 0, 0, alpha), width=w)
    im.alpha_composite(layer)
    d = ImageDraw.Draw(im)
# Repaint ring in segmented gradient for crisp color transition.
for i in range(265):
    a = math.radians(138 + i)
    t = i / 264
    if t < .52:
        q = t / .52
        col = (int(0 + 0*q), int(205 + 30*q), int(255 - 25*q))
    else:
        q = (t-.52)/.48
        col = (int(0 + 20*q), int(235 - 5*q), int(230 - 190*q))
    x = 512 + 322 * math.cos(a)
    y = 492 + 322 * math.sin(a)
    d.ellipse((x-19, y-19, x+19, y+19), fill=col+(255,))

# Dial ticks.
for i in range(9):
    a = math.radians(150 + i * 30)
    x1, y1 = 512 + 238*math.cos(a), 492 + 238*math.sin(a)
    x2, y2 = 512 + 275*math.cos(a), 492 + 275*math.sin(a)
    col = (35, 210, 255, 255) if i < 4 else (35, 245, 150, 255)
    d.line((x1, y1, x2, y2), fill=col, width=17)

# Needle and central hub.
d.polygon([(512, 492), (725, 302), (548, 525)], fill=(225, 246, 255, 255))
d.ellipse((455, 435, 569, 549), fill=(0, 188, 255, 255))
d.ellipse((479, 459, 545, 525), fill=(7, 22, 53, 255))

# Download and upload arrows.
d.rounded_rectangle((360, 640, 442, 790), radius=18, fill=(0, 190, 255, 255))
d.polygon([(320, 752), (482, 752), (401, 855)], fill=(0, 190, 255, 255))
d.polygon([(624, 718), (786, 718), (705, 615)], fill=(65, 255, 105, 255))
d.rectangle((665, 704, 747, 842), fill=(65, 255, 105, 255))

# Flow line along the lower dial.
points = []
for i in range(121):
    x = 180 + i * 5.5
    y = 885 - 48 * math.sin(i / 120 * math.pi * 2) - 12 * math.sin(i / 120 * math.pi * 4)
    points.append((x, y))
for i in range(len(points)-1):
    t = i / (len(points)-2)
    col = (int(0 + 20*t), int(180 + 70*t), int(255 - 175*t), 255)
    d.line((points[i], points[i+1]), fill=col, width=24)

# Export a proper multi-resolution Windows icon.
out = Path("assets/NetSpeedMonitor.ico")
out.parent.mkdir(parents=True, exist_ok=True)
im.save(out, format="ICO", sizes=[(256,256),(128,128),(64,64),(48,48),(32,32),(16,16)])
print(f"Generated {out} ({out.stat().st_size} bytes)")
