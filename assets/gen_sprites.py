"""Build original RGB565 sprites and companion metadata."""
from character_fish import glyph_frame
from expansion_species import draw_expansion
import argparse
import json
import math
from pathlib import Path

root = Path(__file__).resolve().parents[1]
def rgb565(value):
    r, g, b = bytes.fromhex(value)
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)

def inside(x, y, vertices):
    result = False
    for (ax, ay), (bx, by) in zip(vertices, vertices[1:] + vertices[:1]):
        if (ay > y) != (by > y) and x < (bx - ax) * (y - ay) / (by - ay) + ax:
            result = not result
    return result

def blend565(first, second, fraction):
    rgb = [round(a + (b - a) * fraction) for a, b in
           zip(bytes.fromhex(first), bytes.fromhex(second))]
    return rgb565(bytes(rgb).hex())


# Two related colourways for each species. The first leans towards warmer
# hues, the second towards cooler ones; neither substitutes another species' markings.
COLOURWAYS = [
    ("7fe69d","ceef9b","3ccfed","649dff"), ("ead3f2","d88ee6","8adce9","6b85e9"),
    ("ffd569","ff805e","e2f5a7","cea15d"), ("9ee9b9","87d1ba","79def2","779df5"),
    ("ff73bc","ffc58e","ad6dfb","76e9ff"), ("d1dfdc","a68ada","81cbea","6f86ff"),
    ("e7ed72","86d2ab","a2ed9b","44c6d2"), ("ffab63","ed745e","dfcc90","bb8778"),
    ("ffa6b8","85cfc2","cd8aec","51b3ed"), ("f4e4cf","8fccc7","cbdcfe","6a92dd"),
    ("f5e7bf","9fdb6c","c8f3ea","52c7a9"), ("ff89d0","7adaad","bc83ff","58c9eb"),
    ("a5dc86","ffa65e","56d5d2","eb9a85"), ("cd9fac","eee398","999de1","bcc7aa"),
    ("8ab1dd","ffc46e","6782f1","d5e89a"), ("c3c0ac","eda076","9fbacb","d4afb1"),
    ("c8b781","edaf82","97b89f","e0b29a"), ("8fdcca","bab1db","67c9ee","8891e4"),
    ("c9c8b1","9acbb8","99bcc9","6bc4d0"), ("b3a6b0","d0add6","879fc1","ac9ce3"),
    ("d69a76","86c1a1","aa8e92","5bb8ca"), ("e7ba87","e19984","c3be99","bc95b8"),
    ("ed976d","f6d897","c98293","dfccab"), ("edbb76","c6d4a6","c9b98b","83bdc5"),
    ("ceba8c","a5b49a","acb1a0","86aab9"), ("e6c385","abb68c","c2ca8b","83bbc7"),
    ("9c879c","ccd2c9","6d80bd","a7c1e8"), ("d4c9c1","f39e7d","a7bdd9","ce8fa1"),
]

def palette(primary,accent):
    return dict(d=blend565(primary,"081b26",.71), s=blend565(accent,"142737",.48),
                b=rgb565(primary), a=rgb565(accent), l=blend565(primary,"f0fff5",.53),
                w=rgb565("f5fffa"))

def colourways(fish):
    warm, warm_accent, cool, cool_accent = COLOURWAYS[fish["id"]]
    for body,fin in [fish["colors"],(warm,warm_accent),(cool,cool_accent)]:
        yield list(palette(body,fin).values())
        # Pearl scales take on a champagne highlight and a lavender reflected shadow.
        def tint(value, light, strength):
            return bytes(round(a+(b-a)*strength) for a,b in
                         zip(bytes.fromhex(value),bytes.fromhex(light))).hex()
        pearl=palette(tint(body,"ffe6ae",.44),tint(fin,"dabaff",.48))
        pearl["d"]=blend565(body,"473253",.67)
        yield list(pearl.values())

