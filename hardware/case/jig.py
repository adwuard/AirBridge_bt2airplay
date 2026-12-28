"""AB-04 solder fixture. Run in the case environment. All dimensions in mm.
The positive-Y rail is mirrored by rotating the second identical rail on the bed.
The bench nest is stationary. Only the board sandwich is turned over about X.
"""
import model as m
from model import rect, disc, M, CS, np, stl

X = m.PCB_X + m.PCB_L/2
LOW = m.PCB_Z + 1.6
GAP = m.CARD_Z - LOW
STACK = m.CARD_Z + 1.6 - m.PCB_Z
NEST_H = 8.6
TACK = (4, 17)
# Keep the tips beyond the 19-way carrier. Do not use header body height as datum.
OPENING = 48.86
FINGER = 2.16
RELIEF = .95   # upper step clears SW2's outside solder fillet on either rail
END = OPENING/2 + FINGER
TOE = 10.34
STROKE = 9.
assert np.allclose((X,GAP,STACK),(-17.10,6.,9.2))


def gauge(height=GAP):
    # The ears carry the load. The centre of the beam stays away from the iron.
    a = rect(0,19.25,2*END,5.50,0,height,1.12)
    for sign in (-1,1):
        x=sign*(END-FINGER/2)
        a+=rect(x,(TOE+18)/2,FINGER,18-TOE,0,3.,.30)
        a+=rect(x-sign*RELIEF/2,(TOE+18)/2,FINGER-RELIEF,18-TOE,2.8,height-2.8,.26)
        # Short depth stops key off the lower header body. No overhangs.
        a+=rect(sign*16.5,15.97,4.0,3.66,0,2.00,.48)
    # Thumb tab with a through arrow showing the release direction.
    a+=rect(0,22.3,19,8.6,0,height,2.)
    arrow=[(-1.1,18.1),(1.1,18.1),(1.1,21.55),(3.5,21.55),
           (0,25.0),(-3.5,21.55),(-1.1,21.55)]
    a-=CS([arrow]).extrude(height+2).translate((0,0,-1))
    for s in (-1,1):
        for x in (12.6,16.75,20.9):
            a-=rect(s*x,19.35,1.90,2.50,-1,height+2,.85)
    return a


def rails(stroke=0.,height=GAP):
    return [gauge(height).rotate((0,0,angle)).translate((X,s*stroke,LOW))
            for s,angle in ((1,0),(-1,180))]


def nest():
    # Printed flat. Spring-free open frame with no roof over the pins or coax.
    # USB-left datum at X=-44. Both orientations use the same four edge lands.
    frame=rect(-17.7,0,59.6,36.8,0,2.,2.6)-rect(-17.7,0,50.0,29.2,-1,4.,2.0)
    for s in (-1,1):
        for xp,w in [(-42.60,2.10),(8.10,1.40)]:
            # Extend the narrow columns on the bed and run ribs outward.
            frame+=rect(xp,s*11.6,6.8,11.8,0,2.,1.)
            frame+=rect(xp,s*12.38,w,8.8,1.8,NEST_H-1.8,.35)
            frame+=rect(xp,s*16.85,6.6,2.8,1.8,NEST_H-1.8+1.,.52)
        # Stop at the PCB end on either side of the projecting USB connector.
        frame+=rect(-45.65,s*11.8,3.3,8.,1.85,NEST_H-1.85+1.,.42)
    return frame


def on_bench(part, flipped=False):
    if flipped:
        return part.rotate((180,0,0)).translate((0,0,NEST_H+m.CARD_Z+1.6))
    return part.translate((0,0,NEST_H-m.PCB_Z))


