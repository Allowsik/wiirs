"""Rasterize the room and independent transparent pixel sprites for Wii."""

import math
import random
import io
import struct
import wave
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont
from closeups import make_closeups

ROOT = Path(__file__).resolve().parents[1]
W, H = 448, 252
OX, OY = 185, 56
TILE_WIDTH = 13
EDGE = "#302939"
WOOD = ("#e5c599", "#b69874", "#8e715c")
DARK = ("#4b4951", "#36333d", "#26242c")
METAL = ("#c5c6bb", "#9b9e94", "#72786e")
objects = []


def project(x, y, z=0):
    return round(OX + TILE_WIDTH * (x + y - 10)), round(OY + TILE_WIDTH * (10 - x + y) / 2 - z)


def box_faces(x, y, w, d, z, h):
    a, b, c, e = (project(i, j, z) for i, j in
                   ((x,y), (x+w,y), (x+w,y+d), (x,y+d)))
    lift = lambda p: (p[0], p[1] - h)
    A, B, C, E = map(lift, (a,b,c,e))
    return ((e,c,C,E), (a,e,E,A), (A,B,C,E))


def box(draw, x, y, w, d, z, h, palette, stroke=EDGE):
    for face, color in zip(box_faces(x,y,w,d,z,h), (palette[1],palette[2],palette[0])):
        draw.polygon(face, fill=color, outline=stroke)


def line(draw, points, color, width=1):
    draw.line([project(*p) for p in points], fill=color, width=width)


def dot(draw, x, y, z, color):
    draw.point(project(x,y,z), fill=color)


def panel(draw, points, color, stroke=EDGE):
    draw.polygon([project(*p) for p in points], fill=color, outline=stroke)


def side_panel(draw, x, y, d, bottom, top, color, stroke=None):
    panel(draw, [(x,y,bottom),(x,y+d,bottom),(x,y+d,top),(x,y,top)], color, stroke)


def front_panel(draw, x, y, w, bottom, top, color, stroke=None):
    panel(draw, [(x,y,bottom),(x+w,y,bottom),(x+w,y,top),(x,y,top)], color, stroke)


def glass(draw, x, y, w, bottom, top):
    front_panel(draw,x,y,w,bottom,top,"#4f4e50")
    front_panel(draw,x+.12,y,w-.25,bottom+2,top-2,"#95938d","#5f5e5e")
    for z in range(bottom+3,top-2,2):
        line(draw, [(x+.18,y,z),(x+w-.18,y,z)], "#686765")
    line(draw, [(x+w*.5,y,bottom),(x+w*.5,y,top)], "#58575a", 2)
    for f in (.22,.75):
        line(draw, [(x+w*f,y,bottom+3),(x+w*f,y,top-2)], "#8a8881")
    line(draw, [(x-.05,y,bottom-1),(x+w+.05,y,bottom-1)], "#ccb5a1")


def base_room():
    im = Image.new("RGB", (W,H), "#181c2b")
    draw = ImageDraw.Draw(im)
    for y in range(H):
        for x in range(W):
            if (x + 2*y) % 17 == 0 and y % 4 == 0:
                draw.point((x,y), fill="#202539")
    panel(draw, [(0,0,-6),(10,0,-6),(10,16,-6),(0,16,-6)], "#101421", None)
    box(draw, 0,0,10,16,-5,5,("#a2715d","#765043","#53404a"))
    rng = random.Random(142)
    for y in range(16):
        for x in range(10):
            color = rng.choice(("#aaa092","#bbb0a0","#b6aa99","#b2a695","#b9ad9d"))
            panel(draw, [(x,y,0),(x+1,y,0),(x+1,y+1,0),(x,y+1,0)], color, "#978b82")
            for _ in range(3):
                dot(draw,x+rng.uniform(.15,.85),y+rng.uniform(.15,.85),0,
                    rng.choice(("#bfb3a1","#a69a8b","#c1b6a8")))
    box(draw,10,0,.25,16,0,46,("#e7dcc6","#827981","#baa89c"))
    box(draw,-.25,-.25,10.25,.25,0,46,("#f4e7d0","#d4c3b4","#a89b94"))
    for z in (2,4,43):
        line(draw, [(10,16,z),(10,0,z),(0,0,z)], "#e8c1a8" if z != 4 else "#9c7580")
    for x,w in ((.25,2.95),(3.25,2.1),(5.83,1.9),(7.79,1.95)):
        glass(draw,x,.02,w,13,44)
    for x in (2.12,8.94):
        px,py = project(x,.28,36)
        draw.line((px,py-9,px,py-4), "#706970")
        draw.ellipse((px-4,py-5,px+4,py+5), "#ae957e")
        draw.ellipse((px-3,py-4,px+3,py+4), "#f3e5cb")
        for dy in (-2,0,2):
            draw.line((px-2,py+dy,px+2,py+dy), "#d8c8ad")
    # Cutaway sill and entrance gap.
    line(draw, [(3.38,16,1),(10,16,1)], "#bf917e", 2)
    line(draw, [(0,0,1),(0,16,1),(1.72,16,1)], "#bf917e", 2)
    line(draw,[(1.72,15.95,0),(3.38,15.95,0)],"#f0bc8d",2)
    # Cable on the floor, then up the wall just to the left of the TV cabinet.
    line(draw,[(6.91,7.05,0),(7.22,7.05,0),(8.22,7.04,0),
               (8.55,5.97,0),(9.99,5.97,0),(9.99,5.97,7)],"#51484d")
    side_panel(draw,9.98,5.73,.46,6,10,"#ddd1bb","#8c7d79")
    dot(draw,9.97,5.91,8,"#302c37")
    dot(draw,9.97,6.04,8,"#302c37")
    return im


