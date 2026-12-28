"""HMI-04D: esp_bt2airplay vector legend. Back artwork laid out as viewed from the back.
Coordinates are mm. Lettering uses a four by six single-stroke grid with fixed advance.
"""
import segno
PROJECT='esp_bt2airplay'
URL='https://github.com/adwuard/'+PROJECT
QR_X, QR_Y, MODULE = 24.15,14.30,.38
# Each pair is a coordinate. A space starts another pen stroke.
GLYPHS={
'A':'000516364540 0242','B':'00063645443303 3342413000','C':'4536160501103041','D':'00062645412000',
'E':'46060040 0333','F':'000646 0333','G':'45361605011030414323','H':'0006 0343 4046',
'I':'0646 2620 0040','J':'064641301001','K':'0006 0246 1340','L':'060040','M':'0006234640',
'N':'00064046','O':'103041453616050110','P':'00063645443303','Q':'103041453616050110 2240',
'R':'00063645443303 1340','S':'453616050413334241301001','T':'0646 2620','U':'060110304146',
'V':'0603204346','W':'0600234046','X':'0046 0640','Y':'062346 2320','Z':'06460040',
'0':'103041453616050110 0145','1':'042620 0040','2':'0516364543220040','3':'0646233342413000',
'4':'3630 260242','5':'4606033342413000','6':'4536160501103041423303',
'7':'06464410','8':'1030414233130405163645443313020110','9':'0130414536160504133344',
'+':'0343 2521','-':'0343','/':'0046','_':'0040','.':'2020',':':'2121 2424','>':'064300',' ':'',
'a':'0434434000111242','b':'06003041433404','c':'4403011040','d':'46401001031444',
'e':'40010212424334140302','g':'440301104042','h':'0600 0314344340','i':'132320 2626 1030',
'l':'16262030','m':'000423244440 2320','o':'103041433414030110','p':'00043443423303',
'r':'0004132444','s':'44041333423000','t':'16112040 0444','u':'0401104044','w':'0400224044',
'y':'04021333444000','j':'242110 2525'}
# Lowercase characters with descenders for the repository address.
SPECIAL={'g':[[(4,4),(1,4),(0,3),(0,1),(1,0),(4,0)],[(4,4),(4,-1),(3,-2),(0,-2)]],
 'p':[[(0,-2),(0,4),(3,4),(4,3),(4,1),(3,0),(0,0)]],
 'y':[[(0,4),(0,1),(1,0),(4,0)],[(4,4),(4,-1),(3,-2),(0,-2)]],
 's':[[(4,4),(1,4),(0,3),(1,2),(3,2),(4,1),(3,0),(0,0)]],
 'e':[[(4,0),(1,0),(0,1),(0,3),(1,4),(3,4),(4,3),(4,2),(0,2)]],
 'm':[[(0,0),(0,4),(1,4),(2,3),(3,4),(4,4),(4,0)],[(2,3),(2,0)]],
 'a':[[(0,4),(3,4),(4,3),(4,0),(1,0),(0,1),(1,2),(4,2)]],
 'r':[[(0,0),(0,4)],[(0,2),(2,4),(4,4)]],
 'd':[[(4,6),(4,0),(1,0),(0,1),(0,3),(1,4),(4,4)]],
 'c':[[(4,4),(1,4),(0,3),(0,1),(1,0),(4,0)]]}
