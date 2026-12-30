"""Compile original pixel art and instrument sprites for Tandy mode 9.

Only the host build uses trigonometry. DOS gets RLE panel, packed
sprites and a lookup table of needle vectors. No graphics dependencies.
"""
from pathlib import Path
from math import sin, cos, radians, sqrt

W, H = 320, 200
screen = [[0] * W for _ in range(H)]

def put(x, y, c):
    if 0 <= x < W and 0 <= y < H:
        screen[y][x] = c

def rect(x0, y0, x1, y1, c):
    for y in range(max(0, y0), min(H, y1+1)):
        for x in range(max(0, x0), min(W, x1+1)):
            screen[y][x] = c

def line(x, y, x2, y2, c):
    length = max(1, abs(x2-x), abs(y2-y))
    for i in range(length+1):
        put(round(x+(x2-x)*i/length), round(y+(y2-y)*i/length), c)

def ellipse(x, y, rx, ry, c):
    for j in range(-ry, ry+1):
        dx = round(rx*sqrt(1-(j/ry)**2))
        rect(x-dx, y+j, x+dx, y+j, c)

def chamfer(x, y, x2, y2, r, c):
    for j in range(y, y2+1):
        d = max(0, r - min(j-y, y2-j))
        rect(x+d, j, x2-d, j, c)

# Hand set 5x5 dash type, stored one 5-bit column per row value.
glyphs = {
 ' ': [0]*5,   '_':[0,0,0,0,31],
 'A':[14,17,31,17,17], 'B':[30,17,30,17,30], 'C':[15,16,16,16,15],
 'D':[30,17,17,17,30], 'E':[31,16,30,16,31], 'F':[31,16,30,16,16],
 'G':[15,16,23,17,15], 'H':[17,17,31,17,17], 'I':[14,4,4,4,14],
 'J':[7,2,2,18,12], 'K':[17,18,28,18,17], 'L':[16,16,16,16,31],
 'M':[17,27,21,17,17], 'N':[17,25,21,19,17], 'O':[14,17,17,17,14],
 'P':[30,17,30,16,16], 'Q':[14,17,17,19,15], 'R':[30,17,30,18,17],
 'S':[15,16,14,1,30], 'T':[31,4,4,4,4], 'U':[17,17,17,17,14],
 'V':[17,17,17,10,4], 'W':[17,17,21,27,17], 'X':[17,10,4,10,17],
 'Y':[17,10,4,4,4], 'Z':[31,2,4,8,31], '/':[1,2,4,8,16], '+':[0,4,14,4,0],
 '0':[14,17,17,17,14], '1':[4,12,4,4,14], '2':[30,1,14,16,31],
 '3':[30,1,14,1,30], '4':[18,18,31,2,2], '5':[31,16,30,1,30],
 '6':[14,16,30,17,14], '7':[31,1,2,4,4], '8':[14,17,14,17,14],
 '9':[14,17,15,1,14], '-':[0,0,14,0,0], '=':[0,31,0,31,0], '.':[0,0,0,0,4],
}

