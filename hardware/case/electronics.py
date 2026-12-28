"""Appearance geometry for the unpopulated-header Waveshare board.
Dimensions of small components, printing and connectors are visual estimates.
Reference envelopes for interference testing remain in model.parts().
"""
from model import *
from collections import defaultdict
from manifold3d import OpType
# Geometric seven-row stencil, each row stored as five bits.
glyphs=dict(zip("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-.",[
[14,17,19,21,25,17,14],[4,12,4,4,4,4,14],[14,17,1,2,4,8,31],[30,1,1,14,1,1,30],[2,6,10,18,31,2,2],
[31,16,16,30,1,1,30],[14,16,16,30,17,17,14],[31,1,2,4,8,8,8],[14,17,17,14,17,17,14],[14,17,17,15,1,1,14],
[14,17,17,31,17,17,17],[30,17,17,30,17,17,30],[15,16,16,16,16,16,15],[30,17,17,17,17,17,30],[31,16,16,30,16,16,31],[31,16,16,30,16,16,16],[15,16,16,23,17,17,15],[17,17,17,31,17,17,17],[14,4,4,4,4,4,14],[7,2,2,2,2,18,12],[17,18,20,24,20,18,17],[16,16,16,16,16,16,31],[17,27,21,21,17,17,17],[17,17,25,21,19,17,17],[14,17,17,17,17,17,14],
[30,17,17,30,16,16,16],[14,17,17,17,21,18,13],[30,17,17,30,20,18,17],[15,16,16,14,1,1,30],[31,4,4,4,4,4,4],[17,17,17,17,17,17,14],[17,17,17,17,17,10,4],[17,17,17,21,21,21,10],[17,17,10,4,10,17,17],[17,17,10,4,4,4,4],[31,1,2,4,8,16,31],[0,0,0,31,0,0,0],[0,0,0,0,0,6,6]]))
def lettering(text,x,y,z,h,angle=0):
    d=h/7.
    for i,ch in enumerate(text):
        for row,v in enumerate(glyphs.get(ch,())):
            col=0
            while col<5:
                if not v & (16>>col):
                    col+=1
                    continue
                left=col
                while col<5 and v & (16>>col):col+=1
                a=rect((i*6-3*len(text)+(left+col)/2+.5)*d,(3-row)*d,(col-left)*d,d,0,.009)
                yield a.rotate((0,0,angle)).translate((x,y,z))
def pigtail():
    """One removable assembly, from the snap-on IPEX plug to the SMA socket."""
    x,y,z=route()[0]
    # The skirt fits around the fixed contact ring. The neck leaves the
    # centre of the plug at the same height as the 1.13 mm coax.
    plug=disc(x,y,6.90,2.70,1.98,64)-disc(x,y,6.85,2.24,.60,64)
    plug+=rect(x+1.45,y,2.70,1.55,z-.65,1.30,.14)
    crimp=rect(x+3.24,y,1.12,1.46,z-.73,1.46,.10)-plug
    wire=cable()-rect(x,y,7.60,3,z-1,2)
    return [('Coax','235abe',wire),('IPEX plug','dca54c',plug),
            ('IPEX crimp','191b21',crimp),('Flange','d9a348',flange()),
            ('Boot','191b21',side(33.56,SMA_Z,5.36,9.6)),
            ('Thread','dca54c',M.batch_boolean(
                [side(47.36+i*.60,SMA_Z,6.5,.30) for i in range(9)],
                OpType.Add)),
            ('PTFE','f4f4ef',side(52.8,SMA_Z,4.64,.09)),
            ('Socket','1d1411',side(52.89,SMA_Z,1.59,.02))]

