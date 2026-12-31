"""Printable 1:1 A4 top view drilling and stacking template."""
from board import *
p=['<svg xmlns="http://www.w3.org/2000/svg" width="210mm" height="297mm" viewBox="0 0 210 297"><rect width="210" height="297" fill="white"/><g font-family="PingFang SC, Microsoft YaHei, sans-serif" fill="#17283c">']
def label(x,y,s,size=3,weight=430,color='#17283c',anchor='start'):
    p.append(f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{weight}" fill="{color}" text-anchor="{anchor}">{s}</text>')
def rect(x,y,w,h,c='#eef2f7',l='#202b39',lw=.22):
    p.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{c}" stroke="{l}" stroke-width="{lw}"/>')
def dot(x,y,r,c,l='none'):
    p.append(f'<circle cx="{x}" cy="{y}" r="{r}" fill="{c}" stroke="{l}" stroke-width=".16"/>')
def path(d,c,w):
    p.append(f'<path d="{d}" fill="none" stroke="{c}" stroke-width="{w}" stroke-linecap="round" stroke-linejoin="round"/>')
red='#d52d31';blue='#174dbb'; green='#037c70'
label(17,17,'esp_bt2airplay     /     HMI–04D   •     1:1',3.2,720,blue)
label(17,30,'直焊排针与堆叠定位图',7,720)
label(17,39,'A4 原尺寸打印，禁止缩放。所有图均从元件面向下看，USB-C 朝左。',3.7)
label(17,52,'01   双板相对位置   /   1:1',4,700)
def view(x,y,k):
    a=x; b=y-1.03*k
    rect(x,y,53.80*k,27.94*k,'#e4e9f2')
    rect(x-1.4*k,y+9.495*k,5.4*k,8.95*k,'#d0d6de')
    path('M'+' L'.join(f'{a+xx*k} {b+(H-yy)*k}' for xx,yy in edge)+' z',blue,.32)
    for s in (-1,1):
        for i in range(19):
            px=x+(4.04+i*2.54)*k;py=y+(13.97-s*12.70)*k
            dot(px,py,.8*k,'white','#9aa7b6')
            if k>1:label(px,py+(s*-3+.5)*k,str(i+1),2.35,490,'#63748b','middle')
    for r,j,n,dx,dy in pads:
        if not r.startswith('P'):continue
        px=a+dx*k;py=b+(H-dy)*k
        dot(px,py,.87*k,red if n else '#929292');dot(px,py,.49*k,'white')
        if k>1 and n:label(px,py+(5 if dy>15 else -4.15)*k,n if n else '空',2.5,700,red if n else '#666','middle')
view(20,62,1)
label(23,74,'USB',2.5,620)
label(100,65,'主板  53.80 × 27.94 mm',3.55,630)
label(100,72,'上层板  65.50 × 30 mm',3.55,630,blue)
label(100,79,'红圈为 8 个接线孔，含 3 个共地孔，灰圈独立',3.35,540,red)
label(100,86,'两板宽度方向居中，USB 侧板边对齐',3.35)
label(17,105,'02   数孔定位   /   放大 2.4 倍',4,700)
view(23,119,2.4)
label(23,148,'USB',3.4,700)
label(26,156,'向左',3.2)
label(17,196,'两排都从 USB-C 端第 1 孔开始数，3V3 在上排最右端。',3.4)
label(17,202,'上排第 6、10、18、19 孔，下排第 13、14、17、19 孔。余下 30 孔独立。',3.4)
label(17,214,'03   上层小板孔位   /   1:1',4,700)
path('M'+' L'.join(f'{20+xx} {221+H-yy}' for xx,yy in edge)+' z',blue,.3)
rect(20+38-13.75,224.64,27.5,27.8,'#ebf5f6',green)
# Screen-side landmarks are inspection overlays, not drill hits on the HMI.
rect(58-13.12,238.54+5.5,26.24,2.70,'#b6e2d9',green,.13)
for sign in (-1,1):
    x=58+sign*11.72
    rect(x-1.4,238.54+8.20,2.8,4.9,'#b6e2d9',green,.13)
    for dy in (-11.88,11.88):
        dot(x,238.54+dy,1.075,'white',green)
rect(20+59-3,233,6,6,'#f1f3f7')
rect(20+RESET_X-3,251-RESET_Y-3,6,6,'#f1f3f7')
for r,k,n,x,y in pads:
    dot(20+x,221+H-y,.9,red if r.startswith('P') and n else '#395064')
    dot(20+x,221+H-y,.5,'white')
dot(20+RESET_X,251-RESET_Y,.75,'white',red)
for x,y in vias:dot(20+x,251-y,.15,blue)
label(58,237,'OLED',3,720,green,'middle')
label(58,241,'GND 3V3 SCL SDA',1.9,540,green,'middle')
label(94,226,'J2 从左到右为 GND、3V3、SCL、SDA。',3.3,600)
label(94,233,'先焊 J2 与按键，再对焊两排针，最后焊屏。',3.3)
label(94,240,'先核对供电极性、孔距和 USB 开口，避免反装。',3.3)
label(94,247,'板间净距 6 mm，SW1 中心 (59, 15)。',3.3)
label(94,254,'SW2 中心 (57.50, 24.80)。两枚均用 B3F-1000。',3.3)
label(17,261,'绿色为 OLED 孔和 29 号托架，仅用于比对。',3.05,580,green)
label(94,261,'下两孔 Ø2.15，中心距 23.44，J2 胶座高 2.54 mm。',3.15,580,green)
label(17,268,'打印校准',3.8,700)
path('M20 273v5m0 -2.5h50m0 -2.5v5','#17283c',.28)
label(75,276.6,'50.00 mm    请用卡尺确认实际长度。',3.4)
p.append('</g></svg>')
fab.mkdir(parents=True,exist_ok=True)
(fab/'AB-04-1to1.svg').write_text('\n'.join(p))
