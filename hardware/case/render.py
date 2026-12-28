from model import *
from electronics import devkit, lettering, pigtail
import mitsuba as mi
import sys, math
mi.set_variant('llvm_ad_rgb')
T=mi.ScalarTransform4f
mode=sys.argv[1]
Wpx=int(sys.argv[2]); samples=int(sys.argv[3])
pal=int(sys.argv[4]) if len(sys.argv)>4 else 1
palette=[('252b3a','1355cb','f43232'),('f2f2ea','1355cb','f43232'),('172135','2954a6','dc1834')][pal]
def housing(graphite):
    return palette[0] if pal == 1 else graphite
def rgb(h): return {'type':'rgb','value':[(v/255.)**2.2 for v in bytes.fromhex(h)]}
def paint(h,kind=.36):
    if not kind: return {'type':'diffuse','reflectance':rgb(h)}
    return {'type':'roughplastic','alpha':kind,'int_ior':1.46,'diffuse_reflectance':rgb(h)}
def metal(h):
    return {'type':'roughconductor','material':'none','specular_reflectance':rgb(h),'alpha':.29}
def add(name,m,mat,emit=False):
    if mode=='stand' and name!='stand':m=[tilt(a) for a in m] if isinstance(m,list) else tilt(m)
    if isinstance(m,list):
        from types import SimpleNamespace
        f=[];v=[];n=0
        for solid in m:
            part=solid.to_mesh();f.append(part.tri_verts+n);v.append(part.vert_properties);n+=len(part.vert_properties)
        mesh=SimpleNamespace(tri_verts=np.vstack(f),vert_properties=np.vstack(v))
    else:mesh=m.to_mesh()
    import drjit.scalar as ds
    obj=mi.Mesh(name,mi.TensorXu(mesh.tri_verts.copy()),mi.TensorXf(mesh.vert_properties[:,:3].copy()),mi.TensorXf(np.zeros((0,3),dtype='f')),mi.TensorXf(np.zeros((0,2),dtype='f')),face_normals=True)
    obj.set_bsdf(mi.load_dict(mat))
    if emit:
        obj.set_emitter(mi.load_dict({'type':'area','radiance':{'type':'rgb','value':emit if isinstance(emit,list) else [.78,1.08,1.25]}}))
    scene[name]=obj
def light(x,y,z,sx,sy,brightness):
    scene['light'+str(x)]={'type':'rectangle','to_world':T().look_at(origin=[x,y,z],target=[0,0,12],up=[0,1,0])@T().scale([sx,sy,1]),'emitter':{'type':'area','radiance':{'type':'rgb','value':[brightness]*3}}}
