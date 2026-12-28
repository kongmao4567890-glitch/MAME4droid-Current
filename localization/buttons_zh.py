"""buttons_zh.py <res folder>: the controller pictures with Chinese words, from the English ones"""
import os, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter
RES = sys.argv[1]
FONT = '/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc'

def wipe(im, box):
    """replace what is in the box by a blend of what is left and right of it"""
    x0, y0, x1, y1 = box; p = im.load()
    for y in range(y0, y1):
        a, b = p[x0 - 1, y], p[x1, y]
        for x in range(x0, x1):
            t = (x - x0 + 1) / (x1 - x0 + 1)
            p[x, y] = tuple(round(a[i] * (1 - t) + b[i] * t) for i in range(4))

def words(im, box):
    """bounds of the lettering within the box: it differs from the pixels at the left"""
    x0, y0, x1, y1 = box; p = im.load(); found = []
    for y in range(y0, y1):
        for x in range(x0, x1):
            if sum(abs(p[x, y][i] - p[x0, y][i]) for i in range(4)) > 60: found.append((x, y))
    xs = [f[0] for f in found]; ys = [f[1] for f in found]
    return min(xs) - 2, min(ys) - 2, max(xs) + 3, max(ys) + 3

def write(im, center, size, text, color, shade, spacing):
    font = ImageFont.truetype(FONT, size)
    widths = [font.getlength(c) for c in text]
    total = sum(widths) + spacing * (len(text) - 1)
    layer = Image.new('RGBA', im.size, (0, 0, 0, 0)); d = ImageDraw.Draw(layer)
    for dy, fill in ((max(size // 18, 1), shade), (0, color)):
        x = center[0] - total / 2
        for c, w in zip(text, widths):
            d.text((x, center[1] + dy), c, font=font, fill=fill, anchor='lm', stroke_width=0)
            x += w + spacing
    return Image.alpha_composite(im, layer)

out = os.path.join(RES, 'drawable-zh-xxhdpi'); os.makedirs(out, exist_ok=True)
for name, text in (('start', '开始'), ('exit', '退出'), ('option', '选项'), ('coin', '投币')):
    for state, color, shade in (('', (200, 200, 200, 255), (0, 0, 0, 160)), ('_press', (64, 64, 64, 255), (255, 255, 255, 150))):
        im = Image.open('%s/drawable/button_%s%s.png' % (RES, name, state)).convert('RGBA')
        w, h = im.size
        bounds = words(im, (22, h // 2 - 12, w - 22, h // 2 + 10))
        wipe(im, bounds)
        big = im.resize((w * 3, h * 3), Image.LANCZOS)
        center = ((bounds[0] + bounds[2]) * 1.5, (bounds[1] + bounds[3]) * 1.5)
        write(big, center, 51, text, color, shade, 21).save('%s/button_%s%s.png' % (out, name, state), optimize=True)
        print(name, state, bounds)
for src, dst, scale in (('drawable', 'drawable-zh-xhdpi', 2), ('drawable-large', 'drawable-zh-large', 1)):
    im = Image.open('%s/%s/back_portrait.png' % (RES, src)).convert('RGBA'); w, h = im.size
    # the word is in the middle of the line at the top
    box = (w // 2 - 24, 14, w // 2 + 23, 31) if src == 'drawable' else (w // 2 - 24, 18, w // 2 + 24, 33)
    p = im.load(); cy = (box[1] + box[3]) // 2
    clean = im.copy(); q = clean.load()
    # texture from just below it, so that no smear shows
    side = lambda y: [sum(p[x, y][0] for x in range(*r)) / 14 for r in ((box[0] - 14, box[0]), (box[2], box[2] + 14))]
    levels = {y: side(y) for y in range(box[1], box[3])}
    middle = sorted(sum(v) for v in levels.values())[len(levels) // 2]
    for y in levels:                       # the line beside the word isn't the surface
        if abs(sum(levels[y]) - middle) > 9:
            near = [k for k in levels if abs(sum(levels[k]) - middle) <= 9]
            levels[y] = levels[min(near, key=lambda k: abs(k - y))]
    for y in range(box[1], box[3]):
        yy = y + (box[3] - box[1]); own = side(yy)
        for x in range(box[0], box[2]):
            t = (x - box[0] + 0.5) / (box[2] - box[0])
            d = (levels[y][0] - own[0]) * (1 - t) + (levels[y][1] - own[1]) * t
            q[x, y] = tuple(max(0, min(255, round(v + d))) for v in p[x, yy][:3]) + (p[x, yy][3],)
    clean = clean.resize((w * scale, h * scale), Image.LANCZOS)
    size = 14 * scale if src == 'drawable' else 14
    r = write(clean, ((box[0] + box[2]) / 2 * scale, ((box[1] + box[3]) / 2) * scale), size, '菜单', (168, 168, 168, 255), (0, 0, 0, 200), 3 * scale)
    os.makedirs('%s/%s' % (RES, dst), exist_ok=True); r.save('%s/%s/back_portrait.png' % (RES, dst), optimize=True)