def add(name, rect, paint, action=0, solid=True, variant=0, contact=None, seat_direction=2):
    im = Image.new("RGBA",(W,H))
    draw = ImageDraw.Draw(im)
    paint(draw, *rect)
    bounds = im.getbbox()
    if bounds is None:
        raise ValueError(name)
    x,y,w,d = rect
    sprite = im.crop(bounds)
    objects.append((name,rect,bounds[:2],sprite,action,solid,variant,
                    contact if contact is not None else (x+w*.5,y+d*.5),seat_direction))


def cabinet(draw,x,y,w,d,z,height,palette=WOOD):
    box(draw,x,y,w,d,z,height,palette)
    for f in (.35,.7):
        line(draw,[(x+.07,y+d,z+height*f),(x+w-.06,y+d,z+height*f)], "#644950")
    for f in (.28,.72):
        line(draw,[(x+w*f,y+d,z+height*.18),(x+w*f,y+d,z+height*.23)], "#e5bd87")
    line(draw,[(x,y+d,z+height),(x+w,y+d,z+height)],palette[0])


def games(draw,x,y,w,d):
    box(draw,x,y,w,d,0,39,METAL)
    X=x-.015
    colors=("#9a4742","#cc8a47","#536e84","#607050","#bcb084","#d4c7a2")
    side_panel(draw,X,y+.09,d-.18,10,37,"#484a44")
    rng=random.Random(231)
    for i in range(4):
        z=11+i*7
        for j in range(4):
            q=y+.16+j*(d-.24)/4
            for h in range(2 if i==3 else 3):
                length=rng.uniform(.39,.66)
                k=q+rng.uniform(0,.1)
                side_panel(draw,X,k,length,z+h*2,z+h*2+1,colors[(i+j+h)%6])
                dot(draw,X,k+length*.55,z+h*2+1,"#e4d7b6")
        line(draw,[(X,y+.10,z-1),(X,y+d-.08,z-1)],"#a4a79c")
    for f in (.06,.5,.94):
        line(draw,[(X,y+d*f,1),(X,y+d*f,38)],"#b6b9ab")
    for q in (y+d*.46,y+d*.54):
        for z in (5,24):
            dot(draw,X,q,z,"#4c5049")
    for q,z in ((y+.2,30),(y+1.6,23),(y+2.35,23)):
        line(draw,[(X,q,z),(X,q+.5,z+4)],"#aeafa0")
    box(draw,x+.03,y+.19,w-.08,1.05,39,7,("#d3c7b1","#ddd2be","#b5a389"))
    side_panel(draw,x+w-.04,y+.31,.79,40,45,"#5b3e50")
    for q in (.52,.84):
        px,py=project(x+w-.02,y+q,42)
        draw.ellipse((px-1,py-1,px+1,py+1),outline="#d27c83")
    box(draw,x+.16,y+1.66,w-.3,.91,39,2,DARK)
    box(draw,x+.13,y+2.63,w-.21,.47,39,2,METAL)


def board(draw,x,y,w,d):
    for q in (y+.32,y+d-.31):
        line(draw,[(x+w-.06,q,0),(x+.31,q,27)],"#79604d",2)
        line(draw,[(x+.15,q,0),(x+.39,q,35)],"#ae8057",3)
        line(draw,[(x+.16,q,1),(x+.39,q,35)],"#d2a370")
    a=x+.38
    side_panel(draw,a,y,d,7,32,"#b6b9b2","#736e6e")
    side_panel(draw,a,y+.10,d-.20,9,30,"#eae9df")
    line(draw,[(a,y+.13,30),(a,y+d-.12,30)],"#fcf9eb")
    line(draw,[(a,y+.13,10),(a,y+d-.12,10)],"#d0d5ce")
    box(draw,a-.04,y-.04,.19,d+.08,7,2,("#ccc4b1","#a3836a","#89756c"),None)
    for q,z in ((.30,23),(.44,19),(.30,16),(1.18,24),(1.28,21),(1.25,18)):
        line(draw,[(a,y+q,z),(a,y+q+.13,z+1),(a,y+q+.22,z),(a,y+q+.34,z+1)],"#777e78")
    line(draw,[(a,y+1.55,17),(a,y+1.55,12),(a,y+2.25,12)],"#808989")
    line(draw,[(a,y+1.64,13),(a,y+1.79,14),(a,y+1.94,14),(a,y+2.19,18)],"#6c9094")
    swag=[(a,y+j*d/32,32-round(3*math.sin(math.pi*j/32))) for j in range(33)]
    line(draw,swag,"#a47832",3)
    for j,(sx,sy,sz) in enumerate(swag):
        dot(draw,sx,sy,sz+(j%3==0),("#d4a449","#ebc76b","#a57a34")[j%3])
    for q in (y+.06,y+d-.06):
        line(draw,[(a,q,30),(a,q,12)],"#bb8e42",2)
        for z in range(13,30,3):
            dot(draw,a,q,z,"#e7c56e")
    line(draw,[(a,y+.50,26),(a,y+.72,26)],"#d6a53f",2)
    for i,color in enumerate(("#a34234","#3f4b51","#5d829e")):
        line(draw,[(a+.08,y+1.25+i*.28,9),(a+.08,y+1.45+i*.28,9)],color)


def cardboard(draw,x,y,w,d):
    box(draw,x,y,w,d,0,5,("#64503d","#b08a60","#906745"))
    panel(draw,[(x,y+d,5),(x+w,y+d,5),(x+w-.04,y+d+.24,7),
                (x-.06,y+d+.24,7)],"#cfac7b","#8d6948")
    panel(draw,[(x,y,5),(x,y+d,5),(x-.23,y+d-.05,8),
                (x-.23,y+.02,8)],"#ba946b","#876448")
    line(draw,[(x+w*.58,y+d,1),(x+w*.58,y+d,4)],"#d8b27d")