scene={'type':'scene','integrator':{'type':'path','max_depth':3,'hide_emitters':True}}
if mode=='jig-load':eye,aim,span,ratio=[-73,-176,117],[-12,0,16],103,1.36
elif mode=='jig-top':eye,aim,span,ratio=[-38,-60,201],[-12,0,11],88,1.22
elif mode=='jig-flip':eye,aim,span,ratio=[-34,-105,170],[-12,0,10],88,1.25
elif mode=='split':eye,aim,span,ratio=[183,-49,48],[35,0,17],172,2.96
elif mode=='tail':eye,aim,span,ratio=[60,-140,145],[28.5,2.4,8.7],60,2.10
elif mode=='lock':eye,aim,span,ratio=[105,-82,68],[33,0,14],57,1.36
elif mode=='inside':eye,aim,span,ratio=[2,-76,192],[3,0,10],119,1.84
elif mode=='stand': eye,aim,span,ratio=[-69,-210,105],[ANT_LENGTH/2-4,0,20],115+ANT_LENGTH,1.90
elif mode=='oledback':eye,aim,span,ratio=[-29,-62,137],[0,0,1.7],49,1.26
elif mode=='guide':eye,aim,span,ratio=[-62,-180,126],[0,0,18],86,1.68
elif mode=='seat':eye,aim,span,ratio=[-42,-74,198],[-2,0,4],118,1.88
elif mode=='light': eye,aim,span,ratio=[-50,-54,165],[-32,0,21],34,1.53
elif mode=='reset': eye,aim,span,ratio=[-8,-54,184],[13.9,4.6,20.6],33,1.42
elif mode=='front': eye,aim,span,ratio=[-54,-215,242],[ANT_LENGTH/2-4,0,12],115+ANT_LENGTH,2.08
elif mode in ('grille','marked'): eye,aim,span,ratio=[-12,-221,48],[0,0,10.8],106,2.95
elif mode=='rear': eye,aim,span,ratio=[25,221,56],[0,0,10.8],110,2.75
elif mode=='window': eye,aim,span,ratio=[DISPLAY_X-30,DISPLAY_Y-95,214],[DISPLAY_X,DISPLAY_Y,19.5],38,1.64
elif mode=='window-aa': eye,aim,span,ratio=[DISPLAY_X,DISPLAY_Y,214],[DISPLAY_X,DISPLAY_Y,19.5],38,1.64
elif mode=='window-45': eye,aim,span,ratio=[DISPLAY_X,DISPLAY_Y-190,209.5],[DISPLAY_X,DISPLAY_Y,19.5],36,2.05
elif mode=='eva':eye,aim,span,ratio=[-39,-215,47],[0,0,6.25],31,2.16
elif mode=='tie':eye,aim,span,ratio=[158,-108,96],[26,2,7.5],32,1.48
elif mode=='support':eye,aim,span,ratio=[0,-130,145],[0,0,3.4],67,2.12
elif mode=='right': eye,aim,span,ratio=[118,-220,131],[ANT_LENGTH/2-4,0,12],114+ANT_LENGTH,2.05
elif mode=='smahex':eye,aim,span,ratio=[128,-105,69],[51,0,SMA_Z],33,1.88
elif mode=='open': eye,aim,span,ratio=[-112,-233,155],[0,0,52],139,1.
elif mode=='board':eye,aim,span,ratio=[-72,-142,211],[-17,0,6.1],68,1.61
elif mode=='usb':eye,aim,span,ratio=[-202,-29,38],[-45,0,9.2],45,1.72
elif mode=='headers':eye,aim,span,ratio=[-67,-170,98],[-12,0,17],83,1.45
else:eye,aim,span,ratio=[113,-205,180],[3,0,12],125,1.70
up=[0,1,0] if mode=='window-aa' else [0,0,1]
scene['sensor']={'type':'orthographic','to_world':T().look_at(origin=eye,target=aim,up=up)@T().scale(span/2),'sampler':{'type':'independent','sample_count':samples},'film':{'type':'hdrfilm','width':Wpx,'height':int(Wpx/ratio),'rfilter':{'type':'gaussian','stddev':.72}}}
scene['ambient']={'type':'constant','radiance':{'type':'rgb','value':[.36,.37,.4]}}
light(-55,-65,130,85,65,2.15)
light(85,90,65,52,65,2.1)
scene['floor']={'type':'rectangle','to_world':T().translate([0,0,-.15])@T().scale(800),'bsdf':paint('d7dbdb',0)}
z=64 if mode=='open' else 0
a=84 if mode=='open' else 0
u=24 if mode=='open' else (8 if mode=='headers' else 0)
if mode.startswith('jig-'):
    import jig
    jig.illustrate(mode,add,paint,metal)
    mi.util.write_bitmap(str(HERE.parent/f'{mode}.png'),mi.render(mi.load_dict(scene)),write_async=False)
    sys.exit(0)
if mode=='support':
    # Left: freestanding saddle. Right: the two locating tabs inside the
    # lower holes of the inverted display. Hide the HMI for this view.
    add('standalone',oled_saddle().translate((-16-DISPLAY_X,8-DISPLAY_Y,-CARD_Z-1.6)),paint('f2f2ea'))
    def under(m):return m.translate((16-DISPLAY_X,-DISPLAY_Y,-GLASS_TOP)).rotate((180,0,0))
    add('glass',under(oled_glass()),paint('090f1e'))
    add('screen',under(oled_pcb()),paint('163b79'))
    for label,color,objects in oled_details():
        if label=='J2 housing':continue
        add(label,[under(m) for m in objects],metal(color) if label in ('Pads','Ends','Rings','Flex pads') else paint(color))
    mi.util.write_bitmap(str(HERE.parent/f'{mode}-{pal}.png'),mi.render(mi.load_dict(scene)),write_async=False)
    sys.exit(0)
if mode=='tie':
    clip=rect(27,4,30,30,0,25)
    add('tray',base()^clip,paint('f2f2ea'))
    add('tie',cable_tie(),paint('242934',.36))
    add('coax',cable()^clip,paint('215dcc'))
    add('boot',side(33.56,SMA_Z,5.36,9.6)^clip,paint('161a20'))
    mi.util.write_bitmap(str(HERE.parent/f'{mode}-{pal}.png'),mi.render(mi.load_dict(scene)),write_async=False)
    sys.exit(0)