def verify():
    p=m.parts()
    obstacles={k:p[k] for k in ('pcb','module','ufl','battery','en','boot','rgb',
                               'typec','upper','rails','switch','reset')}
    obstacles.update(j2=m.j2_body(),coax=m.cable(),**{'J2 stems':sum(m.j2_pins(),M())})
    obstacles['EVA']=sum((part for _,_,part in m.eva_pad(free=True)),M())
    for label,z,h in [('top joints',12.80,1.35),('bottom joints',2.25,1.35)]:
        obstacles[label]=sum((disc(x,y,z,2.40,h,32) for x,y in m.pinxy()),M())
    obstacles['switch leads']=sum((disc(x,y,8.9,2.4,2.3,32) for x,y in m.switch_pins()),M())
    def clear(a,b,*tag):
        if (a^b).volume()>1e-6: raise ValueError(tag)
    base=nest()
    gs=rails()
    def contacts(a,b):
        return round((a^b).volume()/.02,2)
    for flipped in (False,True):
        for name,solid in obstacles.items():
            # Tail is loose on the bench. Only the first section passes between boards.
            clear(on_bench(solid,flipped),base,'bench',name,flipped)
        bearing=on_bench(p['upper' if flipped else 'pcb'],flipped).translate((0,0,-.02))
        for x in (-42.60,8.10):
            for s in (-1,1):
                land=base^rect(x,s*11.6,2.20,8,0,NEST_H)
                assert contacts(land,bearing)>3.0,(x,s,flipped)
    for g in gs:
        # The reference board geometry omits pad height. Check the separate
        # illustrative plated-ring case too, with the rail on top of the ring.
        for sign in (-1,1):
            for dx in (1.88,m.PCB_L-1.88):
                x,y=m.PCB_X+dx,sign*12.47
                ring=disc(x,y,LOW,2.82,.055)-disc(x,y,LOW-.02,2.,.10)
                clear(g.translate((0,0,.055)),ring,'corner ring')
                if np.sign(g.bounding_box()[1])==sign:
                    assert (g^ring).volume()>.01
        for x in (X-END+FINGER/2,X+END-FINGER/2):
            end=g^rect(x,0,FINGER+.1,36,0,15)
            a=contacts(end,p['pcb'].translate((0,0,.02)))
            b=contacts(end,p['upper'].translate((0,0,-.02)))
            assert a>2.0 and b>4.0,(x,a,b)
            print('Contact areas at',round(x,2),a,b,'mm2')
    # Continuous withdrawal test. The swept volume of each rail is bounded
    # by separate full-height prong and beam boxes, and two low stop boxes.
    for s in (-1,1):
        sweep=rect(X,s*(16.5+35.6)/2,END*2,35.6-16.5,LOW,GAP)
        for t in (-1,1):
            sweep+=rect(X+t*(END-FINGER/2),s*(TOE+27)/2,FINGER,27-TOE,LOW,3.)
            sweep+=rect(X+t*(END-(FINGER+RELIEF)/2),s*(TOE+27)/2,FINGER-RELIEF,27-TOE,LOW,GAP)
            sweep+=rect(X+t*16.50,s*20.57,4.,12.86,LOW,2.)
        for name,solid in obstacles.items():
            clear(sweep,solid,'withdrawal',s,name)
            for dx in (-.29,.29):
                clear(sweep.translate((dx,0,0)),solid,'offset',s,dx,name)
        for flipped in (False,True):
            clear(on_bench(sweep,flipped),base,'withdrawal vs bench',s,flipped)
        for d in np.linspace(0,STROKE,10):
            item=gs[0 if s==1 else 1].translate((0,s*d,0))
            assert (item-sweep).volume()<1e-6
        assert TOE+STROKE>15
    # Parts on the underside of the HMI must not catch when dropping over the pins.
    for name in ('upper','switch','reset','switch leads','J2 stems','EVA'):
        for z in np.arange(0,5.01,.5):
            for rail in gs:clear(obstacles[name].translate((0,0,z)),rail,name,z)
    print('Both faces seated, four corners supported, 9 mm outward removal clear')
    print('If corner pads stand 0.055 above FR4, 6.000 rail gives 6.055 effective gap')
    print('Carrier side play',round((OPENING-19*2.54)/2,3),'mm. Headroom below land',NEST_H-2.)
    print('Nominal tack points',[(i,round(m.pinxy()[i-1][0],2)) for i in TACK])


if __name__=='__main__':
    verify()
    stl('30-side-gauge.stl',gauge().translate((0,-(TOE+26.6)/2,0)))
    stl('31-solder-nest.stl',nest().translate((17.7,0,0)))



def illustrate(mode,add,paint,metal):
    from electronics import devkit, pigtail
    flip=mode=='jig-flip'
    opened=mode=='jig-load'
    def put(name,solid,color,upper=False,shiny=False):
        def placed(item):
            if upper and opened:item=item.translate((0,0,13))
            return on_bench(item,flip)
        obj=[placed(x) for x in solid] if isinstance(solid,list) else placed(solid)
        add(name,obj,metal(color) if shiny else paint(color))
    add('nest',nest(),paint('344862'))
    for i,g in enumerate(rails()):
        shift=-9.0 if opened and i==1 else 0.
        put('rail'+str(i),g.translate((0,shift,0)),'ff7325')
    for i,(color,items) in enumerate(devkit().items()):
        put('dev'+str(i),items,color,False,color in ('b8c1c6','dca54c'))
    for name,col,obj in pigtail():
        if name.startswith('IPEX'):put(name,obj,col,False,col=='dca54c')
    put('loose-coax',m.side(8.55,8.15,1.13,27.).translate((0,-6.84,0)),'17559a')
    put('upper',m.upperpcb(),'184388',True)
    for name,color,part in m.eva_pad(free=opened):
        put(name,part,color,True)
    put('legend',m.hmi_ink(),'faf9f0',True)
    put('J2',m.j2_body(),'161a22',True)
    put('J2-pins',m.j2_pins(),'dca54c',True,True)
    for i,(x,y) in enumerate(((m.BUTTON_X,0),(m.RX,m.RY))):
        put('sw'+str(i),m.b3f(x,y),'14161d',True)
        put('lid'+str(i),rect(x,y,5.8,5.8,16.2,.1)-disc(x,y,16.1,3.7,.3),'c6ced4',True,True)
    put('contacts',[rect(x,y,.7,.3,9.65,3.7) for x,y in m.switch_pins()],'b8c1c6',True,True)
    for i,(x,y) in enumerate(m.pinxy()):
        put('needle'+str(i),rect(x,y,.64,.64,2.65,11.25),'eeb650',False,True)
        put('spacer'+str(i),rect(x,y,2.52,2.54,5.24,2.50,.42),'21222a')
        put('hpad'+str(i),disc(x,y,12.8,1.8,.06)-disc(x,y,12.78,1,.2),'d5bb63',True,True)
        put('mpad'+str(i),disc(x,y,3.54,1.8,.06)-disc(x,y,3.52,1,.2),'d5bb63',False,True)
        if not opened and i%19+1 in TACK:
            z=3.42 if flip else 12.94
            ring=disc(x,y,z,4.45,.12)-disc(x,y,z-.1,3.21,.4)
            add('tack'+str(i),on_bench(ring,flip),paint('ff521a',0))
