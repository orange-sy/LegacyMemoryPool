"""Lay out readable punctuation and register names on each animated device sprite."""

import math

# Narrow device glyphs, inked in screen reading order for both headings.
FONT = {
    ":": ("1","0","0","1"),
    "/": ("001","010","100"), "O": ("0110","1001","1001","1001","0110"),
    "0": ("111","101","101","111"), "x": ("101","010","101"),
    "G": ("0111","1000","1011","1001","0111"),
    "C": ("011","100","100","100","011"),
    "A": ("010","101","111","101"), "X": ("101","101","010","101"),
    "F": ("111","100","110","100"), "#": ("01010","11111","01010","11111","01010"),
    "*": ("00100","10101","01110","10101","00100"), "o": ("010","101","010"),
    "@": ("0110","1001","1011","1000","0111"), "_": ("111",),
    "(": ("01","10","10","01"), ")": ("10","01","01","10"),
    "=": ("111","000","111"), "c": ("011","100","100","011"),
    ";": ("01","00","01","10"), ">": ("10","01","10"),
    "<": ("01","10","01"), "[": ("11","10","10","11"), "]": ("11","01","01","11"),
    "w": ("10101","10101","01010"), "v": ("101","010"),
    "d": ("00100","01010","10001","01010","00100"),
}

def glyph_frame(fish, pixels, frame, facing_left):
    width, height = fish["size"]
    shape = fish["shape"]
    output = [0] * len(pixels)
    lit = [(i%width,i//width) for i,ink in enumerate(pixels) if ink]
    left, right = min(x for x,y in lit), max(x for x,y in lit)
    top, bottom = min(y for x,y in lit), max(y for x,y in lit)
    # Leave gaps around the bright characters. Keep articulated extrema, thin
    # appendages and eye/lamp glints at their actual locations in this frame.
    rim = {}
    for x,y in lit:
        i = y*width+x
        count = sum(0<=u<width and 0<=v<height and bool(pixels[v*width+u])
                    for u,v in ((x-1,y),(x+1,y),(x,y-1),(x,y+1)))
        outer = x in (left,right) or y in (top,bottom)
        if outer or count<=2 or (count==3 and (x+2*y)%6<3):
            output[i] = 1 if y<height/2 else 2
        if pixels[i] == 0xf7ff:
            output[i] = 5
        if outer:
            rim[i] = output[i]

    # Anatomical punctuation turns with its host; alphanumeric labels keep
    # their reading order inside the same patch of skin when the animal turns.
    def write(text, x, y, ink=3, upright=False):
        masks = [FONT[ch] for ch in text]
        length = sum(len(rows[0]) for rows in masks) + len(masks)-1
        h = max(len(rows) for rows in masks)
        for row in range(max(0,y-1), min(height,y+h+1)):
            for col in range(max(0,x-1),min(width,x+length+1)):
                output[row*width+col] = 0
        offset = 0
        for rows in masks:
            for dy,row in enumerate(rows):
                baseline = h-len(rows)
                for dx,bit in enumerate(row):
                    k = offset + dx
                    px = x+(length-1-k if upright and facing_left else k)
                    py = y+dy+baseline
                    if bit=="1" and left<=px<=right and top<=py<=bottom:
                        output[py*width+px] = ink
            offset += len(rows[0])+1

    bend = (0,1,0,-1)[frame]
    if shape == "fish":
        write("((",4,6)
        write("o",11,6,5)
    elif shape == "jelly":
        write("[0x]",2,4+(frame==2),3,True)
    elif shape == "dart":
        write("FF",6,10,3,True)
        write(">>",16,11,4)
    elif shape == "shrimp":
        write("c",2,5,3,True)
        write("=",7,4,4)
        write(";",12,5,5)
    elif shape == "lantern":
        write("@_@",7,11,3,True)
        write("*",18+bend,3,5)
    elif shape == "whale":
        write("[==",7,7,4)
        write("GC",19,6,3,True)
        write("==]",30,7,4)
    elif shape == "puffer":
        write("#",6,6,3)
    elif shape == "crab":
        write("[AX]",1,5,3,True)
    elif shape == "butterfly":
        write(">*<",6,10,3)
        write("o",18,10,5)
    elif shape == "ray":
        write("d",11,10,3)
        write(">",19,11,4)
    elif shape == "cat":
        write("w",11,13,4)
        write("=",1,12+bend,4)
        write("=",20,12+bend,4)
        for eye in (9,16):
            output[12*width+eye] = 4 if frame==2 else 5
    elif shape == "echo":
        write("<0>",7,10,3)
    elif shape == "parrot":
        write(">>",11,7)
        write("v",24,9,4)
    elif shape == "moray":
        for x in (12,21):
            y=round(8+3.5*math.sin((x+1)*.24-frame*math.pi/2))
            write("o",x,y-1,4)
        write(">",36,7,3)
    elif shape == "surgeon":
        write("//",12,8,3)
        write("_",5,12,5)
    elif shape == "sunfish":
        write("O",10,12,3)
        write("=",16,15,4)
    elif shape=="goby":
        write("oo",13,6,3)
    elif shape=="glider":
        write(">",12,10);write("/",7,4+bend,4)
    elif shape=="hatchet":
        write(":",11,11,4);write("_",11,16,3)
    elif shape=="glasssquid":
        write("[]",11,8,3)
    elif shape=="platecat":
        write("#",13,6,4)
    elif shape=="seahorse":
        write(":",10,12,3);write("o",12,4,5)
    elif shape=="lion":
        write("//",11,10,3)
    elif shape=="trumpet":
        write("==",14,7,3)
    elif shape=="flatfish":
        write("oo",17,4,5)
    elif shape=="box":
        write("X",10,8,3,True)
    elif shape=="knife":
        write("_",15,8,3);write(">",29,6,4)
    elif shape=="oarfish":
        write("==",16,7,3);write(">",34,6,4)
    for i,ink in rim.items():
        if not output[i]:
            output[i] = ink
    # The tail crosses neutral twice per cycle; the returning stroke lights
    # a photophore, pointer tip, lure, belly spine or terminal rail.
    organs = {"fish": (5,6), "dart": (20,12), "lantern": (20,5),
              "puffer": (8,14), "echo": (21,12), "parrot": (25,11), "surgeon": (6,11)}
    if frame==2 and shape in organs:
        x,y = organs[shape]
        output[y*width+x] = 4 if shape=="lantern" else 5
    return output