if mode=='eva':
    # Two local sections. The receptacle, mated plug and crimp stay fixed.
    # Expose the gap by cutting the board edges back in front of the connector.
    window=rect(IPEX_X+1,IPEX_Y+.4,13.4,6,PCB_Z-.1,10.)
    for lifted in (True,False):
        move=(-IPEX_X-1+(-7.65 if lifted else 7.65),-IPEX_Y,-PCB_Z)
        def closeup(key,m,color,upper=False):
            cut=m^window
            if cut.is_empty():return
            obj=cut.translate(move)
            if upper and lifted:obj=obj.translate((0,0,2.1))
            add(key+str(lifted),obj,metal(color) if color in ('dca54c','b8c1c6','bfc2bc') else paint(color,.55))
        for i,(color,group) in enumerate(devkit().items()):
            for j,m in enumerate(group):
                lo=m.bounding_box()
                if lo[3]>IPEX_X-5.7 and lo[0]<IPEX_X+7.7 and lo[1]<IPEX_Y+3.4:
                    closeup(f'dev{i}-{j}',m,color)
        for key,color,m in pigtail()[:3]:closeup(key,m,color)
        closeup('hmi',upperpcb(),'254da2',True)
        for key,color,m in eva_pad(free=lifted):closeup(key,m,color,True)
    light(-3,-33,12,20,11,1.6)
    mi.util.write_bitmap(str(HERE.parent/f'{mode}-{pal}.png'),mi.render(mi.load_dict(scene)),write_async=False)
    sys.exit(0)
if mode=='guide':
    # Left: insert before mounting the face. Right: longitudinal section.
    for cut in (False,True):
        def place(m,lift=0):
            block=led_slot(22,22,0,28)
            if cut:block=block^rect(LED_X,LED_Y+10,36,20,0,28)
            return (m^block).translate((-LED_X+(20 if cut else -20),6 if cut else -6,lift))
        suffix=str(cut)
        add('wall'+suffix,place(top()),paint(housing('323e50')))
        add('optics'+suffix,place(diffuser(),0 if cut else 16.),paint('78dcef' if cut else 'b3e3f4'))
        add('main'+suffix,place(parts()['pcb']),paint('151a24'))
        add('led'+suffix,place(parts()['rgb']),paint('e1fdff'))
        add('floor'+suffix,place(base()),paint(housing('252932')))
        if cut:
            for k,m in armor().items():
                a0=place(m)
                if a0.volume()>.001:add(k,a0,paint('e5e8ef' if 'white' in k else '1d2433'))
    mi.util.write_bitmap(str(HERE.parent/f'{mode}-{pal}.png'),mi.render(mi.load_dict(scene)),write_async=False)
    sys.exit(0)
if mode=='seat':
    tray=base()
    add('tray',tray-board_seat(),paint(housing('303949')))
    add('seats',board_seat(),paint('178ed9'))
    # No adhesive under the devkit.
    mi.util.write_bitmap(str(HERE.parent/f'{mode}-{pal}.png'),mi.render(mi.load_dict(scene)),write_async=False)
    sys.exit(0)
if mode=='oledback':
    def turn(m):return m.translate((-DISPLAY_X,-DISPLAY_Y,-GLASS_TOP)).rotate((180,0,0))
    add('glass',turn(oled_glass()),paint('090f1e'))
    add('strip',[turn(s) for s in j2_pins()],metal('dbb560'))
    add('pcba',turn(oled_pcb()),paint('153970'))
    for label,color,parts_ in oled_details():
        add(label,[turn(m).translate((0,0,3.8 if label=='Saddle' else 0)) for m in parts_],metal(color) if label in ('Pads','Ends','Rings','Flex pads') else paint(color))
    mi.util.write_bitmap(str(HERE.parent/f'{mode}-{pal}.png'),mi.render(mi.load_dict(scene)),write_async=False)
    sys.exit(0)
if mode=='split':
    # Right-end coupons at identical scale, with the lower part in blue.
    end=rect(36,0,28,50,-1,30)
    for ix in (-1,0,1):
        def place(m,lift=0):
            return m.translate((ix*17.15,ix*51.8,lift))
        add('lid'+str(ix),place(top()^end,18 if ix==-1 else 0),paint(housing('343f51')))
        add('base'+str(ix),place(base()^end),paint('2265cf'))
        if ix==1:
            add('holder',place(saddle()),paint('e42a30'))
            add('rf',place(flange()),metal('dfae4b'))
            add('threads',[place(side(47.36+i*.60,SMA_Z,6.5,.30)) for i in range(9)],metal('eaba57'))
            add('socket',place(side(52.8,SMA_Z,4.64,.09)),paint('f4f4ef'))
            add('hole',place(side(52.89,SMA_Z,1.59,.02)),paint('160e08'))
    im=mi.render(mi.load_dict(scene))
    mi.util.write_bitmap(str(HERE.parent/'SMA-split.png'),im,write_async=False)
    sys.exit(0)
