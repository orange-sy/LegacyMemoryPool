"""Draw the original research schematics used by the LAN console."""
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
atlas = Image.new("RGB", (192, 336))
colors = ("#91ecde", "#a6cdfc", "#f2c087", "#ceadf8")


def draw_icon(kind):
    im = Image.new("RGB", (32, 32), "#0e2731")
    d = ImageDraw.Draw(im)
    ink = colors[0 if kind < 4 else 1 if kind < 9 else 2 if kind < 12 else 3]
    pale, dim = "#e9f4e6", "#356171"
    d.rectangle((1, 1, 30, 30), outline=dim)
    for p in (6, 16, 26):
        d.point((p, 3), ink)
        d.point((p, 28), dim)

    def line(points, color=ink, width=1):
        d.line(points, fill=color, width=width)

    def box(bounds, filled=None):
        d.rectangle(bounds, fill=filled, outline=ink)

    def oval(bounds, filled=None):
        d.ellipse(bounds, fill=filled, outline=ink)

    def fish(x, y):
        line([(x, y), (x+5, y-3), (x+10, y), (x+5, y+3), (x, y),
              (x-3, y-3), (x-3, y+3), (x, y)])
        d.point((x+7, y), pale)

    def aerial(x, y):
        line([(x, y), (x, y+7)], width=2)
        line([(x-4, y+7), (x+4, y+7)])
        d.arc((x-7, y-8, x+7, y+6), 215, 325, fill=ink)
        d.arc((x-4, y-5, x+4, y+3), 215, 325, fill=pale)

    if kind == 0:
        oval((5, 5, 23, 23))
        oval((7, 7, 21, 21), "#194750")
        line([(20,20),(27,27)],width=3)
        fish(10,14)
    elif kind == 1:
        box((5, 7, 26, 23))
        fish(11,15)
        line([(11,26),(20,26)])
    elif kind == 2:
        line([(16,5),(26,11),(26,22),(16,27),(6,22),(6,10),(16,5),(16,27)])
        line([(6,10),(16,16),(26,11)],pale)
        d.polygon([(10,16),(15,21),(21,18),(21,14),(15,17)], fill=dim)
    elif kind == 3:
        d.polygon([(5,17),(21,8),(26,13),(11,22)],fill=dim,outline=ink)
        oval((19,7,27,14))
        line([(16,20),(16,24),(12,27)],pale,2)
        line([(16,24),(21,27)],pale)
    elif kind == 4:
        aerial(16,14)
        box((11,21,21,24),dim)
    elif kind == 5:
        aerial(9,13)
        aerial(23,13)
        line([(5,24),(27,24)],pale,2)
    elif kind == 6:
        oval((7,7,25,24))
        d.polygon([(15,15),(10,10),(15,8),(18,14),(23,11),
                   (25,16),(19,17),(20,22),(17,24),(15,19),(10,21),(8,18)],fill=dim,outline=ink)
        d.point((16,16),pale)
    elif kind == 7:
        d.rounded_rectangle((13,6,19,19),radius=2,fill=dim,outline=ink)
        d.arc((10,12,22,24), 0,180, fill=pale)
        line([(16,24),(16,27),(12,27)])
        line([(4,15),(6,11),(8,17)],ink)
        line([(24,14),(26,10),(28,16)],ink)
    elif kind == 8:
        d.polygon([(5,22),(8,14),(16,6),(24,8),(27,15),(22,24),(12,26)],fill=dim,outline=ink)
        d.arc((11,8,24,22),0,300,fill=pale)
        d.arc((14,11,21,18),40,325,fill=ink)
        line([(9,19),(16,21),(23,19)],pale)
    elif kind == 9:
        for offset in (0,4,8):
            box((7+offset,7+offset,19+offset,18+offset),dim)
            line([(10+offset,11+offset),(15+offset,11+offset)],pale)
    elif kind == 10:
        line([(5,26),(26,26)],width=2)
        line([(10,25),(12,20),(20,20),(23,16),(22,12),(18,10)],width=2)
        d.polygon([(10,7),(14,5),(21,12),(17,16)],fill=dim,outline=ink)
        line([(8,19),(17,19)],pale)
    elif kind == 11:
        d.polygon([(16,7),(24,23),(8,23)],fill=dim,outline=ink)
        line([(4,15),(14,15)],pale)
        for i,c in enumerate(("#f7ac95","#a4ecb9","#a7ccff")):
            line([(18,16),(28,13+4*i)],c)
    elif kind == 12:
        d.rounded_rectangle((5,7,26,21),radius=3,fill=dim,outline=ink)
        line([(10,20),(9,26),(16,20)],pale)
        for x in (11,16,21):
            d.rectangle((x-1,13,x,14),fill=pale)
    elif kind == 13:
        fish(8,14)
        d.polygon([(16,19),(20,16),(27,16),(27,23),(22,27)],fill=dim,outline=ink)
        oval((22,18,24,20),pale)
    elif kind == 14:
        box((5,9,26,23))
        for x in (8,15,22):
            box((x,12,x+3,20),dim)
        line([(16,5),(16,10)],pale)
        line([(13,7),(19,7)],pale)
    elif kind == 15:
        box((6,8,24,24),dim)
        box((25,13,27,20))
        d.polygon([(16,10),(11,17),(16,17),(14,23),(21,14),(16,14)],fill=pale)
    elif kind in (16, 18):
        fish(11, 12)
        count = 4 if kind == 16 else 5
        for slot in range(count):
            x = 5 + slot * 5
            box((x, 21, x+3, 25), pale if slot == count-1 else dim)
    elif kind in (17, 19):
        line([(5, 7), (5, 24), (26, 24), (26, 7)], ink)
        fish(12, 14)
        for slot in range(2 if kind == 17 else 3):
            d.point((10+slot*6,20), pale)
        line([(9,9),(15,5),(21,9)], pale)
    elif kind == 20:
        line([(16,26),(15,16),(19,6)], ink, 2)
        line([(15,20),(9,16),(7,12)], ink)
        line([(16,16),(23,13),(25,8)], ink)
        for dot in ((7,9),(15,6),(24,6),(26,4),(12,9)):
            d.point(dot, pale)
    elif kind==21:
        oval((6, 11, 26, 18), dim)
        oval((12, 6, 20, 13))
        line([(13,18),(8,25)], ink)
        line([(19,18),(25,25)], ink)
        fish(13,23)
    else:
        oval((5,6,23,24),dim)
        line([(14,10),(14,16),(19,16)],pale)
        for index in range(kind-21):
            x=14+index*5
            box((x,23,x+3,26),pale)
    return im.resize((48, 48), Image.Resampling.NEAREST)


for index in range(25):
    atlas.paste(draw_icon(index), (index % 4 * 48, index // 4 * 48))
atlas.save(ROOT / "device/pool/web/tech-icons.png", optimize=True)
