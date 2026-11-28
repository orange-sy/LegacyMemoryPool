"""Original device-resolution anatomy and fin cycles for IDs 017 to 028."""
import math


def draw_expansion(shape, frame, polygon, line, dot):
    beat=(0,1,0,-1)[frame]
    sweep=(-1,0,2,1)[frame]
    if shape=="goby":
        # Low perched body, two separate dorsal blisters and weight-bearing pelvic discs.
        polygon([(0,6+beat),(6,9),(6,11),(0,14+beat),(1,10+beat)],"a")
        polygon([(4,10),(8,7),(13,7),(15,5),(20,4),(23,5),(24,8),(25,10),
                 (23,13),(18,13),(14,12),(8,12)],"d")
        polygon([(5,10),(10,8),(14,8),(17,6),(21,5),(23,7),(24,10),(19,11),(12,11)],"b")
        polygon([(8,8),(8,4+beat),(11,5),(12,7)],"s")
        polygon([(12,7),(14,3),(17,4),(17,6)],"a")
        polygon([(13,11),(12+beat,14),(10+beat,15),(10,12)],"s")
        polygon([(18,11),(19+sweep,14),(16+sweep,15),(15,12)],"a")
        line((16,7),(19,6),"l");line((22,11),(24,10),"a");dot(21,7,"w")
    elif shape=="glider":
        # Two scimitar pectorals fold back to the tail; neither is a dorsal sail.
        polygon([(2,9+beat),(7,12),(4,18+beat),(2,20+beat),(3,14)],"a")
        polygon([(9,12),(4,2+sweep),(8,4+sweep),(17,10),(20,12)],"s")
        line((5,3+sweep),(13,9),"a");line((8,5+sweep),(13,10),"l")
        polygon([(9,13),(17,12),(20,14),(10,19),(2,23-sweep),(5,19-sweep)],"b")
        line((4,21-sweep),(15,15),"a");line((7,19-sweep),(12,17),"s")
        polygon([(4,13),(12,10),(23,10),(28,11),(31,12),(27,14),(16,15),(8,14)],"d")
        line((7,12),(24,11),"b");line((14,13),(27,12),"l")
        line((18,15),(11+sweep,18),"a");dot(27,11,"w")
    elif shape=="hatchet":
        polygon([(0,8+beat),(6,11),(1,15+beat),(2,11)],"s")
        polygon([(4,11),(8,8),(13,7),(17,5),(20,6),(22,9),(23,10),(20,12),
                 (18,16),(11,22),(8,23),(8,14)],"d")
        polygon([(6,10),(12,8),(17,6),(20,7),(22,10),(17,13),(10,18),(10,12)],"b")
        polygon([(8,9),(8+sweep,4),(13,6),(13,8)],"s")
        line((11,10),(17,8),"l");line((11,16),(17,12),"s")
        line((8,21),(15,17),"a")
        for x,y in ((10,20),(13,18),(16,16)):dot(x,y,"w" if frame%3 else "a")
        dot(19,8,"w")
    elif shape=="glasssquid":
        # Empty core inside the mantle, twin rear fins and independently curling feeding arms.
        polygon([(1,11),(6,5+beat),(10,4+beat),(12,9)],"s")
        polygon([(1,11),(7,17-beat),(10,18-beat),(13,14)],"s")
        polygon([(1,11),(5,9),(13,7),(19,8),(22,10),(23,13),
                 (19,16),(12,16),(5,13)],"b")
        polygon([(5,11),(13,9),(18,9),(20,11),(18,13),(12,14)],"d")
        line((8,10),(15,9),"l"); line((10,13),(16,12),"a")
        polygon([(19,10),(23,9),(25,11),(24,14),(20,14)],"s")
        dot(22,10,"w")
        for k in range(4):
            root=10+k
            end=5+4*k+(0,1,-1,0)[(k+frame)%4]
            line((24,root),(27,root+(k-1)),"a")
            line((27,root+k-1),(30-(k%2),end),"l" if k==1 else "b")
    elif shape=="platecat":
        polygon([(0,4+beat),(7,8),(7,10),(1,13+beat),(3,9)],"s")
        polygon([(5,9),(10,6),(15,5),(21,5),(26,7),(28,10),
                 (26,12),(18,13),(10,12)],"d")
        polygon([(7,9),(12,7),(19,6),(25,7),(27,10),(20,11),(11,10)],"b")
        polygon([(11,6),(13+sweep,1),(17,5)],"a")
        for x in (10,14,18):
            line((x,7),(x+1,9),"s");dot(x+2,7,"l")
        polygon([(19,11),(15+beat,15),(20,14),(22,11)],"a")
        line((26,10),(28,8),"a");line((28,8),(31,5+beat),"l")
        line((26,11),(28,13),"a");line((28,13),(31,15-beat),"l")
        dot(24,8,"w")
    elif shape=="seahorse":
        # Upright neck and coiled prehensile tail without a conventional caudal fin.
        polygon([(6,8),(8,4),(8,2),(11,3),(13,2),(14,4),(17,6),
                 (21,6),(21,8),(15,9),(12,8),(12,10),(15,14),(14,18),
                 (11,21),(9,23),(7,23),(9,18),(8,15),(5,13)],"d")
        polygon([(7,8),(9,5),(13,4),(16,6),(20,7),(14,7),(11,7),
                 (10,10),(13,13),(13,17),(10,19),(10,15),(7,12)],"b")
        polygon([(7,11),(3+beat,10),(3+sweep,15),(8,16)],"s")
        line((8,21),(6,24),"b");line((6,24),(8,27),"a")
        line((8,27),(12+sweep,27),"a");line((12+sweep,27),(14+sweep,24),"b")
        line((14+sweep,24),(11+sweep,23),"b");dot(10+sweep,24,"l")
        dot(11,13,"l");dot(11,16,"a");dot(14,5,"w")
    elif shape=="lion":
        polygon([(1,9+beat),(8,13),(2,17+beat),(2,14)],"a")
        for k in range(5):
            x=7+k*3
            line((x+2,11),(x-2+sweep,2+(k%2)*2),"a")
            dot(x-2+sweep,2+(k%2)*2,"l")
        polygon([(5,13),(10,9),(17,8),(24,9),(27,11),(28,14),
                 (24,16),(16,18),(10,16)],"b")
        for x in (9,13,17,21):
            line((x+2,10),(x,15),"s");dot(x+2,10,"l")
        polygon([(19,13),(17,19),(8+beat,24),(7,22),(11,16)],"s")
        for x,y in ((8,23),(12,22),(16,19)):
            line((18,14),(x+sweep,y),"a")
        line((22,16),(24,19+beat),"a");dot(25,11,"w")
    elif shape=="trumpet":
        polygon([(1,5+beat),(8,8),(8,10),(1,15+beat),(2,10)],"s")
        polygon([(5,9),(12,6),(20,6),(24,7),(27,8),(34,8),
                 (35,10),(28,10),(24,10),(20,12),(12,12)],"d")
        polygon([(7,9),(14,7),(21,7),(25,8),(27,9),(22,10),
                 (14,11)],"b")
        polygon([(10,7),(9+sweep,2),(12,3),(15,7)],"a")
        line((15,8),(22,8),"l");line((25,9),(34,9),"a")
        line((16,11),(13+sweep,14),"s");dot(24,7,"w")
        dot(34,8,"l")
    elif shape=="flatfish":
        polygon([(0,7+beat),(7,8),(2,13+beat),(1,12)],"s")
        polygon([(4,9),(8,6),(11,4),(17,3),(21,4),(25,6),(27,8),
                 (21,10),(16,12),(10,12)],"a")
        polygon([(5,9),(11,6),(17,4),(22,5),(25,7),(23,9),
                 (16,11),(10,10)],"b")
        for x in (8,11,14,17):
            dot(x,7+(x+frame)%2,"s");dot(x+1,9,"l")
            line((x,11),(x+1,12+(frame+x)%2),"s")
        if frame==2: line((15,11),(14,14),"a")
        dot(21,5,"w");dot(23,6,"w");line((24,8),(26,8),"d")
    elif shape=="box":
        polygon([(0,6+beat),(5,8),(5,12),(0,14+beat),(2,10)],"a")
        polygon([(4,7),(6,4),(8,5),(15,5),(17+sweep,2),(18,6),
                 (20,7),(20,10),(21,11),(19,13),(18,16),(7,16),(5,14)],"s")
        polygon([(6,7),(9,6),(16,6),(19,8),(19,12),(16,14),(7,13)],"b")
        line((7,7),(14,7),"l");line((8,12),(15,13),"a")
        line((9,9),(12,12),"s");line((12,9),(9,12),"s")
        line((12,14),(10+sweep,16),"a");dot(17,8,"w")
    elif shape=="knife":
        # The back stays still while the long anal fin carries a travelling scallop.
        for x in range(34):
            roof=8 if x<7 else 7 if x<16 else 5 if x<26 else 6
            depth=min(5,1+x//5)
            base=roof+depth
            wave=round(1.5*math.sin(.53*x+frame*math.pi/2))
            line((x,roof),(x,base),"b")
            if x>6:line((x,base),(x,base+2+wave),"s")
            if x%3==0 and x>7:dot(x,base+2+wave,"a")
        polygon([(27,6),(30,5),(34,7),(35,8),(32,10),(28,10)],"b")
        line((17,6),(24,5),"l");line((23,10),(20+sweep,12),"a");dot(31,6,"w")
    elif shape=="oarfish":
        for x in range(41):
            y=8+round(1.25*math.sin(x*.24-frame*math.pi/2)*(1-x/41))
            d=1 if x<8 else 2
            line((x,y-d),(x,y+d),"b")
            dot(x,y-d-1,"a")
            if x%6==2 and x>8:line((x,y),(x+1,y+1),"s")
        polygon([(35,6),(38,5),(41,6),(43,9),(40,11),(36,10)],"b")
        line((37,6),(35+sweep,2),"a");line((35+sweep,2),(31+sweep,1),"l")
        line((39,6),(39+beat,2),"a");dot(39+beat,1,"a")
        line((36,10),(34+beat,14),"a");dot(40,7,"w")
    else:
        raise ValueError(f"Unknown expansion shape {shape}")