if mode=='lock':
    # Plate pulled back along x from the through-hole flange.
    add('bracket',saddle().translate((-14,0,7)),paint('d92a24'))
    add('sma',flange().translate((-3,0,7)),metal('d8a448'))
    for i in range(11):
        add('thread'+str(i),side(43.1+i*.62,SMA_Z+7,6.51,.31),metal('e0b25a'))
    add('socket',side(49.8,SMA_Z+7,4.75,.09),paint('faf3e5'))
    add('hole',side(49.89,SMA_Z+7,1.65,.08),paint('351d11'))
    add('lower',base()^rect(36,0,28,50,-1,30),paint(housing('232837')))
    add('boot',side(30.53,SMA_Z+7,5.36,7.85),paint('181921'))
    add('wire',side(18,SMA_Z+7,1.13,13),paint('16191b'))
    im=mi.render(mi.load_dict(scene))
    mi.util.write_bitmap(str(HERE.parent/f'{mode}-{pal}.png'),im,write_async=False)
    sys.exit(0)
if mode not in ('board','headers'):
    for label,color,solid in pigtail():
        if label=='Coax' and mode in ('tail','inside','open'):color='198ad7'
        add(label,solid,metal(color) if color in ('dca54c','d9a348') else paint(color))
if mode=='tail':
    mi.util.write_bitmap(str(HERE.parent/f'{mode}-{pal}.png'),mi.render(mi.load_dict(scene)),write_async=False)
    sys.exit(0)
if mode not in ('board','inside','headers'):
    add('body',top(classic=pal==0).translate((0,0,z)),paint(palette[0],.32))
    for k,m in armor().items():
        co={'blue':palette[1],'red':palette[2],'white':'f2f3ef','yellow':palette[2],'graphite':'191e28'}[k.split('-')[1]]
        add(k,m.translate((0,0,a)),paint(co,.32))
    if mode not in ('light','front','stand','right'): add('insert',diffuser().translate((0,0,z+4 if mode=='open' else z)),paint('f0f6fc'))
    # Illustrative cyan in the active LED aperture, not a photometric simulation.
    if mode in ('light','front','stand','right'):
        add('rgbfilm',diffuser().translate((0,0,z)),paint('25e6ff',0))
        for j,t in enumerate(np.linspace(-SLIT_LENGTH/2+.30,SLIT_LENGTH/2-.30,15)):
            xyz=[LED_X-t*math.sin(math.radians(LED_A)),t*math.cos(math.radians(LED_A)),H+z+.58]
            if mode=='stand':
                angle=math.radians(14)
                _,y,b=xyz
                xyz[1:]=[y*math.cos(angle)-b*math.sin(angle),y*math.sin(angle)+b*math.cos(angle)+9.5]
            scene['rgb'+str(j)]={'type':'point','position':xyz,'intensity':{'type':'rgb','value':[.04,.86,1.9]}}
    add('key',cap().translate((0,0,z)),paint(palette[2],.29))
    add('rst',reset_cap().translate((0,0,z)),paint('f1f1e8',.36))
if mode not in ('board','headers'):add('base',base(),paint(housing('171a24'),.44))
if mode not in ('board','headers','tail'):add('tie',cable_tie(),paint('242934',.36))
els=parts()
if mode in ('board','inside','open','headers','usb'):
    for i,(h,objects) in enumerate(devkit().items()):
        add('c'+str(i),objects,metal(h) if h in ('dca54c','b8c1c6','bfc2bc') else paint(h))
else:
    add('port',els['typec']-usb(-46,USB_Z,8.36,2.79,4.8,1.38),metal('b3c3ce'))
    add('contact',rect(-43.1,0,3.4,6.2,USB_Z-.3,.6),paint('1f2233'))
    add('pcb',els['pcb'],paint('151a24'))
if mode=='board':
    mi.util.write_bitmap(str(HERE.parent/f'{mode}-{pal}.png'),mi.render(mi.load_dict(scene)),write_async=False)
    sys.exit(0)