def text(x, y, s, c, bold=0, italic=False, step=6):
    for a in s:
        for dy, row in enumerate(glyphs[a]):
            for i in range(5):
                if row & (16 >> i):
                    dx = x+i+((4-dy)//2 if italic else 0)
                    rect(dx, y+dy, dx+bold, y+dy, c)
        x += step

def center(x, y, s, c, **kw):
    text(x - 3*len(s) + 1, y, s, c, **kw)

def key(x,y,s):
    chamfer(x-2,y-1,x+6*len(s),y+5,1,3)
    text(x,y,s,15)

def tuning():
    # Three rotary dials alternate with two vertical levers. Their
    # indicator needles and handles are drawn on the Tandy.
    for i in range(5):
        x = i*64
        chamfer(x,0,x+63,57,3,8)
        chamfer(x+1,1,x+62,56,3,0)
        line(x+4,2,x+59,2,1)
        line(x+3,55,x+60,55,1)
        for j in (0,1):
            a = x+6+47*j
            key(a,23,str((2*i+1+j)%10))
            text(a,32,'+' if j else '-',7)
        chamfer(x+9,43,x+54,53,2,8)
        chamfer(x+10,44,x+53,52,1,0)
        x += 32
        if i%2:
            for n in range(9):
                y = 15+3*n
                w = 11 if n%2 else 15
                line(x-w,y,x-6,y,3 if n%2 else 7)
                line(x+5,y,x+w-1,y,3 if n%2 else 7)
            rect(x-4,13,x+3,41,8)
            rect(x-3,14,x+2,40,0)
            line(x-1,15,x-1,39,1)
        else:
            for n in range(13):
                a=radians(n*22.5-135)
                def at(r):
                    return x+round(r*sin(a)),27-round(r*cos(a)/1.2)
                line(*at(16),*at(18 if n%2 else 19), 7 if n%2 else 11)
            ellipse(x,28,14,12,1)
            ellipse(x,27,14,12,8)
            ellipse(x,26,13,11,7)
            ellipse(x,27,12,10,0)
            ellipse(x,27,10,8,8)
            ellipse(x,28,9,7,0)
            for a in range(-68,65):
                d = radians(a)
                put(x+round(12*sin(d)),26-round(11*cos(d)),15)

# Display coordinates account for a 4:3 monitor (non-square pixels).
def polar(angle, radius):
    return (round(160 + radius*sin(radians(angle))),
            round(119 - radius*cos(radians(angle))/1.2))

def tick_marks(redline):
    for n in range(91):
        a = -135 + 3*n
        c = 12 if n >= redline else 14 if n >= redline-7 else 11
        if n % 5 == 0:
            for d in (-.7,0,.7):
                line(*polar(a+d,54 if n%10==0 else 57),*polar(a+d,61),c)
        else:
            line(*polar(a,59),*polar(a,61),4 if c == 12 else 3)
        if n%10==0:
            x,y = polar(a,46)
            text(x-3,y-2,str(n//10),12 if c==12 else 15,1)
    for n in range(271):
        a = -135+n
        c = 4 if n >= redline*3 else 8
        line(*polar(a,63),*polar(a+1,63),c)

def dash():
    rect(0,58,319,199,0)
    for x in (0,230):
        chamfer(x,59,x+89,171,5,8)
        chamfer(x+1,60,x+88,170,5,0)
        line(x+6,70,x+83,70,3)
        line(x+6,155,x+83,155,8)
    key(8,63,'TAB')
    key(240,63,'C')
    text(29,74,'LIVE',7)
    text(59,74,'PEAK',7)
    text(7,83,'HP',11)
    text(7,92,'NM',14)
    line(5,100,86,100,8)
    line(5,135,86,135,8)
    key(8,139,'U')
    chamfer(19,135,54,146,2,8)
    rect(21,136,52,145,0)
    key(7,160,'F')
    key(50,160,'B')
    key(240,74,'I')
    key(240,84,'-')
    key(251,84,'=')
    text(293,84,'PSI',7)
    text(273,84,'/',8)
    line(239,99,310,99,8)
    line(239,129,310,129,8)
    key(240,133,'L')
    key(240,144,'Z')
    key(304,144,'X')
    text(250,144,'-',7)
    text(294,144,'+',7)
    key(240,160,'P')
    for x in (278,290,302):
        line(x,110,x,119,8)
        text(x-2,103,str((x-278)//12*2+1),7)
        text(x-2,122,str((x-278)//12*2+2),7)
    line(278,115,302,115,8)
    # Turned bezel, two reflected highlights and a black face.
    for radius,ink in ((73,0),(71,8),(69,1),(67,0),(65,8),(64,0)):
        ellipse(160,119,radius,round(radius/1.2),ink)
    for a in range(-118,119):
        if 27 < abs(a) < 84:
            line(*polar(a,71),*polar(a+1,71),7)
        if 32 < abs(a) < 114:
            line(*polar(a,68),*polar(a+1,68),3)
    tick_marks(40)
    for r,c in [(8,8),(7,7),(6,8),(4,0),(3,8)]:
        ellipse(160,119,r,round(r/1.2),c)
    line(157,115,162,115,15)
    # Digital repeater below needle, 4 digits.
    chamfer(136,143,183,159,3,8)
    chamfer(137,144,182,158,2,0)
    center(160,162,'RPM',7)
    for x in (144,171): line(x,164,x+5,164,3)
    # Two permanently visible rows of key legends.
    rect(0,174,319,199,0)
    for y,c in ((172,8),(174,3),(175,1)):
        line(0,y,319,y,c)
    for x,k,v in [(5,'W','GAS'),(40,'S','BRAKE'),(87,'Q/E','SHIFT'),
                  (146,'T','STAGE'),(194,'V','CAR')]:
        key(x,179,k)
        text(x+len(k)*6+4,179,v,7)
    text(233,179,'0-60',11)
    text(305,179,'S',7)
    for y,items in [
            (190,[('ENTER','IGN'),('M','MUTE'),('F2','SAVE'),('F3','LOAD'),('F4','STOCK'),('ESC','QUIT')])]:
        gap=(320-sum(6*(len(k)+len(v))+6 for k,v in items))//(len(items)+1)
        x=gap
        for k,v in items:
            w=6*len(k)+3
            chamfer(x,y-1,x+w,y+5,1,3)
            text(x+2,y,k,15)
            text(x+w+4,y,v,7)
            x+=gap+w+3+len(v)*6

def packed(x, y, w, h):
    return bytes(screen[j][i]*16+screen[j][i+1]
                 for j in range(y,y+h) for i in range(x,x+w,2))

def encode(buf):
    # Tokens are literal run lengths or 0x80 | repeats of the next byte.
    result = bytearray()
    at = 0
    while at < len(buf):
        start = at
        while at < len(buf) and at < start+127:
            if buf[at:at+3] == bytes([buf[at]])*3: break
            at += 1
        if at != start:
            result.append(at-start)
            result.extend(buf[start:at])
        else:
            while at < min(start+127,len(buf)) and buf[start] == buf[at]:
                at += 1
            result.extend([128+at-start,buf[start]])
    return result

def table(f, name, data):
    # The two large RLE images are only used at startup and page changes.
    # Leave near heap space for the DOS runtime and garage file handles.
    space = '__far ' if name in ('cockpit', 'vehicle_panel') else ''
    f.write(f'static const unsigned char {space}{name}[] = {{\n')
    for n in range(0,len(data),24):
        f.write(','.join(str(x) for x in data[n:n+24])+',\n')
    f.write('};\n')

def digits(f,name,w,h,thick,ink):
    data=[]
    for n in range(12):
        rect(0,0,w-1,h-1,0)
        if n<10:
            segments = ['abcdef','bc','abdeg','abcdg','bcfg','acdfg',
                        'acdefg','abc','abcdefg','abcdfg'][n]
            for seg,x,y in [('a',1,0),('g',1,(h-thick)//2),('d',1,h-thick)]:
                if seg in segments:
                    chamfer(x,y,w-2,y+thick-1,int(thick>2),ink)
            for seg,x,y in [('f',0,0),('b',w-thick,0),('e',0,h//2),('c',w-thick,h//2)]:
                if seg in segments:
                    chamfer(x,y+1,x+thick-1,y+h//2-2,int(thick>2),ink)
        elif n==10:
            for j in range(thick):
                line(j,0,j,h-1,ink)
                line(w-thick+j,0,w-thick+j,h-1,ink)
                line(j,0,w-thick+j,h-1,ink)
        data.extend(packed(0,0,w,h))
    table(f,name,data)


def circuit(i):
    # Two 80-step straights, two 48-step half circles.
    if i<80:
        return 200+90*i/80,40,0
    if i<128:
        a=radians((i-80)*180/48)
        return 290+19*sin(a),24+16*cos(a),a
    if i<208:
        return 290-90*(i-128)/80,8,radians(180)
    a=radians((i-208)*180/48)
    return 200-19*sin(a),24-16*cos(a),a+radians(180)

def vehicle(f):
    tuning()
    center(32,5,'WEIGHT',15)
    rect(64,0,319,57,0)
    for x,end in [(64,169),(170,319)]:
        chamfer(x,0,end,57,3,8)
        chamfer(x+1,1,end-1,56,3,0)
        line(x+4,2,end-4,2,1)
    center(117,5,'0-60 MPH',11)
    chamfer(77,12,156,31,2,8)
    chamfer(78,13,155,30,1,0)
    rect(115,26,117,28,15)
    for y,title,ink in [(36,'LAST',7),(46,'BEST',14)]:
        text(76,y,title,ink)
        text(150,y,'S',7)
    path=[circuit(i) for i in range(256)]
    for w,c in [(5,8),(4,1)]:
        for x,y,a in path:
            ellipse(round(x),round(y),w+1,w,c)
    for i,(x,y,a) in enumerate(path):
        if i%6<3: put(round(x),round(y),7)
    for x in range(199,203):
        for y in range(36,45):
            put(x,y,15 if (x//2+y//2)%2 else 0)
    for x in (241,245,249):
        line(x,45,x+1,45,14)
    key(181,49,'A')
    key(262,49,'K')
    table(f,'vehicle_panel',encode(packed(0,0,320,58)))
    table(f,'route',[v for x,y,a in path for v in
          (round(x)-170,round(y),round(a*4/radians(180))%8)])
    # Tiny top-down coupe. Zero pixels are transparent.
    cars=[]
    for i in range(8):
        a=radians(i*45)
        for y in range(-4,5):
            for x in range(-5,6):
                u=round(x*cos(a)-y*sin(a)*1.2)
                v=abs(round(x*sin(a)/1.2+y*cos(a)))
                c=0
                if abs(u)<=4 and v<=2:
                    c=14
                    if abs(u)==4 and v==2: c=0
                    elif u==4: c=15
                    elif u==-4: c=12
                    elif u in (-2,1) and v<2: c=1
                    elif abs(u)<=1 and v==0: c=15
                cars.append(c)
    table(f,'cars',cars)

def main():
    tuning()
    dash()
    with Path('build/dash.h').open('w') as f:
        image = packed(0,0,W,H)
        table(f,'cockpit',encode(image))
        table(f,'knob',packed(18,14,28,27))
        table(f,'track',packed(80,12,32,30))
        table(f,'points',[k for n in range(46)
              for k in (round(11*sin(radians(n*6-135)))+12,
                        10-round(9*cos(radians(n*6-135))))])
        # Adjacent redline settings differ by just a few bytes. Emit
        # reversible patches so that knob edits never erase the dial.
        offsets=[0]
        f.write('static const struct { unsigned pos; unsigned char before, after; } zones[] = {\n')
        for r in range(41,86):
            tick_marks(r)
            new = packed(0,0,W,H)
            count=0
            for k,(a,b) in enumerate(zip(image,new)):
                if a != b:
                    y,bx = divmod(k,160)
                    addr=(y%4)*8192+(y//4)*160+bx
                    f.write('{%d,%d,%d},\n'%(addr,a,b))
                    count+=1
            offsets.append(offsets[-1]+count)
            image=new
        f.write('};\nstatic const unsigned zone_index[] = {')
        f.write(','.join(map(str,offsets))+'};\n')
        vectors = [polar(-135+270*i/180,39) for i in range(181)]
        table(f,'tips',[c for p in vectors for c in p])
        vehicle(f)
        digits(f,'clock_font',12,14,2,15)
        digits(f,'gear_font',22,24,4,14)
        digits(f,'rpm_font',8,10,2,15)
        font=[]
        for n in range(32,96):
            rect(0,0,5,4,0)
            if chr(n) in glyphs: text(0,0,chr(n),15)
            font.extend(packed(0,0,6,5))
        table(f,'typeface',font)

if __name__ == '__main__':
    main()