def table(draw,x,y,w,d,height=14):
    for u in (x+.09,x+w-.23):
        for v in (y+.11,y+d-.26):
            box(draw,u,v,.15,.15,0,height,("#928892","#655b67","#4b4552"))
    box(draw,x,y,w,d,height,2,WOOD)
    for j in range(1,7):
        line(draw,[(x+w*j/8,y+.05,height+2),(x+w*j/8,y+d-.05,height+2)],
             "#e6a360" if j%2 else "#f8c685")
    line(draw,[(x,y+d,height+2),(x+w,y+d,height+2)],"#ffd091")


def laptop(draw,x,y,z,open_screen=True):
    box(draw,x,y,.68,.48,z,1,("#a2a3a9","#777a8a","#4d4e5e"))
    if open_screen:
        panel(draw,[(x,y,z+1),(x+.68,y,z+1),(x+.62,y-.08,z+7),(x,y-.08,z+7)],
              "#3c4967")
        line(draw,[(x+.11,y-.01,z+3),(x+.54,y-.01,z+3)],"#62a99c")
    else:
        dot(draw,x+.36,y+.21,z+1,"#e3cfb6")


def desk(draw,x,y,w,d,on=False):
    table(draw,x,y,w,d,12)
    box(draw,x+.6,y+.37,.45,.34,14,1,DARK)
    box(draw,x+.74,y+.47,.14,.12,15,3,METAL)
    panel(draw,[(x+.28,y+.45,16),(x+1.13,y+.45,16),
                (x+1.13,y+.45,25),(x+.28,y+.45,25)],"#1f2434")
    panel(draw,[(x+.37,y+.45,18),(x+1.04,y+.45,18),
                (x+1.04,y+.45,23),(x+.37,y+.45,23)],
          "#69bf9b" if on else "#444e6b",None)
    box(draw,x+.44,y+.98,.71,.24,14,1,DARK)
    box(draw,x+1.32,y+1.03,.22,.21,14,1,METAL)
    line(draw,[(x+2.03,y+.32,14),(x+2.03,y+.32,22),(x+1.76,y+.34,24)],"#40333e",2)
    box(draw,x+1.59,y+.28,.24,.25,22,3,DARK)


def chair(draw,x,y,w,d,back,coat=False):
    cx,cy=x+w*.5,y+d*.5
    px,py = project(cx,cy)
    draw.ellipse((px-6,py-2,px+6,py+2),fill="#986958")
    for a,b in ((.36,0),(-.38,0),(0,.37),(0,-.37)):
        line(draw,[(cx,cy,1),(cx+a,cy+b,0)],"#463a46",2)
    box(draw,cx-.07,cy-.07,.14,.14,1,6,DARK)
    box(draw,x+.07,y+.07,w-.14,d-.14,7,3,DARK)
    if back in ("right","left"):
        bx=x+w-.19 if back=="right" else x+.07
        box(draw,bx,y+.05,.14,d-.1,8,11,DARK)
        line(draw,[(bx+.15,y+.17,17),(bx+.15,y+d-.19,17)],"#73707c")
        for q in (y+.05,y+d-.12):
            box(draw,x+.21,q,w-.42,.08,12,1,DARK)
    else:
        by=y+d-.19 if back=="front" else y+.07
        box(draw,x+.05,by,w-.1,.14,8,11,DARK)
        line(draw,[(x+.16,by+.15,17),(x+w-.17,by+.15,17)],"#73707c")
        for q in (x+.05,x+w-.12):
            box(draw,q,y+.22,.08,d-.43,12,1,DARK)
    if coat:
        box(draw,x+.04,y+.24,.25,.61,6,9,("#a67e62","#6f5154","#503e49"))


def tree(draw,x,y,w,d):
    table(draw,x,y,w,d,11)
    box(draw,x+.72,y+.42,.44,.47,13,3,("#ae6d54","#864640","#6e3d42"))
    px,py=project(x+.94,y+.65,16)
    draw.rectangle((px-1,py-4,px+1,py+1),fill="#714b3e")
    for i in range(3):
        s=8-i*2
        yy=py-2-i*5
        draw.polygon([(px-s,yy),(px,yy-11),(px+s,yy),(px,yy+2)],
                     "#23574d" if i%2==0 else "#2f6856", "#203e3e")
        draw.line([(px-s+2,yy-1),(px,yy-8)],"#4e8360")
        draw.point((px-i-2,yy-1),"#db613d")
        draw.point((px+i+2,yy-3),"#ffd576")
    draw.point((px,py-24),"#ffe394")
    box(draw,x+.35,y+1.03,.57,.53,13,1,("#f0ddba","#c2a491","#a8867c"))


