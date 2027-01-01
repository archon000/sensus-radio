#!/usr/bin/env python3
"""Makes the app's pictures. The results are in the repository, so this is only needed to change them.

  python tools/make-icons.py                 only assets/, from the pictures in qml/wx
  python tools/make-icons.py <meteocons svg folder "fill"> <folder with node_modules/@resvg/resvg-js>

qml/wx/<name>-<64|256>.png   Meteocons by Bas Milius (MIT): cropped a little, and the rain in a lighter blue, as the
                             original is hard to see on a blue sky
assets/tile-<name>.png       the same for the collapsed tile on the home screen
The unit scales the whole canvas, so what is drawn in assets/ takes up only 68 % of it, as in Homebrew: SIZES.
assets/*.png, qml/wx/glow.png  the app's own icon and the light behind the sun"""
import os
import re
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WX, ASSETS = os.path.join(HERE, "qml", "wx"), os.path.join(HERE, "assets")
NAMES = """clear-day clear-night mostly-clear-day mostly-clear-night partly-cloudy-day partly-cloudy-night overcast fog
overcast-drizzle overcast-sleet extreme-sleet rain overcast-rain extreme-rain snow overcast-snow extreme-snow
partly-cloudy-day-rain partly-cloudy-night-rain partly-cloudy-day-snow partly-cloudy-night-snow
thunderstorms-overcast-rain thunderstorms-hail""".split()
SIZES = {"app_pane": (84, 56), "icon": (84, 56), "mini": (80, 54), "tile_icon": (176, 120)}      # canvas, drawing
JS = """const {Resvg}=require('@resvg/resvg-js'),fs=require('fs');const [a,o]=process.argv.slice(2);
for(const f of fs.readdirSync(a))for(const w of [64,256]){const s=fs.readFileSync(a+'/'+f,'utf8');
fs.writeFileSync(o+'/'+f.slice(0,-4)+'-'+w+'.png',new Resvg(s,{fitTo:{mode:'width',value:w}}).render().asPng())}"""


def lighter(m):
    r, g, b = (int(m.group(1)[i:i + 2], 16) for i in (0, 2, 4))
    if b > 150 and b > r * 2.2 and b > g * 1.5:             # the blue of the drops
        return "#7cc4ff"
    return m.group(0)


def weather(src, resvg):
    with tempfile.TemporaryDirectory() as t:
        a, o = os.path.join(t, "in"), os.path.join(t, "out")
        os.makedirs(a); os.makedirs(o)
        for n in NAMES:
            s = open(os.path.join(src, n + ".svg"), encoding="utf-8").read()
            s = re.sub(r"#([0-9a-fA-F]{6})\b", lighter, s)
            box = [float(x) for x in re.search(r'viewBox="([^"]+)"', s).group(1).split()]
            c = box[2] * 0.1
            s = re.sub(r'viewBox="[^"]+"', 'viewBox="%g %g %g %g"' % (box[0] + c, box[1] + c, box[2] - 2 * c, box[3] - 2 * c), s, count=1)
            open(os.path.join(a, n + ".svg"), "w", encoding="utf-8").write(s)
        js = os.path.join(resvg, "render-weather.js")
        open(js, "w").write(JS)
        subprocess.check_call(["node", js, a, o])
        for n in NAMES:
            for w in (64, 256):
                Image.open(os.path.join(o, "%s-%d.png" % (n, w))).save(os.path.join(WX, "%s-%d.png" % (n, w)), optimize=True)


def centred(pic, canvas):
    im = Image.new("RGBA", (canvas, canvas))
    im.alpha_composite(pic, ((canvas - pic.width) // 2, (canvas - pic.height) // 2))
    return im


def tiles():
    canvas, size = SIZES["tile_icon"]
    for n in NAMES:
        pic = Image.open(os.path.join(WX, n + "-256.png")).convert("RGBA")
        pic = pic.crop(pic.getchannel("A").getbbox())
        k = size / max(pic.size)
        centred(pic.resize((round(pic.width * k), round(pic.height * k)), Image.LANCZOS), canvas).save(os.path.join(ASSETS, "tile-%s.png" % n), optimize=True)


def app_icon(canvas, size):
    s = size * 6
    im = Image.new("RGBA", (s, s))
    for y in range(s):                                      # the sky
        k = y / s
        ImageDraw.Draw(im).line((0, y, s, y), fill=tuple(int(a + (b - a) * k) for a, b in zip((23, 84, 156), (70, 148, 208))) + (255,))
    pic = Image.open(os.path.join(WX, "partly-cloudy-day-256.png")).convert("RGBA").resize((int(s * 1.02),) * 2, Image.LANCZOS)
    im.alpha_composite(pic, (0, 0)) if pic.size == im.size else im.alpha_composite(pic.crop((int(s * .01), int(s * .01), int(s * .01) + s, int(s * .01) + s)))
    mask = Image.new("L", (s, s))
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, s - 1, s - 1), s * 0.22, fill=255)
    im.putalpha(mask)
    return centred(im.resize((size, size), Image.LANCZOS), canvas)


def glow():
    n = 256
    im = Image.new("RGBA", (n, n))
    im.putdata([(255, 226, 150, int(150 * max(0, 1 - ((x - 127.5) ** 2 + (y - 127.5) ** 2) ** .5 / 127) ** 2)) for y in range(n) for x in range(n)])
    im.save(os.path.join(WX, "glow.png"), optimize=True)


for d in (WX, ASSETS):
    os.makedirs(d, exist_ok=True)
if len(sys.argv) > 2:
    weather(sys.argv[1], sys.argv[2])
    glow()
tiles()
for name, (canvas, size) in SIZES.items():
    app_icon(canvas, size).save(os.path.join(ASSETS, name + ".png"), optimize=True)
print("made", len(os.listdir(WX)) + len(os.listdir(ASSETS)), "pictures")