def art():
    items=[]
    side='F'
    def line(w,*pts):
        pts=[(round(x if side=='F' else 65.5-x,5),round(y,5)) for x,y in pts]
        if len(set(pts))==1:
            x,y=pts[0]; pts=[(x-.025,y),(x+.025,y)]
        items.append((side,w,pts))
    def txt(s,x,y,h=1.05,w=.16,pitch=None):
        pitch=pitch or h*1.02
        for j,c in enumerate(s):
            x0=x+(j-(len(s)-1)*.5)*pitch
            paths=SPECIAL.get(c) or [[(int(a),int(b)) for a,b in zip(st[::2],st[1::2])] for st in GLYPHS[c].split()]
            for stroke in paths:
                line(w,*[(x0+(a-2)*pitch*.15,y+(b-3)*h/6) for a,b in stroke])
    def br(x,y,dx,dy,length=1.8,w=.19):
        line(w,(x+dx*length,y),(x+dx*.7,y),(x,y+dy*.7),(x,y+dy*length))
    def stripes(x,y,n,h=1,spacing=.85,w=.37):
        for i in range(n):
            xt=x+(i-(n-1)*.5)*spacing
            line(w,(xt-h*.28,y-h*.5),(xt+h*.28,y+h*.5))
    def wave(x,y,heights,step=.52,w=.23):
        for i,r in enumerate(heights):
            xc=x+(i-(len(heights)-1)*.5)*step
            line(w,(xc,y-r/2),(xc,y+r/2))
    from board import signals
    # Header witness marks outside the solder openings. Strong ticks every fifth.
    for sy in (1,-1):
        for i in range(19):
            x=4.04+2.54*i
            mark=i in (0,4,9,14,18)
            y=15+sy*14.20
            signal=signals.get((sy,i+1))
            if signal=='GND':
                for j,r in enumerate((.72,.46,.18)):
                    yy=15+sy*(13.96+.31*j)
                    line(.15,(x-r,yy),(x+r,yy))
            elif signal:
                for dx in (-.22,.22):line(.185,(x+dx,y-sy*.22),(x+dx,y+sy*.31))
            else:
                line(.26 if mark else .16,(x,y-sy*.18),(x,y+sy*(.28 if mark else .04)))
        y=15+sy*12.70
        if sy<0:line(.19,(2.45,y+.49),(2.73,y),(2.45,y-.49))
        else:
            txt('5V',1.34,27.7,1.04,.17,.93)
            line(.18,(2.48,27.97),(2.73,27.7),(2.48,27.43))
    # Pin callouts, clear of arc and drill. 1, 5, 10, 15, 19 ticks mark each rail.
    txt('P1',26.9,24.20,1.02,.17,1.08)
    txt('KEY',26.9,25.86,.97,.16,.94)
    txt('EN',47.22,25.69,.97,.16,.90)
    txt('3V3',49.76,25.69,.97,.16,.88)
    txt('P2',26.8,4.37,1.13,.2,1.24)
    for x,name in [(34.52,'GND'),(37.06,'SDA'),(44.68,'SCL'),(49.76,'GND')]:
        txt(name,x+{34.52:-.22,37.06:.22}.get(x,0),4.35,.94,.15,.85)
    # I2C pin order and component registration marks.
    txt('J2',29.05,22.36,1.05,.17)
    for x,name in zip((34.19,36.73,39.27,41.81),('GND','3V3','SCL','SDA')):
        lx=38+(x-38)*1.31
        line(.15,(x,23.20),(lx,22.69))
        txt(name,lx,21.83,.97,.15,.90)
    line(.19,(32.64,23.05),(32.64,25.1),(33.25,25.71),(42.75,25.71),(43.36,25.1),(43.36,23.05))
    txt('I2C',47.84,22.36,1.05,.17)
    # Main display keep-clear graphic and axis ticks.
    for sx in (-1,1):
        for sy in (-1,1):
            br(38.25+sx*12.95,13.56+sy*7.25,-sx,-sy,2.75,.24)
        line(.17,(38.25+sx*12.95,12.87),(38.25+sx*12.95,14.25))
    waveform=[.15,.32,.7,1.25,.42,1.65,.55,.91,.22,.68,1.9,.86,.33,1.12,.45,.28,.14]
    wave(38.25,18.44,waveform,.61,.27)
    for a,c in [(28.9,32.22),(44.28,47.6)]:line(.17,(a,18.44),(c,18.44))
    txt(PROJECT,38.25,14.31,2.95,.345,1.66)
    txt('BT',31.35,8.98,1.28,.20,1.44)
    line(.18,(33.43,8.98),(36.03,8.98))
    line(.18,(35.46,9.55),(36.03,8.98),(35.46,8.41))
    txt('AIRPLAY',41.85,8.98,1.28,.20,1.40)
    # Right-hand key and command captions remain visible with the display mounted.
    txt('HMI-04D',58.36,19.94,1.01,.175,1.17)
    for cx,cy,name in [(59,15,'SW1'),(57.5,24.80,'SW2')]:
        for sx in (-1,1):
            for sy in (-1,1):
                br(cx+sx*4.71,cy+sy*3.64,-sx,-sy,2.42,.19)
        txt(name,cx,cy+2.26,.94,.17,1.04)
    txt('RESET',57.5,24.37,1.04,.17,1.04)
    line(.19,(57.75,14.65),(60.25,14.65));line(.19,(59,13.53),(59,15.77))
    txt('TAP PAIR',58.9,8.29,1.01,.17,1.15)
    txt('5S WI-FI',58.9,6.03,1.01,.17,1.15)
    stripes(58.95,3.40,7,1.18,1.13,.50)
    side='B'
    # Back is mirrored only at export. White QR quiet zone surrounds dark resist cells.
    q=segno.make(URL,error='M',micro=False,boost_error=False)
    cells=list(q.matrix_iter(border=4))
    size=len(cells)
    assert size*MODULE<14.4
    for j,row in enumerate(cells):
        start=None
        for i,dark in enumerate(list(row)+[1]):
            if not dark and start is None:start=i
            elif dark and start is not None:
                x=QR_X+(start-size/2)*MODULE
                y=QR_Y+(size/2-j-1)*MODULE
                xe=QR_X+(i-size/2)*MODULE
                line(0,(x,y),(xe,y),(xe,y+MODULE),(x,y+MODULE),(x,y))
                start=None
    txt(URL.removeprefix('https://'),20.87,5.82,1.08,.156,1.087)
    # Service side, signal flow and switch pinout.
    txt('SW2',8,27.05,1,.18,1.15)
    txt('RESET',8,22.55,.93,.15,.82)
    for sx in (-1,1):
        for sy in (-1,1):
            br(8+sx*4.71,24.8+sy*3.61,-sx,-sy,1.45,.18)
    txt('EN',11.25,24.8,.94,.16,.97)
    txt('GND',4.75,24.8,.94,.16,.92)
    txt('SW1',6.58,19.82,1.0,.18,1.21)
    for sx in (-1,1):
        for sy in (-1,1):
            br(6.5+sx*4.74,15+sy*3.57,-sx,-sy,1.44,.175)
    txt('GND',9.75,15,.92,.15,.90)
    txt('KEY',3.25,15,.92,.15,.90)
    txt(PROJECT,7.84,9.52,1.30,.16,.895)
    line(.18,(1.6,7.83),(11.5,7.83),(12.38,8.71))
    txt('GITHUB',35.84,19.57,1.05,.18,1.16)
    txt('SOURCE',35.84,17.65,.95,.16,1.08)
    line(.18,(32.7,16.02),(38.95,16.02))
    stripes(35.86,14.29,5,1.35,1.06,.48)
    txt('ESP32',35.84,11.33,1.09,.17,1.29)
    txt('I2C',35.84,9.15,1.09,.17,1.29)
    txt('J2',36.7,23.89,1.1,.16)
    for x,label in zip((23.69,26.23,28.77,31.31),('SDA','SCL','3V3','GND')):
        lx=27.5+(x-27.5)*1.31
        line(.15,(x,23.20),(lx,22.90))
        txt(label,lx,22.09,.91,.15,.88)
    txt('P1',18.08,24.42,1.00,.17)
    txt('5V',64.07,27.7,1.04,.17,.98)
    txt('P2',36.72,4.20,.91,.15)
    return items
if __name__=='__main__':
    print(len(art()),'artwork primitives')
