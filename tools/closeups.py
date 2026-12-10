"""Pixel backgrounds for inspection screens. Dynamic labels and items are drawn in C."""
import math
import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


def background(width, height, ink):
    im = Image.new("RGB",(width,height),"#1b2030")
    d = ImageDraw.Draw(im)
    for y in range(31,height-24,4):
        for x in range(12+y%7,width-12,7):
            d.point((x,y),fill=ink)
    return im,d


def fridge(d):
    d.rounded_rectangle((47,42,401,213),radius=8,fill="#363e53",outline="#798596",width=2)
    d.rounded_rectangle((59,48,389,205),radius=5,fill="#9db1c1",outline="#d7e7e6",width=3)
    d.rectangle((69,57,379,189),fill="#607f99")
    d.polygon([(69,57),(379,57),(359,77),(88,77)],"#adc7cf")
    d.polygon([(69,57),(88,77),(88,154),(69,189)],"#829fb6")
    d.polygon([(379,57),(359,77),(359,154),(379,189)],"#a2b9c9")
    d.rectangle((83,152,365,182),fill="#98b8ca",outline="#d3e4e6",width=2)
    d.rectangle((106,63,342,68),fill="#eaf3dd")
    d.line((193,197,253,197),fill="#506a86",width=3)
    for y in range(78,141,7):
        d.line((99,y,348,y),fill="#7895aa")
    for x in range(176,272,5):
        d.line((x,80,x,84),fill="#425f75")
    for x in (93,183,273):
        d.ellipse((x+14,136,x+67,144),fill="#506f87")
    d.rectangle((75,143,373,148),fill="#bddbe1",outline="#69899e")
    d.line((77,144,371,144),fill="#edf7ee")
    d.rounded_rectangle((101,176,348,187),radius=3,fill="#85a6bb",outline="#cee0e2")
    d.line((196,179,252,179),fill="#5d7b91",width=2)
    for x in (52,393):
        for y in (70,180):
            d.rectangle((x,y,x+4,y+11),fill="#677887")