def make_frame(fish, frame):
    """Both optical forms use the same four hand-drawn device-resolution frames."""
    width, height = fish["size"]
    primary, accent = fish["colors"]
    inks = palette(primary,accent)
    pixels = [0] * (width * height)

    def dot(x, y, ink):
        if 0 <= x < width and 0 <= y < height:
            pixels[y * width + x] = inks.get(ink, 0)

    def line(start, end, ink):
        x, y = start
        dx, dy = end[0] - x, end[1] - y
        steps = max(abs(dx), abs(dy), 1)
        for step in range(steps + 1):
            dot(x + round(dx * step / steps), y + round(dy * step / steps), ink)

    def polygon(points, ink):
        for y in range(max(0, min(p[1] for p in points)), min(height, max(p[1] for p in points) + 1)):
            for x in range(max(0, min(p[0] for p in points)), min(width, max(p[0] for p in points) + 1)):
                if inside(x + .5, y + .5, points):
                    dot(x, y, ink)
        for start, end in zip(points, points[1:] + points[:1]):
            line(start, end, ink)

    bend = (0, 1, 0, -1)[frame]
    species = fish["shape"]
    if species == "fish":
        # Slender, transparent belly band and two light organs lead into the large round eye.
        polygon([(0, 4 + bend), (5, 8), (0, 11 + bend), (2, 8 + bend)], "s")
        line((0, 4 + bend), (4, 7), "a")
        polygon([(6, 6), (7, 3), (9, 5), (10, 6)], "a")
        polygon([(3, 8), (7, 5), (11, 5), (15, 8), (11, 10), (7, 10)], "d")
        polygon([(4, 8), (7, 6), (11, 6), (14, 8), (10, 9), (7, 9)], "b")
        line((6, 8), (10, 7), "l")
        line((8, 10), (7 + bend, 12), "a")
        dot(12, 7, "w"); dot(13, 7, "d")
        dot(5, 8, "w" if frame in (1, 2) else "a")
    elif species == "lantern":
        # A suspended lure leaves a generous black gap above the angler's heavy jaw.
        polygon([(1, 11 + bend), (6, 14), (1, 18 + bend), (2, 15 + bend)], "s")
        line((1, 11 + bend), (5, 14), "a")
        polygon([(5, 14), (7, 10), (12, 8), (17, 9), (21, 12), (22, 15),
                 (19, 14), (17, 15), (22, 17), (19, 20), (12, 20), (7, 18)], "d")
        polygon([(6, 14), (9, 10), (14, 9), (18, 11), (21, 13), (17, 13),
                 (15, 16), (18, 18), (12, 18), (8, 16)], "b")
        line((9, 11), (13, 10), "l")
        line((12, 18), (19, 19), "s")
        line((18, 16), (21, 17), "a")
        line((16, 10), (15, 6), "a")
        line((15, 6), (17, 3), "a")
        line((17, 3), (20 + bend, 4), "a")
        dot(20 + bend, 5, "w")
        dot(21 + bend, 5, "l" if frame in (1, 2) else "a")
        dot(20 + bend, 6, "a")
        if frame == 2:
            dot(20, 7, "s")
        line((10, 15), (8 + bend, 18), "s")
        dot(18, 11, "w"); dot(19, 11, "d")
    elif species == "butterfly":
        # Two tall, swept fins with negative-space notches and a dark eye band.
        lift = (0, -1, 1, 0)[frame]
        polygon([(4, 11), (2, 10 + bend), (1, 15 + bend), (6, 14)], "a")
        polygon([(5, 12), (6, 5 + lift), (4, 2 + lift), (11, 4 + lift),
                 (15, 8), (17, 11)], "b")
        polygon([(5, 14), (13, 14), (17, 15), (12, 19), (4, 22 - lift),
                 (6, 17 - lift)], "a")
        line((5, 3 + lift), (11, 6 + lift), "l")
        line((7, 6 + lift), (11, 10), "d")
        line((9, 5 + lift), (14, 10), "s")
        line((6, 20 - lift), (11, 16), "s")
        polygon([(4, 13), (9, 10), (15, 9), (19, 11), (22, 13),
                 (18, 15), (11, 16), (7, 15)], "d")
        polygon([(7, 13), (12, 11), (16, 11), (18, 13), (15, 14), (10, 14)], "b")
        line((10, 13), (14, 12), "l")
        dot(18, 11, "w");dot(19, 12, "s");dot(21, 13, "a")
    elif species == "echo":
        # Open hexagonal cage: an inner diamond and two terminal rails mark its boundaries.
        polygon([(1, 9 + bend), (4, 12), (1, 15 + bend)], "d")
        vertices = [(4, 12), (9, 6), (15, 6), (20, 12), (15, 18), (9, 18)]
        for i, (start, end) in enumerate(zip(vertices, vertices[1:] + vertices[:1])):
            line(start, end, "b" if i < 3 else "a")
        line((10, 7), (14, 7), "d"); line((10, 17), (14, 17), "s")
        for start, end in [((9, 12), (12, 9)), ((12, 9), (15, 12)),
                           ((15, 12), (12, 15)), ((12, 15), (9, 12))]:
            line(start, end, "s")
        dot(12, 12, ("b", "l", "w", "a")[frame])
        line((3, 9 + bend), (3, 15 + bend), "a")
        line((21, 9), (21, 15), "b")
        dot(18, 11, "w")
    elif species == "jelly":
        crown = (1, 0, 2, 1)[frame]
        skirt = (1, 2, 0, 0)[frame]
        polygon([(1+skirt,9),(2+skirt,5),(5,crown+2),(8,crown),
                 (11,crown+1),(14-skirt,5),(15-skirt,9)], "s")
        polygon([(2+skirt,7),(5,4+crown),(8,1+crown),(11,3+crown),
                 (14-skirt,7),(11,6),(8,7),(5,6)], "b")
        line((6,3+crown),(8,2+crown),"l")
        for k, root in enumerate((4,8,12)):
            tip = 13 + (k==1) + (frame==2)
            sway = (0,1,0,-1)[(frame+k)%4]
            line((root,9),(root+sway,11),"a")
            line((root+sway,11),(root-sway,tip),"l")
    elif species == "dart":
        polygon([(0,7+bend),(8,12),(0,16+bend),(3,12+bend)], "a")
        polygon([(4,12),(9,10),(16,10),(23,12),(15,14),(8,13)], "d")
        line((5,12),(19,11),"b")
        line((9,12),(15,12),"l")
        line((9,10),(6+bend,7),"a")
        line((10,13),(7-bend,16),"a")
        dot(18,11,"w")
        dot(15,12,("l","w","a","b")[frame])
    elif species == "shrimp":
        polygon([(0,12+bend),(3,10),(2,7),(4,4),(8,3),(12,4),
                 (14,7),(9,7),(6,6),(4,8),(5,11),(2,13+bend)], "b")
        for x,y in ((4,5),(7,4),(10,4)):
            line((x,y),(x+1,y+2),"s")
        for k in range(3):
            x=6+2*k
            line((x,7),(x-1+bend,10+((frame+k)%3==2)),"a")
        line((12,5),(15,2+bend),"l")
        dot(12,5,"w")
    elif species == "whale":
        polygon([(1,3+bend),(8,7),(10,10),(6,12),(0,13+bend),(4,9+bend)], "a")
        polygon([(6,9),(12,7),(20,4),(32,2),(41,3),(46,6),
                 (47,10),(44,13),(33,16),(22,15),(12,12)], "d")
        polygon([(7,9),(19,5),(31,3),(40,4),(45,6),(46,9),
                 (36,11),(25,12),(15,10)], "b")
        line((22,5),(31,4),"l")
        polygon([(22,6),(18+bend,1),(26,4)], "s")
        polygon([(27,11),(22+bend,18-(frame==2)),(30,15),(33,11)], "a")
        for k in range(3):
            line((36+k*3,11),(35+k*3,14-k),"s")
        dot(41,7,"w")
    elif species == "puffer":
        polygon([(1,6+bend),(5,8),(1,11+bend)], "a")
        polygon([(3,8),(4,4),(7,2),(11,3),(13,5),(14,9),
                 (12,12),(8,14),(5,12)], "s")
        polygon([(4,7),(6,4),(10,3),(13,6),(13,9),(11,11),(7,11)], "b")
        for start,end in [((4,5),(2,3)),((7,3),(6,0)),((10,3),(11,1)),
                          ((13,5),(15,4)),((12,11),(14,13)),((8,13),(8,15)),
                          ((5,12),(3,14))]:
            line(start,end,"a")
        dot(11,6,"w")
        line((6,8),(4+bend,9+(frame==2)),"l")
    elif species == "crab":
        for k in range(4):
            x=3+k*3
            toe=x+(-1 if k<2 else 1)
            lift=(frame+k)%4 == 1
            line((x,9),(toe,11),"s")
            line((toe,11),(toe+bend,14-lift),"a")
        polygon([(2,9),(3,5),(6,3),(10,3),(13,6),(13,9),(10,11),(5,11)], "b")
        line((4,8),(11,9),"s")
        line((4,6),(7,4),"l")
        for x,side in ((1,-1),(14,1)):
            line((x-side,8),(x,6+bend),"a")
            line((x,6+bend),(x+side,3+bend),"a")
            line((x,6+bend),(x-side,4+bend),"a")
        dot(9,4,"w")
        dot(12,5,"w")
    elif species == "ray":
        tip=(1,0,2,3)[frame]
        line((8,12),(5,12+bend),"a")
        line((5,12+bend),(1,11+2*bend),"a")
        polygon([(6,12),(10,9),(12,4),(10,tip),(16,4+tip),(19,8),
                 (22,12),(18,16),(15,20-tip),(10,23-tip),(12,17),(9,14)], "s")
        polygon([(7,12),(12,9),(12,3+tip),(16,6+tip),(18,10),(21,12),
                 (16,14),(12,19-tip),(13,14)], "b")
        line((9,12),(18,12),"l")
        line((13,6+tip),(15,9),"a")
        line((13,18-tip),(16,15),"a")
        dot(19,11,"w")
    elif species == "cat":
        polygon([(4,12),(4,4),(9,8),(14,7),(19,3),(19,10),(21,13),
                 (18,17),(13,19),(8,18),(5,16)], "s")
        polygon([(5,12),(5,6),(9,10),(15,8),(18,5),(18,11),(20,13),
                 (17,15),(13,17),(8,16)], "b")
        line((6,7),(7,9),"a")
        line((16,8),(18,6),"a")
        for x in (9,16):
            line((x-1,12),(x+1,12),"d")
            dot(x,12,"a" if frame==2 else "w")
        dot(13,14,"a")
        for y in (12,15):
            line((6,y),(1,y-1+bend),"a")
            line((18,y),(23,y+bend),"a")
    elif species == "parrot":
        # A squared fan at the caudal end, heavy forehead and an opening parrot beak.
        polygon([(1,5+bend),(8,8),(8,12),(1,16+bend),(2,10+bend)],"s")
        line((1,5+bend),(6,8),"a")
        polygon([(5,10),(8,6),(14,4),(20,3),(24,5),(25,8),(23,13),
                 (19,16),(13,16),(8,13)],"d")
        polygon([(6,10),(10,7),(15,5),(20,4),(23,6),(23,10),(20,13),
                 (14,14),(9,12)],"b")
        polygon([(9,7),(11,4),(19,2),(20,4)],"s")
        line((11,6),(17,4),"l")
        for x in (10,14,18):
            line((x,8),(x+1,9),"a"); dot(x+2,8,"s")
        polygon([(22,9),(25,8),(27,9),(26,11),(24,12)],"a")
        line((23,12),(25,12+(frame==2)),"l")
        dot(22,7,"w")
        line((16,12),(13+bend,15+(frame==2)),"s")
        line((9,14),(12,16),"a")
    elif species == "moray":
        # A travelling bend narrows to a single filament, without a separate tail fin.
        for x in range(35):
            taper=1-min(1,max(0,(x-22)/12))
            y=round(8+3.5*taper*math.sin(x*.24-frame*math.pi/2))
            radius=0 if x<3 else 1 if x<10 else 2
            line((x,y-radius),(x,y+radius),"b")
            if radius:
                dot(x,y+radius,"s")
            if x>8 and x%7 in (1,2):
                dot(x,y-1,"a")
            if x>14 and x%8==5: dot(x,y-2,"l")
        polygon([(27,7),(31,5),(35,4),(38,6),(39,8),(35,8),
                 (38,10+(frame==2)),(34,11),(30,10)],"b")
        line((28,9),(34,10),"s")
        line((35,8),(38,8),"d");dot(35,6,"w")
        line((37,9),(38,10+(frame==2)),"a")
    elif species == "surgeon":
        # Crescent tail, white caudal scalpel and a single long dorsal sail.
        polygon([(1,5+bend),(7,11),(7,13),(1,19+bend),(3,14+bend),(3,10+bend)],"a")
        polygon([(5,12),(8,9),(12,4),(18,2),(22,6),(23,9),(26,12),
                 (23,15),(18,20),(12,20),(8,16)],"s")
        polygon([(7,12),(11,7),(17,4),(21,7),(23,10),(25,12),
                 (20,16),(16,18),(11,17)],"b")
        line((11,6),(16,3),"a"); line((16,3),(18,3),"l")
        line((12,9),(16,6),"s");line((14,12),(18,8),"s")
        line((10,15),(13,17),"a")
        line((18,13),(15+bend,15+(frame==2)),"l")
        line((5,13),(8,12),"w");dot(22,10,"w")
        dot(25,12,"a")
    elif species == "sunfish":
        # Paired opposed paddles, a clipped scalloped rear edge and a large round flank.
        sweep=(-1,1,2,0)[frame]
        polygon([(8,10),(8+sweep,2),(9+sweep,0),(15,7),(15,10)],"s")
        line((9+sweep,1),(14,7),"a")
        polygon([(9,20),(15,20),(12-sweep,27),(9-sweep,29),(8,26)],"s")
        line((13,23),(9-sweep,28),"a")
        polygon([(4,9),(9,6),(15,6),(20,8),(23,11),(24,14),(25,16),
                 (22,18),(20,21),(16,23),(10,24),(5,21),(3,21),(4,18),
                 (2,17),(4,15),(2,13),(4,12)],"d")
        polygon([(6,10),(10,7),(16,7),(20,9),(22,12),(23,15),
                 (20,19),(16,21),(11,22),(7,20),(6,16)],"b")
        line((9,9),(14,8),"l");line((15,20),(19,18),"s")
        line((5,10),(5,20),"a")
        line((12,15),(10+sweep,17),"s");dot(21,12,"w");dot(24,16,"a")
    else:
        draw_expansion(species,frame,polygon,line,dot)
    return pixels