def trophies(draw,x,y,w,d):
    box(draw,x,y,w,d,0,33,WOOD)
    front_panel(draw,x+.13,y+d,w-.26,11,31,"#544037")
    for z in (12,19,25,32):
        front_panel(draw,x+.11,y+d,w-.22,z-1,z,"#c6a378")
    for z in (13,20):
        for i,col in enumerate(("#a94542","#567893","#9d9a51")):
            front_panel(draw,x+.2+i*.18,y+d+.01,.13,z,z+5,col)
            dot(draw,x+.26+i*.18,y+d+.01,z+1,"#e2d3ac")
        for a in range(3):
            line(draw,[(x+.85,y+d,z+1+a),(x+w-.24,y+d,z+1+a)],
                 ("#30292c","#73605c","#b3a08c")[a])
    for a in range(3):
        line(draw,[(x+.27,y+d,26+a),(x+w-.27-a*.13,y+d,26+a)],
             ("#4d515b","#8d756c","#ddd1b9")[a])
    line(draw,[(x+w*.48,y+d,1),(x+w*.48,y+d,11)],"#97795f")
    for u in (.38,.59):
        line(draw,[(x+w*u,y+d,5),(x+w*u,y+d,8)],"#e5cc98")
    for q,h,half,color,light in ((x+.31,15,4,"#9f9e94","#f4e3bf"),
                                   (x+.95,9,3,"#bd8b46","#f4cc75")):
        box(draw,q,y+.26,.33,.31,33,2,DARK)
        px,py=project(q+.17,y+.39,35)
        draw.line((px,py,px,py-h),color,2)
        draw.polygon([(px-half,py-h),(px+half,py-h),(px+1,py-4),(px-1,py-4)],color)
        for dy in range(1,h-4,2):
            draw.line((px-max(1,half-dy//3),py-h+dy,px+1,py-h+dy),light)
    px,py=project(x+w-.29,y+.56,35)
    draw.polygon([(px-2,py-3),(px,py-5),(px+2,py-3),(px,py-1)],"#d5a55a")
    for j in range(29):
        q=x+w*j/28
        z=32-round(6*math.sin(math.pi*j/28))
        line(draw,[(q,y+d+.03,z-1),(q,y+d+.03,z+1)],
             ("#a82f44","#c94d48","#662a3a")[j%3])
    for q in (x+.06,x+w-.06):
        for z in range(12,33):
            dot(draw,q,y+d+.03,z,("#812f42","#ca5355","#a0384e")[z%3])


def pillar(draw,x,y,w,d):
    box(draw,x,y,w,d,0,46,("#666161","#383638","#2b292e"))
    for q,z in ((x+.11,36),(x+.19,34),(x+.11,31),(x+.31,29),(x+.18,22)):
        line(draw,[(q,y+d+.01,z),(q+.11,y+d+.01,z+1)],"#77736d")


def sofa(draw,x,y,w,d):
    pal=("#928889","#70656b","#544d57")
    box(draw,x,y,w,d,0,3,DARK)
    box(draw,x+.02,y+.06,w-.04,d-.06,3,5,pal)
    box(draw,x+.02,y,w-.04,.24,7,6,("#756072","#584859","#4d4051"))
    for f in (.23,.49,.73):
        line(draw,[(x+w*f,y+.24,8),(x+w*f,y+d,8)],"#655062")
    line(draw,[(x+.03,y+d*.62,8),(x+w-.03,y+d*.62,8)],"#6d5365")
    box(draw,x+w-.8,y+.43,.53,.45,8,2,("#d3a395","#a86b6a","#925566"))
    for f in (.18,.34):
        line(draw,[(x+w-.8+f,y+.46,10),(x+w-.8+f,y+.83,10)],"#eec5a6")
    box(draw,x+w-1.42,y+d-.65,.58,.67,8,1,("#424f73","#333b60","#2e2f4d"))
    for f in (.15,.38):
        line(draw,[(x+w-1.42+f,y+d-.6,9),(x+w-1.42+f,y+d,9)],"#657193")


def meeting(draw,x,y,w,d):
    table(draw,x,y,w,d,13)
    # Notebook and pen at the near-left place, phone and drink opposite.
    box(draw,x+.16,y+.83,.44,.60,15,1,("#65a089","#447b70","#386758"))
    line(draw,[(x+.27,y+.92,16),(x+.27,y+1.35,16)],"#bad5aa")
    line(draw,[(x+.65,y+.96,15),(x+.65,y+1.40,15)],"#704552")
    box(draw,x+w-.49,y+.73,.29,.45,15,1,DARK)
    line(draw,[(x+w-.40,y+.81,16),(x+w-.40,y+1.08,16)],"#6b7695")
    box(draw,x+w-.36,y+1.28,.21,.23,15,5,("#a8cfce","#689ba8","#467788"))
    dot(draw,x+w-.24,y+1.39,21,"#dde4d6")

    # The middle seats each have a laptop plus one small accessory.
    box(draw,x+.15,y+3.31,.27,.25,15,3,("#eee3c5","#c9bdab","#b0a196"))
    box(draw,x+.25,y+3.35,.105,.13,18,1,("#a1755d","#88604a","#694e45"))
    box(draw,x+w-.40,y+3.33,.19,.28,15,1,DARK)
    dot(draw,x+w-.31,y+3.44,16,"#9ea2a0")
    # Papers and a pencil near the end.
    box(draw,x+.15,y+d-1.42,.51,.69,15,1,("#e7dcc7","#a9a197","#89817d"))
    line(draw,[(x+.26,y+d-1.24,16),(x+.52,y+d-1.24,16)],"#ae9c91")
    line(draw,[(x+.73,y+d-1.16,15),(x+.73,y+d-.79,15)],"#977547")
    box(draw,x+w-.38,y+d-1.06,.20,.24,15,4,("#a788aa","#795b85","#4f516a"))
    line(draw,[(6.12,7.05,16),(6.91,7.05,16),(6.91,7.05,0)],"#51484d")
    box(draw,5.77,6.82,.25,.72,15,2,("#f4e3c9","#b1a39f","#85767b"))
    for offset in (.13,.35,.57):
        dot(draw,5.89,6.82+offset,17,"#655961")
    dot(draw,5.88,7.48,17,"#e87965")


def vape(draw,x,y,w,d):
    box(draw,x,y,w,d,15,2,("#6c456c","#43334e","#292638"),None)
    line(draw,[(x+.06,y+.07,17),(x+.06,y+.21,17)],"#94c9cc")
    line(draw,[(x+.06,y+d-.10,17),(x+.06,y+d+.03,17)],"#302736")


def dab_pen(draw,x,y,w,d):
    line(draw,[(x,y,14),(x+w,y+d,14)],"#393447",2)
    dot(draw,x+w*.52,y+d*.52,14,"#d1a26d")


def table_laptop(draw,x,y,w,d,screen_x):
    base=15
    box(draw,x,y,w,d,base,1,("#9b9da7","#676a7b","#4b5064"))
    for offset in (.16,.29):
        line(draw,[(x+.16,y+offset,16),(x+w-.15,y+offset,16)],"#626979")
    side_panel(draw,screen_x,y,d,16,22,"#353c51",EDGE)
    side_panel(draw,screen_x,y+.07,d-.14,17,21,"#6b909c")
    line(draw,[(screen_x,y+.15,19),(screen_x,y+d-.14,19)],"#8bb1b4")


def fridge(draw,x,y,w,d,open_door=False):
    box(draw,x,y,w,d,0,21,("#d2d3ca","#a1a39d","#737989"))
    line(draw,[(x+.03,y+d,14),(x+w-.02,y+d,14)],"#626470")
    for z in (8,16):
        line(draw,[(x+w-.17,y+d,z),(x+w-.17,y+d,z+3)],"#e9dfc5")
    for f,z,col in ((.25,18,"#c66a63"),(.49,18,"#587c95"),(.28,11,"#efb861"),(.68,10,"#d88155")):
        dot(draw,x+w*f,y+d+.02,z,col)
    if open_door:
        panel(draw,[(x+w,y+d+.01,2),(x+w,y+d-.31,2),
                    (x+w,y+d-.31,20),(x+w,y+d+.01,20)],"#fff0c0")
        line(draw,[(x+w+.03,y+d-.29,3),(x+w+.03,y+d-.29,19)],"#f9c982",2)


def microwave(draw,x,y,w,d):
    box(draw,x,y,w,d,15,7,("#928e87","#777378","#535762"))
    side_panel(draw,x-.012,y+.05,d-.10,16,21,"#2b2e3b","#424453")
    front_panel(draw,x+.07,y+d+.01,w-.14,16,21,"#242b39","#555d68")
    front_panel(draw,x+w-.24,y+d+.02,.14,17,20,"#7e9193")
    dot(draw,x+w-.17,y+d+.03,20,"#b5cd83")


def kettle(draw,x,y):
    box(draw,x,y,.30,.39,15,2,DARK)
    box(draw,x+.025,y+.06,.25,.29,17,5,("#a0a4a0","#767980","#4d5364"))
    line(draw,[(x+.28,y+.06,18),(x+.44,y+.06,20),(x+.35,y+.06,22)],"#444452")
    line(draw,[(x+.03,y+.29,20),(x-.14,y+.32,22)],"#b6b5a8")


def kitchen(draw,x,y,w,d):
    cabinet(draw,x,y,w,d,0,13,("#aaa7a0","#8e878c","#645e6d"))
    box(draw,x-.02,y,w+.05,d,13,2,WOOD)
    kettle(draw,x+w-.79,y+.44)
    for i,col in enumerate(("#c78fa0","#8caa76","#d79558")):
        box(draw,x+1.28+i*.38,y+.51,.22,.27,15,3,(col,col,"#795362"))


def printer(draw,x,y,w,d):
    box(draw,x,y,w,d,0,5,("#444653","#2f303b","#262833"))
    box(draw,x+.07,y+.06,w-.14,d-.12,5,2,("#626574","#4f5261","#343744"))
    front_panel(draw,x+.12,y+d+.01,w-.24,2,4,"#151a26")
    box(draw,x+.22,y+d-.19,w-.43,.25,3,1,("#d9cdb7","#9c9b9b","#737687"))
    dot(draw,x+w-.11,y+.21,7,"#79b692")


def television(draw,x,y,w,d,on=False):
    cabinet(draw,x,y,w,d,0,13)
    for q in (.27,.72):
        line(draw,[(x-.01,y+d*q,7),(x-.01,y+d*q+.13,7)],"#e1ba91")
    box(draw,x+.18,y+.30,.53,d-.69,13,2,DARK)
    side_panel(draw,x+.61,y+.08,d-.28,15,32,"#202126","#18191f")
    side_panel(draw,x+.58,y+.18,d-.48,17,30,"#647ba0" if on else "#313239")
    if not on:
        line(draw,[(x+.63,y+.25,27),(x+.63,y+d-.41,21)],"#40434a")
    if on:
        for i,col in enumerate(("#8994ca","#81b89e","#e8ba79","#d9808c")):
            line(draw,[(x+.65,y+.32+i*.26,18),(x+.65,y+.32+i*.26,27)],col,2)
    dot(draw,x+.65,y+d-.27,16,"#7ab99a" if on else "#ad6158")
    box(draw,x+.26,y+d-.26,.32,.18,13,2,("#d3cbc3","#a89f98","#979291"))
    for q in range(7):
        dot(draw,x+.82,y+.14+q*.27,14,("#f5d992","#978268")[q%2])


def coat_pile(draw,x,y,w,d):
    px,py=project(x+w*.5,y+d*.5)
    draw.ellipse((px-11,py-2,px+12,py+4),fill="#8d807a")
    layers=(
        (0,"#303751","#546282","#7182a2"),
        (-3,"#573544","#875162","#b4797f"),
        (-6,"#284747","#3f6860","#729586"),
    )
    for dy,edge,cloth,seam in layers:
        draw.polygon([(px-11,py+dy),(px-6,py+dy-5),(px+3,py+dy-5),
                      (px+10,py+dy-2),(px+12,py+dy+1),(px+4,py+dy+3),
                      (px-5,py+dy+2)],fill=cloth,outline=edge)
        draw.line((px-7,py+dy,px-2,py+dy-2,px+6,py+dy+1),fill=seam)
    draw.line((px-4,py-8,px-1,py-9,px+3,py-7),fill="#263c42")


def partybox(draw,x,y,w,d):
    height=11
    box(draw,x,y,w,d,0,height,("#454653","#242630","#171c25"))
    px,py=project(x,y+d*.53,6)
    for dy,col in ((-3,"#85b9eb"),(2,"#bc84ce")):
        draw.ellipse((px-2,py+dy-2,px+2,py+dy+2),"#171c25",col)
    draw.point((px+3,py),fill="#d56249")
    line(draw,[(x+.17,y+.20,height),(x+.17,y+d-.20,height)],"#777985")


def bags(draw,x,y,w,d):
    px,py=project(x+w*.5,y+d*.5)
    draw.polygon([(px-8,py-1),(px-7,py-8),(px-4,py-14),(px+3,py-14),
                  (px+7,py-8),(px+7,py-1),(px+3,py+2),(px-4,py+2)],
                 "#25252d","#191a21")
    draw.line((px-6,py-3,px-5,py-9,px-3,py-12),"#4c4853")
    draw.line((px+3,py-11,px+5,py-7,px+4,py-5),"#3b3a43")
    for i,col in enumerate(("#a4c665","#ad6cac","#6999b7","#d29a73")):
        u=px-4+i*3
        top=py-16+(i%2)*2
        draw.rectangle((u,top,u+2,top+4),col)
        draw.line((u,top,u+2,top),"#d0cdc1")
    draw.line((px-5,py-10,px+5,py-10),"#25252d",2)


def stickers(draw,x,y,w,d):
    box(draw,x,y,w,d,0,34,WOOD)
    X=x-.02
    side_panel(draw,X,y+.09,d-.18,1,33,"#c6a37a","#96785e")
    side_panel(draw,X,y+.18,.79,24,32,"#342832")
    for z,col in ((30,"#e1c276"),(27,"#d47950"),(25,"#b8a78d")):
        line(draw,[(X,y+.23,z),(X,y+.86,z)],col)
    side_panel(draw,X,y+1.52,.62,27,32,"#9d4342","#edbb86")
    line(draw,[(X,y+1.58,28),(X,y+2.03,28)],"#f4cba3")
    side_panel(draw,X,y+1.56,.60,13,19,"#a7453c","#edb174")
    side_panel(draw,X,y+.27,.56,3,7,"#dce0d4")
    rng=random.Random(44)
    colors=("#e3bd67","#88b1aa","#c46456","#e2d5b9","#6189a3","#484145")
    for j in range(31):
        q,z=rng.uniform(.16,d-.23),rng.randint(8,23)
        if q>1.5 and 12<z<20:
            continue
        px,py=project(X,y+q,z)
        col=rng.choice(colors)
        if j%3==0:
            draw.ellipse((px-1,py-1,px+1,py+1),col)
        else:
            draw.line((px,py,px+1,py+(j%2)),col)
    box(draw,x+.23,y+.15,w-.36,.72,34,3,("#62769d","#435779","#35435f"))
    line(draw,[(x+w-.13,y+.20,35),(x+w-.13,y+.81,35)],"#c3cdd5")


def shelf(draw,x,y,w,d):
    box(draw,x,y,w,d,0,11,WOOD)
    for z in (5,8):
        dot(draw,x-.02,y+d*.49,z,"#e0c599")
        dot(draw,x-.02,y+d*.61,z,"#e0c599")
    for v in (y,y+d-.12):
        box(draw,x,v,w,.11,11,24,WOOD)
    for z in (12,19,26,34):
        box(draw,x,y,w,d,z,1,WOOD)
        if z==34:
            continue
        for j,pal in enumerate((("#bdc6b7","#9bada0","#6a887d"),
                              ("#a9adae","#848a92","#5f6b72"),
                              ("#e4d7b5","#b7aba2","#888079"),
                              ("#c2755d","#a15d4c","#774b48"))):
            q=y+.16+j*(d-.29)/4
            box(draw,x+.08,q,.41,.38,z+1,(2,5,3,4)[j],pal)
            if j in (0,2):
                line(draw,[(x+.06,q,z+2),(x+.06,q+.38,z+2)],"#dfdaca")
            if j in (1,3):
                dot(draw,x+.06,q+.17,z+6 if j==1 else z+5,"#ac5449")
    box(draw,x+.18,y+.30,.62,.65,35,7,("#a34944","#823d42","#5f3139"))
    front_panel(draw,x+.31,y+.96,.35,37,40,"#3d323b")
    box(draw,x+.32,y+d-.64,.51,.51,35,9,("#ca5c53","#aa3e42","#773641"))
    for i in range(28):
        q=y+d*i/27
        dot(draw,x-.02,q,34-round(5*math.sin(math.pi*i/27)),
            ("#eac382","#765d55","#674b45")[i%3])
    for z in range(11,35,3):
        dot(draw,x-.02,y+d-.03,z,"#eac382")


def cork(draw,x,y,w,d):
    side_panel(draw,x,y,d,20,37,"#ae825a","#cb9b68")
    for j,(q,z) in enumerate(((.22,29),(.71,31),(1.13,27),(1.43,32),(.54,24),(.89,23))):
        p=project(x+.02,y+q,z)
        draw.rectangle((p[0]-1,p[1]-2,p[0]+2,p[1]+2),("#e8d9bf","#678581","#536b7d")[j%3])
        draw.point((p[0],p[1]-2),"#795567")
        draw.point((p[0]+1,p[1]+1),"#d0b38f")
    for i in range(29):
        q=y+d*i/28
        z=37-round(2*abs(math.sin(i*math.pi/11)))
        dot(draw,x+.03,q,z,("#ae7736","#efc766","#d8ab4c")[i%3])


def room_objects():
    add("games",(.08,3.62,.92,3.30),games,6)
    add("board",(.14,8.04,.80,2.56),board,5)
    add("cardboard",(.22,10.88,.75,.93),cardboard)
    add("tree_table",(.06,13.63,1.45,2.28),tree,9)
    add("dab_pen",(1.25,15.06,.15,.25),dab_pen,13,solid=False)
    add("printer",(.12,.15,.69,.66),printer)
    add("desk",(.25,2.03,2.55,1.62),desk,3)
    add("desk_on",(.25,2.03,2.55,1.62),lambda g,*r:desk(g,*r,True),3,False,1)
    add("desk_chair",(1.13,.91,.94,.92),lambda g,*r:chair(g,*r,"back"),7,seat_direction=2)
    add("trophies",(3.22,.19,1.95,.87),trophies)
    add("coat_pile",(3.36,1.12,1.06,.56),coat_pile,solid=False)
    add("pillar",(5.23,.02,.55,.42),pillar)
    add("sofa",(5.8,.1,4.08,2.59),sofa,1)
    add("partybox",(8.96,3.29,.58,.72),partybox,15)
    add("bags",(9.16,4.85,.70,.85),bags,10)
    add("cork",(9.97,4.23,.02,1.96),cork,8,solid=False)
    add("tv",(8.81,6.21,1.08,2.18),television,2)
    add("tv_on",(8.81,6.21,1.08,2.18),lambda g,*r:television(g,*r,True),2,False,1)
    add("stickers",(8.92,8.42,.97,2.42),stickers)
    add("shelf",(8.77,11.02,1.12,2.36),shelf)
    add("meeting",(4.94,5.25,1.98,5.70),meeting)
    add("vape",(5.08,6.04,.16,.34),vape,14,solid=False)
    add("laptop_near",(4.99,7.88,.59,.56),lambda g,x,y,w,d:table_laptop(g,x,y,w,d,x+w-.07),12,solid=False,seat_direction=0)
    add("laptop_far",(6.28,7.83,.59,.56),lambda g,x,y,w,d:table_laptop(g,x,y,w,d,x+.04),12,solid=False,seat_direction=1)
    for i,y in enumerate((5.72,7.50,9.42)):
        for side,x in (("left",4.04),("right",7.06)):
            add(f"chair_{side}_{i}",(x,y,.75,1.03),
                lambda g,*r,s=side,c=i==0 and side=="left":chair(g,*r,s,c),
                7,seat_direction=1 if side=="left" else 3)
    add("chair_back",(5.50,4.19,.88,.86),lambda g,*r:chair(g,*r,"back"),7,seat_direction=2)
    add("chair_front",(5.50,11.12,.88,.90),lambda g,*r:chair(g,*r,"front"),7,seat_direction=0)
    add("fridge",(5.02,14.74,1.17,1.17),fridge,4)
    add("fridge_on",(5.02,14.74,1.17,1.17),lambda g,*r:fridge(g,*r,True),4,False,1)
    add("kitchen",(6.27,14.69,3.63,1.21),kitchen)
    add("microwave",(6.49,14.69,.99,.78),microwave,11,solid=False)
    add("door",(1.72,15.91,1.66,.08),lambda g,x,y,w,d:line(g,[(x,y,0),(x+w,y,0)],"#f2bd82",2),solid=False)


def avatar(direction, frame, seated=False):
    im=Image.new("RGBA",(14,23))
    g=ImageDraw.Draw(im)
    side, back = direction in (1,3), direction==0
    if not seated:
        g.ellipse((2,19,12,22),fill="#725666")
        step = (0,1,0,-1)[frame]
        for x,j in ((4,step),(8,-step)):
            g.rectangle((x,15,x+2,19+j),"#343e62")
            g.rectangle((x,19+j,x+2,20+j),"#232838")
            g.point((x+1,20+j),"#ba9b89")
    bob=frame%2
    g.polygon([(3,9-bob),(10,9-bob),(12,13-bob),(10,16-bob),(3,16-bob),(1,13-bob)],
              "#388475","#233e4a")
    g.line([(4,10-bob),(3,14-bob)],"#6bb198")
    g.rectangle((5,11-bob,8,15-bob), "#33566a" if back else "#54a78e")
    g.point((9,12-bob),"#f3c679")
    g.line((3,9-bob,5,10-bob,8,10-bob,10,9-bob),"#d38b57")
    g.line((6,11-bob,6,15-bob),"#d1ac7f")
    g.rectangle((4,3-bob,9,9-bob),"#cd8d71", "#523b44")
    g.polygon([(3,4-bob),(4,1-bob),(8,1-bob),(10,3-bob),(10,5-bob),
               (3,5-bob)],"#593b43")
    g.line([(5,2-bob),(8,2-bob)],"#986152")
    g.line((3,4-bob,10,4-bob),"#c58b60")
    if back:
        g.rectangle((4,5-bob,9,7-bob),"#65444c")
    else:
        g.point((8 if side else 5,6-bob),"#372d3b")
        if not side:
            g.point((8,6-bob),"#372d3b")
    if seated and not back:
        g.rectangle((5,15,12 if side else 10,16),"#384367")
        g.point((12 if side else 10,17),"#292b40")
    return im.transpose(Image.Transpose.FLIP_LEFT_RIGHT) if direction==3 else im


def rgb565(pixel):
    r,g,b = pixel[:3]
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def write_array(out, values):
    for offset in range(0,len(values),16):
        out.write("    "+",".join(f"0x{v:04x}" for v in values[offset:offset+16])+",\n")


def build_closeups():
    with (ROOT/"source"/"closeup_data.c").open("w",encoding="ascii") as out:
        out.write('#include "scene.h"\n\nconst uint16_t closeup_pixels[VIEW_COUNT-1][WIDTH*HEIGHT] = {\n')
        for im in make_closeups(W,H):
            out.write("    {\n")
            write_array(out,[rgb565(p) for p in im.getdata()])
            out.write("    },\n")
        out.write("};\n\nconst unsigned char microwave_sound[] = {\n")
        rate=16000
        samples=[]
        for i in range(rate):
            t=i/rate
            amplitude=0
            for start in (0,.23,.46):
                dt=t-start
                if 0<=dt<.46:
                    amplitude+=min(dt*245,1)*math.exp(-dt*12)*(
                        math.sin(2*math.pi*1238*dt)*.56+math.sin(2*math.pi*1920*dt)*.22)
            samples.append(int(14500*amplitude))
        for i in range(2):
            audio=io.BytesIO()
            if i:
                out.write("\nconst unsigned char microwave_pop[] = {\n")
                rng=random.Random(301)
                samples=[]
                for j in range(rate//2):
                    t=j/rate
                    burst=rng.uniform(-.6,.6)+.4*math.sin(2*math.pi*(120*t-74*t*t))
                    samples.append(int(14500*burst*min(t*350,1)*math.exp(-t*10)))
            with wave.open(audio,"wb") as w:
                w.setparams((1,2,rate,0,"NONE","not compressed"))
                w.writeframes(struct.pack(f"<{len(samples)}h",*samples))
            write_array(out,list(audio.getvalue()))
            out.write("};\n")


def title_card():
    im = Image.new("RGBA",(130,35))
    draw = ImageDraw.Draw(im)
    draw.rounded_rectangle((1,2,129,34),radius=8,fill="#0b121f")
    draw.rounded_rectangle((0,0,127,32),radius=8,fill="#ebf2f5",outline="#b9c9d2")
    draw.arc((1,1,126,31),180,360,fill="#ffffff")
    font = ImageFont.load_default(size=24)
    draw.text((64,16),"WiiRS MiNI",font=font,anchor="mm",fill="#526876")
    draw.rounded_rectangle((47,29,81,31),radius=1,fill="#78c9ea")
    return im


def bootstrap():
    sprite_dir=ROOT/"assets"/"sprites"
    sprite_dir.mkdir(parents=True,exist_ok=True)
    room=base_room()
    room_objects()
    room.save(ROOT/"assets"/"room.png")
    with (ROOT/"source"/"art_data.c").open("w",encoding="ascii") as f:
        f.write('#include "scene.h"\n\nconst uint16_t room_pixels[] = {\n')
        write_array(f,[rgb565(p) for p in room.getdata()])
        f.write("};\n\nconst uint16_t title_pixels[TITLE_WIDTH*TITLE_HEIGHT] = {\n")
        write_array(f,[max(1,rgb565(p)) if p[3] else 0 for p in title_card().getdata()])
        f.write("};\n\nstatic const uint16_t sprite_pixels[] = {\n")
        offset=0
        rows=[]
        for name,rect,(sx,sy),img,action,solid,variant,contact,direction in objects:
            img.save(sprite_dir/f"{name}.png")
            values=[max(1,rgb565(p)) if p[3] else 0 for p in img.getdata()]
            write_array(f,values)
            fields=[name,rect,(sx,sy),img.size,action,solid,variant,contact,direction,offset]
            rows.append(fields)
            offset+=len(values)
        f.write("};\n\nconst Prop props[] = {\n")
        for name,(x,y,w,d),(sx,sy),(sw,sh),action,solid,variant,(tx,ty),direction,offset in rows:
            floats=", ".join(f"{n:.3f}f" for n in (x,y,w,d,tx,ty))
            f.write(f"    {{ {floats}, {sx}, {sy}, {sw}, {sh}, {action}, "
                    f"{int(solid)}, {variant}, {direction}, sprite_pixels + {offset} }}, /* {name} */\n")
        f.write("};\nconst int prop_count = sizeof(props) / sizeof(props[0]);\n\n")
        for prop,symbol in (("meeting","table_index"),("microwave","microwave_index"),("dab_pen","dab_index")):
            f.write(f"const int {symbol} = {next(i for i,row in enumerate(rows) if row[0]==prop)};\n")
        f.write("const uint16_t avatar_pixels[4][4][14*23] = {\n")
        for direction in range(4):
            f.write("  {\n")
            for phase in range(4):
                im=avatar(direction,phase)
                im.save(sprite_dir/f"avatar_{direction}_{phase}.png")
                f.write("  {\n")
                write_array(f,[max(1,rgb565(p)) if p[3] else 0 for p in im.getdata()])
                f.write("  },\n")
            f.write("  },\n")
        f.write("};\nconst uint16_t seated_pixels[4][14*23] = {\n")
        for direction in range(4):
            im=avatar(direction,0,seated=True)
            im.save(sprite_dir/f"seated_{direction}.png")
            f.write("  {\n")
            write_array(f,[max(1,rgb565(p)) if p[3] else 0 for p in im.getdata()])
            f.write("  },\n")
        f.write("};\n")
    icon=Image.new("RGB",(128,48),"#202338")
    g=ImageDraw.Draw(icon)
    g.rectangle((2,2,125,45),outline="#b08d70")
    g.polygon([(12,26),(31,16),(49,25),(30,35)],"#c88b67")
    g.polygon([(12,26),(31,16),(31,7),(12,17)],"#deae92")
    g.polygon([(31,16),(49,25),(49,16),(31,7)],"#a88187")
    g.text((57,10),"WiiRS MiNI",fill="#ffda98",font=ImageFont.load_default())
    g.text((57,25),"SIMULATOR",fill="#d8c8bc",font=ImageFont.load_default())
    icon.save(ROOT/"apps"/"wrs-mini-simulator"/"icon.png")
    build_closeups()


if __name__=="__main__":
    bootstrap()
