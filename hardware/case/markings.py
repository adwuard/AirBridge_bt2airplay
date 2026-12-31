"""Optional AB-04 transfers. Use the same mm artwork in the proof and print sheet."""
from ab04_paths import PARTS
from model import CS, top
from electronics import glyphs

RED, GREY = 'c72c36', '394657'


def bar(x, y, w, h, skew=0):
    return CS([[(x,y),(x+w,y),(x+w+skew,y+h),(x+skew,y+h)]])


def legend(text, x, y, pitch):
    # Outlined letters keep the marks independent of the printer's fonts.
    ink = CS()
    for i,ch in enumerate(text):
        for j,row in enumerate(glyphs.get(ch,())):
            for k in range(5):
                if row & (16>>k):
                    ink += bar(x+(6*i+k)*pitch,y+(6-j)*pitch,pitch,pitch)
    return ink


def artwork():
    # Front elevation. X and Z locate the artwork centre, Y is the skin depth.
    port = CS([[(-4.5,0),(-2.75,-1.10),(-2.75,1.10)]])
    usb = legend('USB-C',-1.95,-.3,.20)+bar(-1.95,-1.05,5.8,.29)
    yield 'A',-32.5,15.20,20,[(RED,port),(GREY,usb)]
    index = bar(-3.65,-.48,3.65,.96,.44)+bar(.46,-.48,.62,.96,.44)
    yield 'B',1.55,16.51,20,[(RED,index),(GREY,bar(1.76,-.48,.62,.96,.44))]
    radio = legend('RF 2.4',-5.45,-.28,.196)+bar(-5.45,-1.02,6.86,.26)
    stripes = bar(2.,-1.02,.58,2.10,.98)+bar(3.24,-1.02,1.32,2.10,.98)
    yield 'C',30.7,15.05,20,[(GREY,radio),(RED,stripes)]
    key = bar(-2.45,-.48,.35,.96)+bar(-1.73,-.48,.35,.96)+bar(-1.,-.48,3.25,.96)
    yield 'D',26.55,5.30,19.70,[(GREY,key)]


def surfaces():
    for k,x,z,y,colors in artwork():
        for i,(color,shape) in enumerate(colors):
            ink = shape.extrude(.012).rotate((90,0,0)).translate((x,-y-.003,z))
            yield k+str(i),color,ink


def sheet():
    parts = ['<svg xmlns="http://www.w3.org/2000/svg" width="210mm" height="297mm" viewBox="0 0 210 297">',
             '<title>AirBridge AB-04 · 侧壁水贴</title>',
             '<g font-family="Helvetica Neue, Arial, PingFang SC, sans-serif" fill="#25344a">']

    def text(x,y,t,size=3.3,weight=400):
        parts.append(f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{weight}">{t}</text>')

    def print_shape(shape,color,x,y,scale=1):
        d=''.join('M'+'L'.join(f'{x+scale*u:.4f} {y-scale*v:.4f}' for u,v in path)+'Z'
                  for path in shape.to_polygons())
        parts.append(f'<path d="{d}" fill="#{color}" fill-rule="evenodd"/>')

    text(14,16,'AB-04   /   侧壁水贴',6,700)
    text(14,24,'象牙白非对称版    ·    A4 竖向    ·    100% 实际大小    ·    关闭适应纸张')
    text(14,36,'01     裁切区     /     每行一套，共四套',3.8,700)
    front=top().rotate((-90,0,0))
    for i,(letter,x,z,y,colors) in enumerate(artwork()):
        # Verify the opaque ink and a clear trim margin land on a flat panel.
        for color,shape in colors:
            pad=shape.offset(.34).translate((x,z))
            assert (pad-front.slice(y-.01)).area()<1e-6,letter
            assert (pad^front.slice(y+.01)).area()<1e-6,letter
            for row in range(4):
                print_shape(shape,color,30+48*i,52+10*row)
        text(29+48*i,44,letter,3.2,700)
    text(14,96,'先在普通纸试印。确认下方校准线长 50 mm，再用适合打印机的透明水贴纸打印。')
    parts.append('<path d="M14 102v4m0-2h50m0-2v4" fill="none" stroke="#25344a" stroke-width=".18"/>')
    text(68,105,'50 mm',3,600)
    text(14,123,'02     贴附位置     /     放大示意',3.8,700)
    # Parallel slices expose the recessed plates, panel joints and vent apertures.
    for level,color in [(19.04,'85919f'),(19.66,'d4dce4'),(19.98,'edf1f5')]:
        print_shape(front.slice(level),color,105,177,2.1)
    for letter,x,z,y,colors in artwork():
        for color,shape in colors:
            print_shape(shape,color,105+2.1*x,177-2.1*z,2.1)
        text(104+2.1*x,185 if letter=='D' else 133,letter,3.5,700)
    text(14,196,'USB-C 端在左，天线端在右。A 贴左上角，B 贴风栅上沿，C 贴右上角，D 贴右下沉台。')
    text(14,204,'沿图案边缘留约 0.3 mm 透明边。避开风口和板缝，按水贴纸说明转印。')
    text(14,212,'外壳上的 04 为模型凹字，无需另贴。')
    parts.append('</g></svg>')
    return '\n'.join(parts)+'\n'


if __name__=='__main__':
    (PARTS/'options/AB04-markings.svg').write_text(sheet(),encoding='utf-8')