def tv(im,d):
    d.rounded_rectangle((49,42,399,216),radius=19,fill="#434352",outline="#6a6b80",width=3)
    d.rounded_rectangle((60,51,388,203),radius=13,fill="#222838",outline="#151822",width=4)
    d.rounded_rectangle((70,58,378,196),radius=11,fill="#263b47",outline="#506570",width=2)
    for y in range(64,193,3):
        d.line((76,y,372,y),fill="#2c424a")
    d.ellipse((371,207,375,211),fill="#84c77e")
    d.rectangle((189,215,258,221),fill="#313644")
    for x in range(90,156,3):
        d.point((x,208),fill="#242835")
    d.line((73,55,367,55),fill="#89909b")
    d.polygon([(76,67),(159,60),(117,88),(76,100)],fill="#354b57")
    logo_path=Path(__file__).resolve().parents[1]/"assets"/"wrs-logo.png"
    with Image.open(logo_path) as source:
        logo=source.convert("RGBA")
        logo=logo.crop(logo.getbbox())
        logo.thumbnail((118,39),Image.Resampling.NEAREST)
        logo=logo.resize((logo.width*2,logo.height*2),Image.Resampling.NEAREST)
        im.paste(logo,(224-logo.width//2,129-logo.height//2),logo)


def oven(d):
    d.rounded_rectangle((48,57,400,202),radius=8,fill="#a9a5a3",outline="#5e596a",width=3)
    d.rectangle((60,67,386,189),fill="#747682",outline="#ced0c5",width=3)
    d.rectangle((327,73,383,183),fill="#383c4b")
    d.rectangle((332,81,378,102),fill="#222e37",outline="#555e64",width=2)
    for y in (114,125,136,147):
        for x in (336,349,362):
            d.rectangle((x,y,x+8,y+5),fill="#93919a")
    d.rounded_rectangle((340,161,374,173),radius=3,fill="#679a88")
    d.rectangle((79,201,97,208),fill="#303541")
    d.rectangle((350,201,368,208),fill="#303541")
    for x in range(68,313,6):
        d.line((x,61,x+2,61),fill="#666671")
    for row in range(4):
        for col in range(3):
            x,y=337+13*col,113+11*row
            d.text((x,y),str((row*3+col+1)%10),font=ImageFont.load_default(size=7),fill="#323944")


def garland(d,x0,x1,y,wave):
    for x in range(x0,x1):
        z=y+round(wave*math.sin(math.pi*(x-x0)/(x1-x0))**2)
        d.line((x,z-2,x,z+2),fill=("#b57f39","#e9bc62","#f6d982","#a56a31")[x%4])


def whiteboard(d):
    d.line((86,53,72,218),fill="#ba865d",width=8)
    d.line((359,53,375,218),fill="#ba865d",width=8)
    d.rectangle((56,50,391,197),fill="#eee6d4",outline="#a99883",width=4)
    garland(d,57,390,54,10)
    for x in (59,389):
        for y in range(56,180):
            d.line((x-2,y,x+2,y),fill=("#d5a74e","#f9d782","#bc8340")[y%3])
    d.text((83,77),"WiiRS MiNI",font=ImageFont.load_default(size=20),fill="#50605c")
    note = ImageFont.load_default(size=13)
    for j,s in enumerate(("Dyzury i sprawy biezace","Czwartek: spotkanie WRS","Po spotkaniu: ogarnac stol")):
        d.text((85,112+j*18),s,font=note,fill="#5d6871")
    d.line((283,169,283,107,283,169,366,169),fill="#7a807c",width=2)
    d.line((285,163,304,154,322,131,344,123,365,116),fill="#997860",width=2)
    d.rectangle((70,194,380,199),fill="#ba906b")
    for i,c in enumerate(("#a65857","#5b7d92","#524555")):
        d.rectangle((102+i*23,192,117+i*23,196),fill=c)
    d.text((288,78),"f(x) = x²",font=note,fill="#576a70")
    d.rounded_rectangle((68,109,78,127),radius=2,fill="#d8ae44",outline="#936e39")
    for x in (61,385):
        for y in (56,190):
            d.point((x,y),fill="#747276")


def corkboard(d):
    d.rectangle((46,45,401,208),fill="#a76b43",outline="#e0b17a",width=6)
    rng=random.Random(21)
    for _ in range(1800):
        d.point((rng.randrange(53,395),rng.randrange(53,201)),fill=rng.choice(("#b77c50","#916245","#bb8458")))
    for x,y,w,h,col in ((72,83,91,82,"#e3d8b8"),(172,65,84,66,"#b2c2b9"),
                         (279,84,98,83,"#e8caad"),(173,143,89,44,"#c3a9a8")):
        d.rectangle((x+3,y+4,x+w+3,y+h+4),fill="#81543d")
        d.rectangle((x,y,x+w,y+h),fill=col)
        d.ellipse((x+w//2-2,y+3,x+w//2+2,y+7),fill="#a84c52")
        if h>60:
            d.rectangle((x+8,y+14,x+w-8,y+43),fill="#576a79")
            for dx in range(15,w-20,13):
                d.ellipse((x+dx,y+21,x+dx+5,y+26),fill="#d8ac8e")
                d.rectangle((x+dx-1,y+27,x+dx+6,y+38),fill="#899f95")
        for i in range(2):
            d.line((x+9,y+h-16+i*5,x+w-13-i*7,y+h-16+i*5),fill="#817970")
    garland(d,50,398,50,13)
    for x,y,s in ((78,142,"OTRZESINY"),(284,146,"MiNI"),(178,150,"DYZURY")):
        d.text((x,y),s,font=ImageFont.load_default(size=9),fill="#454953")
    for x in range(62,391,29):
        y=52+round(13*math.sin(math.pi*(x-50)/348)**2)
        d.ellipse((x-2,y-2,x+2,y+2),fill="#ffe6aa")


def tree(d):
    rng=random.Random(110)
    for r in range(94,30,-8):
        c=round(45+(94-r)*.42)
        d.ellipse((224-r*1.6,130-r,224+r*1.6,130+r),fill=(c,c-5,54))
    d.rectangle((105,200,343,213),fill="#987258",outline="#513f48",width=3)
    d.polygon([(196,187),(251,187),(246,203),(202,203)],"#a46850","#613d43")
    for y,w in ((180,79),(152,66),(125,52),(99,36),(77,24)):
        d.polygon([(224-w,y),(224,y-57),(224+w,y),(224,y+7)],
                  fill="#2c6956",outline="#183f42",width=2)
        for _ in range(70):
            tx=rng.randrange(224-w+2,224+w-2)
            ty=rng.randrange(y-42,y)
            if abs(tx-224)<w*(ty-y+57)/57:
                d.line((tx,ty,tx+3,ty+1),fill=rng.choice(("#366e58","#538368","#48775e")))
    d.polygon([(224,40),(227,49),(236,50),(229,56),(231,65),(224,60),
               (216,65),(219,56),(212,50),(221,49)],"#f5d477","#a46b43")
    for x,y,col in ((173,168,"#e98764"),(272,166,"#e4ad55"),(194,145,"#a9c5e0"),
                    (248,133,"#de7e8a"),(213,101,"#f1ba6d"),(246,175,"#70b5a4")):
        d.ellipse((x-4,y-4,x+4,y+4),fill=col,outline="#294a47")
        d.point((x-1,y-2),fill="#f3dcc3")
    for left,right,y in ((200,245,88),(187,259,120),(171,275,154)):
        points=[(x,y+round(6*math.sin(math.pi*(x-left)/(right-left)))) for x in range(left,right)]
        d.line(points,fill="#354438")
        for x,py in points[4::12]:
            d.ellipse((x-2,py-2,x+2,py+2),fill="#bb965a")
            d.point((x,py),fill="#fff2b0")


def cans(d):
    font=ImageFont.load_default(size=10)
    d.polygon([(134,197),(130,153),(150,111),(174,89),(267,88),
               (303,111),(319,157),(312,203),(279,218),(158,217)],
              fill="#232632",outline="#121622",width=4)
    d.line((142,190,149,147,160,119,178,109),fill="#4b4d60",width=3)
    d.line((295,121,306,151,298,198),fill="#3e4052",width=3)
    for x,y in ((169,115),(215,93),(281,126)):
        d.rounded_rectangle((x,y,x+17,y+57),radius=4,fill="#7dabc1",outline="#283548",width=2)
        d.rectangle((x+5,y-7,x+12,y+1),fill="#93aabb")
        d.rectangle((x+2,y+24,x+15,y+35),fill="#afd3d1")
    for x,y,col,name in ((184,139,"#53915a","PERLA"),(224,150,"#bb785b","ROMPER"),
                         (245,104,"#5476af","REDBULL"),(201,119,"#6b8d51","MONSTER"),
                         (258,163,"#9f6b9f","MONSTER"),(151,158,"#617aac","RED BULL")):
        d.rounded_rectangle((x,y,x+32,y+40),radius=5,fill=col,outline="#313744",width=2)
        d.ellipse((x+2,y,x+30,y+7),fill="#adb7b8",outline="#4d5966")
        d.text((x+2,y+16),name,font=font,fill="#f3e5b7")
        d.ellipse((x+12,y+2,x+18,y+5),outline="#596270")
        d.line((x+4,y+9,x+4,y+14),fill="#d6d3bc")
    d.line((146,194,163,208,198,211,219,207,244,215,290,206,309,192),fill="#434354",width=3)


def games(d):
    d.rounded_rectangle((42,45,406,215),radius=6,fill="#736250",outline="#b19a79",width=2)
    d.rectangle((55,56,393,205),fill="#2c303e")
    d.rectangle((274,58,390,204),fill="#484050")
    for j,col in enumerate(("#95675e","#bf8a60","#718471","#617f9b","#bd9860")):
        x=286+j%2*13
        y=177-j*20
        d.polygon([(x,y),(x+18,y-8),(x+80,y-8),(x+64,y)],fill="#d0af81")
        d.rectangle((x,y,x+64,y+12),fill=col,outline="#242838")
        d.line((x+7,y+6,x+49,y+6),fill="#e2c9a1")
        d.text((x+5,y+1),("CATAN","DIXIT","TAJNIACY","CARCASSONNE","DOBBLE")[j],
               font=ImageFont.load_default(size=9),fill="#fff1d2",stroke_width=1,stroke_fill=col)
    d.line((276,61,276,202),fill="#a9b5b2",width=2)
    d.rectangle((381,118,386,138),outline="#bbbfba",width=2)


def speaker(d):
    d.rounded_rectangle((45,46,164,215),radius=15,fill="#1b212b",outline="#92919d",width=2)
    d.rounded_rectangle((55,58,154,201),radius=11,fill="#2e3442",outline="#121925",width=2)
    for y in range(63,196,3):
        d.line((61,y,148,y),fill="#353b48")
    for cy,color in ((96,"#86cce9"),(162,"#c79ce1")):
        d.ellipse((77,cy-26,130,cy+26),fill="#181e29",outline="#4e5467",width=4)
        d.ellipse((82,cy-21,125,cy+21),fill="#292f3e",outline=color,width=2)
        d.ellipse((95,cy-8,112,cy+8),fill="#1b212e",outline="#596170")
    d.rectangle((95,126,112,133),fill="#a64d40")
    d.text((103,129),"JBL",anchor="mm",font=ImageFont.load_default(size=7),fill="#fff2db")
    d.rounded_rectangle((184,47,410,213),radius=8,fill="#212838",outline="#666b79",width=2)


def make_closeups(width,height):
    for paint in (fridge,tv,oven,whiteboard,corkboard,tree,cans,games,speaker):
        im,d=background(width,height,"#272d40")
        # A shallow set behind each object, lit from the left.
        cool=paint in (fridge,oven,games)
        wall=("#435461","#394957","#344450") if cool else ("#685c58","#5d5354","#554d50")
        for j,color in enumerate(wall):
            d.rectangle((12+j*10,44+j*2,width-13-j*10,187),fill=color)
        d.rectangle((12,186,width-13,220),fill="#736258" if not cool else "#53616a")
        d.line((12,187,width-13,187),fill="#938274" if not cool else "#7b8990")
        d.ellipse((56,201,393,217),fill="#453f46")
        if paint is tv:
            paint(im,d)
        else:
            paint(d)
        yield im