def publish(path, data, check):
    if check:
        if not path.exists() or path.read_text(encoding="utf-8") != data:
            raise SystemExit(f"Regenerate {path}")
    else:
        path.write_text(data, encoding="utf-8", newline="\n")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    fish_list = json.loads((root / "assets/fish.json").read_text(encoding="utf-8"))
    # ID is the persisted and wire identity. The input document may be reordered.
    fish_list.sort(key=lambda fish: fish["id"])
    if [fish["id"] for fish in fish_list] != list(range(28)):
        raise SystemExit("Expected one stable ID for each catalog slot (0–27)")
    if not all(4 <= len(fish["ascii"]) <= 10 and fish["cue"] for fish in fish_list):
        raise SystemExit("Each fish needs a 4–10 character motif and a recognition cue")
    output = ["// Generated by assets/gen_sprites.py.", "#pragma once", "namespace hq {"]
    for fish in fish_list:
        i = fish["id"]
        output.append(f"static const Color colourways_{i}[][6] = {{")
        for ramp in colourways(fish):
            output.append("    {"+", ".join(f"0x{x:04x}" for x in ramp)+"},")
        output.append("};")
        output.append(f"static const Color sprite_{i}[] = {{")
        for frame in range(4):
            pixels = make_frame(fish, frame)
            output.extend("    " + ", ".join(f"0x{x:04x}" for x in pixels[n:n+fish["size"][0]]) + ","
                          for n in range(0, len(pixels), fish["size"][0]))
        output.append("};")
        output.append(f"static const uint8_t character_{i}[] = {{")
        for left in (False, True):
            for frame in range(4):
                marks = glyph_frame(fish, make_frame(fish,frame), frame, left)
                packed = [a | b<<4 for a,b in zip(marks[::2],marks[1::2])]
                output.extend("    "+", ".join(f"0x{x:02x}" for x in packed[n:n+24])+","
                              for n in range(0,len(packed),24))
        output.append("};")
    output.append("static const Species fish_db[] = {")
    for fish in fish_list:
        i = fish["id"]
        w, h = fish["size"]
        primary, accent = map(rgb565, fish["colors"])
        glyphs = ", ".join(f"0x{ord(c):x}" for c in fish["ascii"])
        output.append(f"    {{{fish['region']}, {fish['rarity']}, {fish['affinity']}, {w}, {h}, " +
                      f"0x{primary:04x}, 0x{accent:04x}, {{{glyphs}}}, {len(fish['ascii'])}, " +
                      f"sprite_{i}, character_{i}, colourways_{i}}},")
    output += ["};", "}", ""]
    publish(root / "firmware/core/fish_db.h", "\n".join(output), args.check)
if __name__ == "__main__":
    main()