if mode!='headers':add('keeper',saddle(),paint('ef2424'))
if mode in ('inside','open','headers'):
    add('silkC',hmi_ink().translate((0,0,u)),paint('faf9f1'))
add('upper',els['upper'].translate((0,0,u)),paint('16305e'))
for key,color,m in eva_pad(free=u>0):
    add(key,m.translate((0,0,u)),paint(color,.55))
add('switch',els['switch'].translate((0,0,u)),paint('15171d'))
add('reset-body',els['reset'].translate((0,0,u)),paint('161a22'))
add('switch-contacts',[disc(x,y,12.8+u,1.8,.1) for x,y in switch_pins()],metal('dca54c'))
add('switch-leads',[rect(x,y,.7,.30,9.65+u,3.7) for x,y in switch_pins()],metal('bec3ce'))
for i,(x,y) in enumerate([(RX,RY),(BUTTON_X,0)]):
    add('cover'+str(i),rect(x,y,5.8,5.8,16.2+u,.10)-disc(x,y,16.1+u,3.7,.3),metal('d2dae5'))
    add('pegs'+str(i),[disc(x+dx,y+dy,16.30+u,.73,.11,20) for dx in (-2.25,2.25) for dy in (-2.25,2.25)],paint('222530'))
v=9 if mode in ('open','headers') else 0
add('oled-base',oled_pcb().translate((0,0,u+v)),paint('161f30'))
add('glass',oled_glass().translate((0,0,u+v)),paint('080b10',.18))
for label,color,grp in oled_details():
    add('OLED'+label,[m.translate((0,0,u+v)) for m in grp],metal(color) if label in ('Ends','Rings','Pads') else paint(color))
for i in range(4):
    add('label'+str(i),list(lettering(['GND','3V3','SCL','SDA'][i],DISPLAY_X-3.81+2.54*i,DISPLAY_Y+10.14,OLED_BASE+OLED_THICK+.02+u+v,.85)),paint('dadde3'))
    add('disk'+str(i),disc(DISPLAY_X-3.81+2.54*i,DISPLAY_Y+12,OLED_BASE+OLED_THICK+u+v,1.82,.11,32),metal('b9b6aa'))

for i,(x,y) in enumerate(pinxy()):
    add('lead'+str(i),rect(x,y,.64,.64,2.9,10.6),metal('eab535'))
    add('shoulder'+str(i),rect(x,y,2.52,2.54,5.24,2.50,.42),paint('16191c'))
    add('annulus'+str(i),disc(x,y,12.8+u,1.8,.06)-disc(x,y,12.76+u,1,.24),metal('d5bb63'))
    if not u:add('solder'+str(i),M.batch_hull([disc(x,y,12.87,1.64,.01,24),disc(x,y,13.28,.88,.02,24)]),metal('bdbebc'))
for i in range(4):
    add('jpad'+str(i),disc(DISPLAY_X-3.81+i*2.54,12+DISPLAY_Y,12.8+u,1.8,.1),metal('cfaa70'))
    add('oledpin'+str(i),j2_pins()[i].translate((0,0,u+v)),metal('c2c4cb'))
if mode=='headers':
    mi.util.write_bitmap(str(HERE.parent/f'{mode}-{pal}.png'),mi.render(mi.load_dict(scene)),write_async=False)
    sys.exit(0)
if mode=='marked':
    from markings import surfaces
    for key,ink,solid in surfaces():
        add('decal'+key,solid,paint(ink))
if mode in ('front','right','stand','smahex','grille','rear','marked'):
    for label,color,solid in short_antenna():
        add(label,solid,metal(color) if color==ANT_COPPER else paint(color,.36))
if mode!='open':
    data=np.frombuffer((HERE/'screen.raw').read_bytes()[1024:],np.uint8).reshape(8,128)
    points=[]
    for y in range(64):
        for x in range(128):
            border=mode in ('window-aa','window-45') and (x in (0,127) or y in (0,63))
            if border or data[y//8,x] & (1<<(y%8)):
                points.append(rect(DISPLAY_X+(x-63.5)*OLED_PITCH,DISPLAY_Y+(31.5-y)*OLED_PITCH,.163,.163,GLASS_TOP+.004,.001))
    add('face',M.batch_boolean(points,__import__('manifold3d').OpType.Add),paint('dbfeff',0))
if mode=='stand':add('stand',stand(),paint('d3d6db'))
s=mi.load_dict(scene)
im=mi.render(s)
mi.util.write_bitmap(str(HERE.parent/f'{mode}-{pal}.png'),im,write_async=False)
