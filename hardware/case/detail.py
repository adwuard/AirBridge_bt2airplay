"""A4 mechanical check sheet for the A/B two-hole interface."""
from model import *
from ab04_paths import ASSEMBLY
from xml.etree import ElementTree as ET
p=['<svg xmlns="http://www.w3.org/2000/svg" width="210mm" height="297mm" viewBox="0 0 210 297"><rect width="210" height="297" fill="white"/><g font-family="PingFang SC, Microsoft YaHei, sans-serif">']
ink='#18253b'; red='#d93436'; blue='#1652af'; gold='#eeb955'; gray='#8a99ac'
def line(x,y,a,b,c=ink,w=.25):
    p.append(f'<path d="M{x} {y}L{a} {b}" fill="none" stroke="{c}" stroke-width="{w}"/>')
def box(x,y,w,h,c,r=0):
    p.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{c}" stroke="{ink}" stroke-width=".22"/>')
def circ(x,y,d,c):
    p.append(f'<circle cx="{x}" cy="{y}" r="{d/2}" fill="{c}" stroke="{ink}" stroke-width=".25"/>')
def txt(x,y,t,s=3.4,c=ink,b=450,a='start'):
    p.append(f'<text x="{x}" y="{y}" font-size="{s}" font-weight="{b}" fill="{c}" text-anchor="{a}">{t}</text>')
def dim(x,a,y,t):
    line(x,y,a,y);line(x,y-1.7,x,y+1.7);line(a,y-1.7,a,y+1.7)
    txt((x+a)/2,y-1.4,t,3,ink,620,'middle')
def face(x,y,k):
    box(x-k*F_WIDTH/2,y-k*F_HEIGHT/2,k*F_WIDTH,k*F_HEIGHT,gold,k*1.3)
    for s in (-1,1):circ(x+s*k*F_PITCH/2,y,k*F_HOLE,'white')
    for d,c in ((6.35,gold),(4.55,'white'),(1.13,ink)):circ(x,y,k*d,c)
txt(16,15,'AIRBRIDGE    /    AB–04     •     SMA–KF     /     mm',3.5,blue,700)
txt(16,27,'双孔法兰固定与尾线收纳',7.1,ink,740)
txt(16,35,'脉讯 A 或 B 款，外螺内孔。图中金色为接头，红色为压片，深灰为外壳。')
face(62,68,5)
dim(22,102,48,'16.00')
dim(32,92,91,'12.00')
for x in (32,92):line(x,69,x,87,gray)
txt(118,49,'01   法兰正视图   /   5×',4,blue,660)
for j,t in enumerate(['双孔 Ø2.50，孔距 12.00','法兰 16.00 × 5.50，厚 1.60','端面至螺纹头 8.00','圆孔无攻牙，避开 M2 内螺纹款','倒角和热缩套为估算外形']):
    txt(118,58+7*j,t)
line(16,98,193,98,gray)
txt(16,107,'02   法兰与压片俯视示意，省略分缝   /   4×',4,blue,660)
x=lambda a: 73+(a-44.8)*4
y=lambda a: 151+a*4
def part(ax,bx,ay,by,c):
    box(x(ax),y(ay),4*(bx-ax),4*(by-ay),c)
part(33.6,43.2,-2.65,2.65,'#3d4455')
part(43.2,44.8,-8,8,gold)
part(44.8,52.8,-3.175,3.175,gold)
for s in (-1,1):
    def pair(a,b,c,d,color):part(a,b,*sorted([s*c,s*d]),color)
    pair(44.8,46,3.45,9.65,ink);pair(46,47,6.2,9.65,ink)
    pair(40.775,44.8,8.25,9.65,ink)
    pair(38.6,41,4.1,7.9,'#64748b')
    pair(43.2,44.8,4.75,7.25,'white')
    pair(41.2,43.2,3.6,8,red);pair(43.2,44.45,4.975,7.025,red)
txt(118,121,'接头落入底盖，上壳从上往下合',3.7,ink,650)
for j,t in enumerate([f'上壳 C 槽向下开 {SMA_SLOT:.2f}，底盖补口 {SMA_TONGUE:.2f}',
        f'两侧各留 {SMA_SIDE_GAP:.2f}，上下留 {SMA_SEAM:.2f}',
        '合盖孔 Ø6.90，轴心高 10.20','沉台 Ø12.40，深 1.00，螺纹外露约 5.80',
        'U 形压片厚 2.00，开口宽 7.20','两柱 Ø2.05，伸入 1.25',
        '底盖后挡与压片间隙 0.20','确认尾线未被夹住再安装天线。']):
    txt(118,131+j*7,t,3.35)
line(16,195,193,195,gray)
txt(16,205,'03   收线方向   /   俯视示意',4,blue,660)
q=route()
for a,b in zip(q,q[1:]):line(17+a[0]*2,241-a[1]*2,17+b[0]*2,241-b[1]*2,blue,2.26)
circ(26.6,254.68,6,gold)
box(84.2,235.7,19.2,10.6,ink)
box(103.4,225,3.2,32,gold)
txt(20,248,'IPEX Ⅰ',3.1,ink,630)
for j,t in enumerate(['从右下方天线座低位出线，','右端松绕一圈，高位接 SMA。','参考弧半径 7.10，层差 3.50。','示意总长约 100.4，包含接头。','先核准实物线长和最小弯曲半径。','避免折角、夹线或牵拉板座。']):
    txt(118,215+j*7,t,3.25)
line(16,264,193,264,gray)
dim(19,69,280,'50.00 mm')
face(92,279,1)
txt(110,277,'左侧小图为法兰 1:1 纸样。',3.3,ink,600)
txt(110,284,'按 A4 原尺寸打印，先量 50 mm 标尺。',3.1)
p.append('</g></svg>')
s='\n'.join(p)
ET.fromstring(s)
(ASSEMBLY/'SMA-fit.svg').write_text(s)