def devkit():
    mesh=defaultdict(list)
    def put(col,m):mesh[col].append(m)
    gold='dca54c'; silver='b8c1c6'; white='f3f3e8'; black='191b21'; ink='605f58'
    def legend(s,x,y,h,ang=0,col=white,z=5.21):
        mesh[col].extend(lettering(s,x,y,z,h,ang))
    board=parts()['pcb']
    put('181d25',board)
    # USB receptacle, black tongue with individual contacts.
    put(silver,receptacle()-usb(USB_FACE-.11,USB_Z,8.4,2.83,5.68,1.38))
    put(black,usb(-44.78,USB_Z,6.64,.64,5.2,.27))
    for i in range(12):
        for s in (-1,1):put(gold,rect(-43,(i-5.5)*.5,2.78,.21,USB_Z+s*.326,.02))
    for i in range(2):
        for s in (-1,1):put('596371',rect(-44.7+i*3.95,s*2.45,.62,1.18,8.652,.012,.14))
    for i in range(16):put(silver,rect(-39.1,(i-7.5)*.5,.61,.25,5.21,.24))
    # Pads and edge markings with USB on the left.
    for s,labels in [(1,'5V CMD D3 D2 13 G 12 14 27 26 25 33 32 35 34 VN VP EN 3V3'),
                     (-1,'CLK D0 D1 15 2 0 4 NC NC 5 18 19 G 21 RX TX 22 23 G')]:
        for dx in (1.88,PCB_L-1.88):
            put(silver,disc(PCB_X+dx,s*12.47,5.2,2.82,.055,40)-disc(PCB_X+dx,s*12.47,5.1,2,.5,40))
        for i,t in enumerate(labels.split()):
            x=PCB_X+4.04+i*2.54
            a=disc(x,s*12.7,5.2,1.72,.025,28)+rect(x,s*13.33,1.64,1.28,5.2,.025)
            put(gold,a-disc(x,s*12.7,5.15,1,.5,24))
            legend(t,x,s*10.6,.76,-90)
    # 31.4 x 18 outline. Shield height 3.3 mm from the top face of the main PCB.
    put('202128',rect(-5.9,0,31.4,18,5.21,.89,.22))
    for s in (-1,1):
        for i in range(19):
            x=2.9-i*1.27
            put(gold,rect(x,s*8.68,.81,.64,6.105,.035))
            put(silver,rect(x,s*9.12,.74,.60,5.225,.83,.12))
    for j in range(14):
        put(silver,rect(-21.68,(j-6.5)*1.27,.61,.72,5.22,.81,.11))
    can=M.batch_hull([rect(-9.14,0,23.14,16.50,6.12,2.08,.57),
                      rect(-9.14,0,22.64,16.,8.48,.02,.5)])
    put('bfc2bc',can)
    for t,x,h in [('ESPRESSIF',-1.6,1.13),('ESP32-WROVER-IE',-4.4,1.04),('WIFI  2.4G  BT',-6.7,.78),('16MB FLASH',-10,.85),('8MB PSRAM',-11.8,.85),('N16R8',-17.3,1.25)]:
        legend(t,x,0,h,-90,ink,8.505)
    for s in (-1,1):put(ink,rect(-10,s*7.2,17,.09,8.505,.01))
    # Only the soldered MHF I receptacle stays on the board.
    x,y,_=route()[0]
    put(white,rect(x,y,2.6,2.6,6.1,.52,.2))
    put(gold,disc(x,y,6.6,2.13,.8,44)-disc(x,y,6.59,1.68,1,44))
    put(gold,disc(x,y,6.6,.56,.8,28))
    # GH1.25 socket with shroud, contacts and solder tabs.
    a=rect(-24,0,4.4,8.72,5.2,4.94,.34)
    a-=rect(-24,0,3.36,5.52,6.44,4.35)
    a-=rect(-26,0,1.24,2.75,7.72,3)
    put('f2e6c9',a)
    for s in (-1,1):
        put(gold,rect(-23.61,.625*s,.4,.36,6.44,2.82))
        put(silver,rect(-24,s*4.30,3.12,.53,5.3,.76))
    legend('BAT',-26.92,-3.7,.65,-90)
    for s,txt in [(1,'EN'),(-1,'BOOT')]:
        x,y=-35.15,s*7.4
        put(black,rect(x,y,3.94,4.4,5.2,1.42,.28))
        put(silver,rect(x,y,3.48,4.18,6.62,.15,.38))
        put(white,disc(x,y,6.77,2.64,.62,36))
        for i in (-1,1):
            for j in (-1,1):put(silver,rect(x+2.02*i,y+1.43*j,.69,.76,5.2,.35))
        legend(txt,-37.95,y,.77,-90)
    put(white,rect(-34.85,0,2,2,5.2,.85,.16))
    put('e6d8bc',disc(-34.85,0,6.05,1.56,.08))
    legend('RGB-IO27',-36.6,0,.68,-90)
    for x,y,w,n,tx in [(-30.67,0,3.72,7,'CH343P'),(-29.86,6.26,2.62,5,'U5'),(-29.8,-6.38,2.64,4,'U3')]:
        put('24252b',rect(x,y,w,w,5.24,.85,.20))
        put('73777b',disc(x-w*.32,y+w*.32,6.09,.27,.014))
        legend(tx,x,y,.53,-90,'959898',6.095)
        for sign in (-1,1):
            for k in range(n):
                d=(k-(n-1)/2)*.48
                put(silver,rect(x+d,y+sign*(w/2+.18),.24,.54,5.22,.25))
                put(silver,rect(x+sign*(w/2+.18),y+d,.54,.24,5.22,.25))
    for j,(x,y) in enumerate([(-42,6),(-42,-6),(-41,7.6),(-40,-7.6),(-39,6),(-39,-6),
        (-34,3),(-34,-3),(-32.6,3),(-32.6,-3),(-27.63,1),(-27.63,-1),(-27.3,5.4),
        (-27.3,-5.4),(-25.5,6.5),(-24.3,6.5),(-25.5,-6.5),(-24.3,-6.5),(-23.1,6.5),(-23.1,-6.5)]):
        put(['c4a274',black,white][j%3],rect(x,y,.76,1.03,5.21,.55))
        for t in [-1,1]:put(silver,rect(x,y+t*.65,.78,.335,5.21,.56))
    return mesh
