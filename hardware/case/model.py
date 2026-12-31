"""AirBridge • AB-04. All dimensions mm. X goes from USB-C to SMA."""
from pathlib import Path
from ab04_paths import PARTS, part_dir
import struct
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'pcb'))
from hmi_shape import RESET_X, RESET_Y, outline_points, vias
import numpy as np
from manifold3d import Manifold as M, CrossSection as CS, Error, JoinType
HERE=Path(__file__).resolve().parent
W,D,H=94.,40.,20.4
WALL,TOP,SEAM=2.2,1.6,1.8
PCB_X,PCB_Z=-44.0,3.6 # left PCB edge and underside
PCB_W,PCB_L=27.94,53.80
CARD_X,CARD_Z=-1.5,11.2
DISPLAY_X,DISPLAY_Y=CARD_X-4.5,-2.54
RX,RY=PCB_X+RESET_X,RESET_Y-15
RESET_D=5.4
RADIAL_GAP=.20
def reset_reveal():
    return M.batch_hull([disc(RX,RY,z,d,.02) for z,d in
        [(H-.4,RESET_D),(H+1.62,RESET_D)]])
def reset_cap(clearance=.2,radial=RADIAL_GAP):
    stem=RESET_D-2*radial
    # Same actuator as SW1. A small captured cap sits .2 below the face at its upper stop.
    z=CARD_Z+1.6+4.3+clearance
    return disc(RX,RY,z,6.7,H-TOP-z)+M.batch_hull([
        disc(RX,RY,z0,d,.01) for z0,d in [(H-TOP-.2,stem),(H+1.29,stem),(H+1.39,stem-.2)]])
def b3f(x,y):
    return rect(x,y,6,6,12.8,3.4)+disc(x,y,16.2,3.5,.9)
def switch_pins():
    return [(x+dx,y+dy) for x,y in ((BUTTON_X,0),(RX,RY))
            for dx in (-3.25,3.25) for dy in (-2.25,2.25)]
BUTTON_X,BUTTON_D=CARD_X+16.5,9.8
# USB reference frames in assembly coordinates. Metal face is recessed
# 1.35 mm from the case. Keep cable rubber and jack clearances independent.
USB_Z,USB_FACE=7.,-45.65
JACK_W,JACK_H,JACK_R=8.95,3.30,1.45
PLUG_W,PLUG_H,PLUG_R=15.,7.6,2.
JACK_GAP,PLUG_GAP=.30,.30
USB_W,USB_H,USB_R=PLUG_W+2*PLUG_GAP,PLUG_H+2*PLUG_GAP,PLUG_R+PLUG_GAP
USB_STEP=USB_FACE+.22
USB_CHAMFER,USB_SEAM,USB_TAB=.30,.20,18.8
SMA_Z,SMA_D=10.2,6.9
# Split the antenna wall at the connector axis. The lower tongue closes
# the downward slot without trapping a prewired bulkhead in the lid.
SMA_SLOT,SMA_SIDE_GAP,SMA_SEAM=10.4,.20,.24
SMA_TONGUE=SMA_SLOT-2*SMA_SIDE_GAP
SMA_FACE_GAP=.12
# Maixun A/B SMA-KF, through holes. Never use the M2 tapped variant.
F_WIDTH,F_HEIGHT,F_PITCH,F_HOLE,F_THICK=16.,5.5,12.,2.5,1.6
F_FACE=47.-WALL
F_BACK=F_FACE-F_THICK
F_KEY=F_BACK-2.

GLASS_W,GLASS_D=25.6,16.
OLED_PITCH=.17
AA_W,AA_D=128*OLED_PITCH,64*OLED_PITCH
VIEW_W,VIEW_D,VIEW_R=23.20,12.40,.80
RIM_Z=H-1.20
CLIP_X=(-31.,28.)
OUTLINE=[(-47,-16.5),(-39,-20),(39,-20),(47,-12),(47,12),(39,20),(-38,20),(-47,16.5)]
def rect(x,y,w,d,z,h,r=0):
    if not r:return M.cube((w,d,h)).translate((x-w/2,y-d/2,z))
    return CS.square((w-2*r,d-2*r),center=True).offset(r,quality=72).extrude(h).translate((x,y,z))
def disc(x,y,z,d,h,n=96):
    return M.cylinder(h,d/2,quality=n).translate((x,y,z))
def side(x,z,d,l,n=96):
    return disc(0,0,0,d,l,n).rotate((0,90,0)).translate((x,0,z))
def outline(p,inset=0):
    return CS.hull_points(np.array(p,dtype='d')).offset(-inset,JoinType.Miter)
def skin(p,levels):
    return M.batch_hull([outline(p,s).extrude(.01).translate((0,0,z)) for z,s in levels])
def panel(p,h,b=.45,z=H):
    return skin(p,[(z,0),(z+h-b,0),(z+h-.01,b)])
def slot(x,y,w,d,rot):
    return rect(0,0,w,d,H-.5,5).rotate((0,0,rot)).translate((x,y,0))
# Port centered over the Waveshare RGB indicator, 9.15 mm from the PCB end.
# Keep light from the charge and power indicators outside the short opaque collar.
LED_X, LED_Y, LED_A = PCB_X+9.15, 0., -24
SLIT_LENGTH = 9.20
GUIDE_LENGTH = SLIT_LENGTH + .80  # cover the full projection of the chamfer
GUIDE_SEAT = GUIDE_LENGTH + 1.20
GUIDE_BOTTOM = 6.80
def led_slot(w,d,z,h):
    return rect(0,0,w,d,z,h).rotate((0,0,LED_A)).translate((LED_X,LED_Y,0))
def light_profile(width,length,limit,z,h):
    # Clip |x|+|y| in local coordinates to keep a web at both service holes.
    x,y=width/2,length/2
    p=[(s*a,t*b) for s in (-1,1) for t in (-1,1)
       for a,b in [(x,limit-x),(limit-y,y)]]
    return outline(p).extrude(h).rotate((0,0,LED_A)).translate((LED_X,LED_Y,z))
def led_port():
    return light_profile(2.60,GUIDE_LENGTH+.50,6.05,8.,15.)
def light_well():
    # Constant-section baffle. Keep the EN and BOOT access paths clear.
    return light_profile(4.80,GUIDE_LENGTH+2.50,7.20,9.45,9.6)-led_port()
def diffuser():
    # Print flange down. Taper near the switches, keeping the top full length.
    flange=light_profile(4.60,GUIDE_SEAT,6.50,H-.8,.60)
    stem=light_profile(2.10,GUIDE_LENGTH,5.70,10.8,H-.8-10.8+.01)
    tip=M.batch_hull([led_slot(2.10,7.20,GUIDE_BOTTOM,.01),
                      light_profile(2.10,GUIDE_LENGTH,5.70,10.8,.02)])
    return flange+stem+tip
def armor():
    p={}
    p['03-blue-key']=panel([(4.3,-8),(7,-14),(18,-14),(23.5,-8),(23.5,8),(17,14),(7,14),(4.3,8)],1.65,.48)
    p['03-blue-key']-=disc(BUTTON_X-4,0,H-1,BUTTON_D,5)
    for i in range(3): p['03-blue-key']-=slot(20,-3+i*3,3.95,1.15,32)
    p['04-blue-spine']=panel([(-25,12.2),(-24,10.7),(-1,10.7),(4.5,16.7),(-24,16.7)],1.75,.5)
    p['05-white-wing']=panel([(-43.6,-9.2),(-37,-16.3),(-27,-16.3),(-21.2,-9.8),
        (-21.2,9.8),(-27,16.3),(-36.5,16.3),(-43.6,9.2)],1.8,.65)
    for i in range(5): p['05-white-wing']-=slot(LED_X+(i-1)*2.85,LED_Y,1.35,SLIT_LENGTH if i==1 else 11-abs(2-i)*1.8,LED_A)
    p['06-white-chin']=panel([(-25,-12.2),(-24,-10.7),(-1,-10.7),(4.5,-16.7),(-24,-16.7)],1.55,.4)
    for i in range(3): p['06-white-chin']-=slot(-21.25+i*2.4,-13.65,1.15,3.3,-25)
    # Through-cut LINK stencil, backlit visually by the dark housing.
    for x in (-12.65,-9.35,-7.5,-5.32,-3.48):
        p['06-white-chin']-=slot(x,-13.7,.8,3.45,0)
    for x,y,w,h,r in [(-11.93,-15.04,2.22,.77,0),(-6.41,-13.7,.79,3.74,35),
                        (-2.42,-12.94,.81,2.54,-48),(-2.42,-14.46,.81,2.54,48)]:
        p['06-white-chin']-=slot(x,y,w,h,r)
    p['07-red-flank']=panel([(24.5,-14.8),(30,-8),(35.5,-8),(42.6,-11),(36.8,-16.55),(26,-16.55)],1.7)
    p['08-white-tip']=panel([(29,-6.7),(34.8,-6.7),(43.8,-6.4),(43.8,8.8),
                              (36.7,16.55),(29,16.55),(29,12.7),(29,8.9)],1.65)
    for y in (-2.2,.65,3.5):p['08-white-tip']-=slot(35.6,y,10,1.26,0)
    p['09-red-tag']=panel([(-37.5,9),(-35,12.3),(-30,12.3),(-32.5,9)],.85,.22,H+1.8)
    p['10-red-tag']=panel([(30.6,10),(32.1,13.4),(37,13.4),(35,10)],.95,.25,H+1.65)
    p['11-white-tag']=panel([(-23,12.5),(-20.5,15),(-10,15),(-12.5,12.5)],.9,.2,H+1.75)
    for name in ('03-blue-key','04-blue-spine','06-white-chin','11-white-tag'):
        p[name]=p[name].translate((4,0,0))
    p['06-white-chin']=p['06-white-chin'].translate((0,16.7,0)).scale((1,.65,1)).translate((0,-16.7,0))
    p['04-blue-spine']=p['04-blue-spine'].translate((0,16.7*-1,0)).scale((1,1.34,1)).translate((0,16.7,0))
    # A continuous 0.8 mm backer ties all colours together. Six top Z levels.
    zmap={3:(0,1.65,.8,1.6),4:(0,1.75,.8,1.8),5:(0,1.8,.8,1.8),
          6:(0,1.55,.8,1.6),7:(0,1.7,.8,1.8),8:(0,1.65,.8,1.8),
          9:(1.8,.85,1.8,2.2),10:(1.65,.95,1.8,2.2),11:(1.75,.9,1.8,2.2)}
    for name,m in p.items():
        z,h,low,high=zmap[int(name[:2])]
        p[name]=m.translate((0,0,-H-z)).scale((1,1,(high-low)/h)).translate((0,0,H+low))
    # Only the illuminated slit. The original cut is 1.35 x 9.20.
    # Widen by 0.40 on each side across the last two 0.20 mm layers.
    p['05-white-wing']-=M.batch_hull([led_slot(1.15,SLIT_LENGTH-.20,H+1.30,.01),
                                      led_slot(2.35,SLIT_LENGTH+1.,H+1.9,.01)])
    carrier=outline(OUTLINE,2.55).extrude(.8).translate((0,0,H))
    carrier-=disc(BUTTON_X,0,H-1,BUTTON_D,4)
    carrier-=rect(DISPLAY_X,DISPLAY_Y,28.5,19.7,H-1,4,2)
    p['03-blue-key']-=reset_reveal()
    p['02-graphite-backer']=carrier-reset_reveal()-led_slot(1.95,SLIT_LENGTH+.60,H-.3,1.4)
    return p
def faceplate():
    # Boolean union for a single material; multi-material regions share faces.
    a=M()
    for part in armor().values(): a+=part
    return a
def cap(clearance=.2,radial=RADIAL_GAP):
    stem=BUTTON_D-2*radial
    # Loose captive plunger, brim down for printing. 4.3 mm Omron B3F-1000.
    z=CARD_Z+1.6+4.3+clearance
    crown=H+2.45
    return disc(BUTTON_X,0,z,11.4,H-TOP-z)+M.batch_hull([
        disc(BUTTON_X,0,height,diam,.01) for height,diam in
        [(H-TOP-.2,stem),(crown-.22,stem),(crown,stem-.44)]])
def usb(x,z,w,h,length,r):
    return rect(0,0,h,w,0,length,r).rotate((0,90,0)).translate((x,0,z))
def receptacle():
    return usb(USB_FACE,USB_Z,JACK_W,JACK_H,6.2,JACK_R)
def plug_body():
    return usb(USB_FACE-10.35,USB_Z,PLUG_W,PLUG_H,10.3,PLUG_R)
def port():
    # One cutter for both halves. Constant normal gap even around corners.
    x=-W/2
    c=USB_CHAMFER
    lead=M.batch_hull([usb(x-.1,USB_Z,USB_W+2*c,USB_H+2*c,.1,USB_R+c),
                       usb(x+c,USB_Z,USB_W,USB_H,.01,USB_R)])
    pocket=usb(x+c-.005,USB_Z,USB_W,USB_H,USB_STEP-x-c+.005,USB_R)
    throat=usb(USB_STEP-.1,USB_Z,JACK_W+2*JACK_GAP,JACK_H+2*JACK_GAP,
               2.5,JACK_R+JACK_GAP)
    return lead+pocket+throat
def usb_land(upper):
    # Back the close-fitting lip to X=-44.35, 0.35 clear of the PCB.
    # Ramp the back face out from the wall in each half's print direction.
    z=USB_Z+(USB_SEAM/2 if upper else -USB_SEAM/2)
    s=1 if upper else -1
    def band(height,end):
        return rect((-45.2+end)/2,0,end+45.2,14.4,height,.01)
    return M.batch_hull([band(z-(.01 if not upper else 0),-44.35),
                         band(USB_Z+s*4.65,-44.35),
                         band(USB_Z+s*5.25,-44.91)])
def sma_port():
    # Cut both halves with the very same bore, collar recess and lead-in.
    chamfer=M.batch_hull([side(46.46,SMA_Z,12.4,.01),side(47.03,SMA_Z,13.54,.01)])
    return side(42,SMA_Z,SMA_D,8)+side(46,SMA_Z,12.4,3)+chamfer
def sma_tongue():
    x=F_FACE+SMA_FACE_GAP
    high=SMA_Z-SMA_SEAM/2
    # Continue the outside bevel at the parting line, with overlap at the root.
    stock=skin(OUTLINE,[(SEAM-.12,1.03),(SEAM+1,0),(high-.01,0)])
    return (stock ^ rect(x+1.5,0,3,SMA_TONGUE,1.5,high)) - sma_port()
def latch(x,s):
    y=D/2-WALL-.35
    stem=rect(x,y-.675,8,1.35,SEAM-.15,14.2)
    root=M.batch_hull([rect(x,y-1.05,8,2.1,SEAM-.1,.2),
                       rect(x,y-.675,8,1.35,SEAM+1.5,.1)])
    nose=M.batch_hull([rect(x,y-.6,8,1,z,.12) for z in (14.05,17.52)]+
                      [rect(x,y+.39,8,1.06,z,.12) for z in (14.97,15.57)])
    a=stem+root+nose
    return a if s==1 else a.mirror((0,1,0))
# The face of each stop is dimensioned from the actual board outline.
STOP_X,STOP_Y,STOP_Z=.18,.18,.15
def board_seat():
    pads=M()
    for s in (-1,1):
        for x in (-33,-6):
            pads+=rect(x,s*9.15,5.5,2.25,SEAM-.1,PCB_Z-SEAM+.1,.35)
        for x in (-20,-4):
            pads+=rect(x,s*(PCB_W/2+STOP_Y+.8),6,1.6,SEAM-.1,5.36-SEAM+.1,.28)
        # Front shoulders bear against bare PCB, outside the USB receptacle.
        pads+=rect(PCB_X-STOP_X-.72,s*8.92,1.44,2.86,SEAM-.1,5.18-SEAM+.1,.24)
        pads+=rect(PCB_X+PCB_L+STOP_X+.80,s*9.15,1.6,3.8,SEAM-.1,5.18-SEAM+.1,.24)
    # Taper only the entry 0.4 mm of the eight stops, preserving the seating faces.
    for s in (-1,1):
        pads-=M.batch_hull([rect(-12,s*(PCB_W/2+STOP_Y-1.0+offset),30,2.,z,.01)
                           for z,offset in ((4.95,0),(5.55,.60))])
    for x,s in ((PCB_X-STOP_X,-1),(PCB_X+PCB_L+STOP_X,1)):
        pads-=M.batch_hull([rect(x+s*(offset-.8),0,1.6,24,z,.01)
                           for z,offset in ((4.77,0),(5.37,.60))])
    return pads
def hold_downs():
    # Limit lift through the soldered HMI rails, not the screen or connector.
    z=CARD_Z+1.6+STOP_Z
    solid=M()
    for sign in (-1,1):
        solid+=rect(-42.38,sign*12.48,1.84,2.86,z,H-TOP-z+.2,.25)
    for x,y,w in [(19.48,9.8,2.4),(15,-11.6,4.8)]:
        solid+=rect(x,y,w,4.3,z,H-TOP-z+.2,.26)
    return solid
# Side elevation coordinates are (X,Z). Cut towards the outside from the
# floor of each recess so the retaining faces inside the 2.2 mm wall stay put.
VENT_PITCH, VENT_WIDTH = 2.95, 1.52
GROOVE_DEPTH = .56

def vent_profiles(rear=False):
    # (X,Z) in the assembly frame. The front bank follows the LED slit.
    # On the back the main bank is higher, with a separate three-slot port.
    start, z, count, height, lean = ((-4.8,10.9,7,8.,-14) if rear
                                    else (-17.2,9.7,8,8.3,-LED_A))
    slope = np.tan(np.radians(lean))
    for i in range(count):
        x = start + i*VENT_PITCH
        yield CS.hull_points(np.array([
            (x + slope*dz + dx, z + dz)
            for dx in (-VENT_WIDTH/2,VENT_WIDTH/2)
            for dz in (-height/2,height/2)]))
    if rear:
        for i in range(3):
            yield CS.square((3.8,1.5),center=True).translate((-16.7,7.+2.9*i))

def pocket(points, depth=.65, bevel=.22):
    # A flat floor with a sloping rim. Points describe a convex floor.
    face = CS.hull_points(np.array(points,dtype='d'))
    rim = face.offset(bevel+.03,JoinType.Miter)
    return M.batch_hull([face.extrude(.02).translate((0,0,-depth)),
                         rim.extrude(.01).translate((0,0,.03))])

def channel(points, width=.72):
    # Scribed joints terminate at the edge of a panel or at another joint.
    tool = M()
    for a,b in zip(points,points[1:]):
        tool += M.batch_hull([
            disc(x,y,z,w,.01,12)
            for x,y in (a,b)
            for z,w in ((-GROOVE_DEPTH,width-.25),(.03,width+.04))])
    return tool

def intake(rear):
    profiles = list(vent_profiles(rear))
    tool = M()
    # One recessed surround per bank, with a chamfer matching the top trim.
    banks = [profiles[:7],profiles[7:]] if rear else [profiles]
    for bank in banks:
        frame = CS.batch_hull(bank).offset(.72,JoinType.Miter)
        tool += M.batch_hull([frame.extrude(.02).translate((0,0,-.46)),
                              frame.offset(.48,JoinType.Miter).extrude(.01).translate((0,0,.03))])
    for vent in profiles:
        tool += vent.extrude(WALL+.2).translate((0,0,-WALL-.2))
        tool += M.batch_hull([vent.extrude(.02).translate((0,0,-.62)),
                              vent.offset(.20,JoinType.Miter).extrude(.01).translate((0,0,-.40))])
    return tool

def access_disc(x,z):
    # An inset circular cap with a single driver slot, not a fastener.
    ring = CS.circle(2.32,48) - CS.circle(1.55,48)
    slot = CS.square((1.5,.68),center=True).rotate(30)
    return (ring+slot).extrude(.91).translate((x,z,-.81))

def step_down(contour):
    # Recess the lower plate inside the joint, without adding another part.
    face = CS([contour])
    assert face.area()>1
    return face.extrude(.40).translate((0,0,-.30))

def unit_number():
    # AB-04. Angular numerals with 0.8 mm strokes for the 0.4 mm nozzle.
    def oblique(profile):
        return CS([[(x+z*.13,z) for x,z in profile]])
    zero = oblique([(0,.6),(.6,0),(2.3,0),(2.9,.6),(2.9,3.6),(2.3,4.2),(.6,4.2),(0,3.6)])
    zero -= oblique([(.85,.8),(2.05,.8),(2.05,3.4),(.85,3.4)])
    four = oblique([(3.55,.95),(3.55,1.78),(4.65,4.2),(5.55,4.2),
                    (4.45,1.78),(5.52,1.78),(5.52,2.6),(6.35,2.6),
                    (6.35,1.78),(7.,1.78),(7.,.95),(6.35,.95),
                    (6.35,0),(5.52,0),(5.52,.95)][::-1])
    assert four.area()>4.
    return (zero+four).extrude(.6).translate((14.9,12.3,-.50))

def front_panels():
    left = channel([(-22.9,19.),(-26.,12.3),(-26.,8.1),(-24.1,6.2),(-24.1,1.6)])
    left += channel([(-40,12.3),(-26.,12.3)])
    left += step_down([(-40,1.4),(-24.1,1.4),(-24.1,6.2),(-26,8.1),(-26,12.3),(-40,12.3)])
    left += access_disc(-32.6,8.)
    left += pocket([(-21.9,15.6),(-18.7,15.6),(-19.6,16.6),(-21.9,16.6)],.65,.14)
    # A broad, clean shoulder above a shallow stepped lower plate.
    right = channel([(14.1,19.),(10.6,11.5),(10.6,8.2),(7.3,4.9),(7.3,1.5)])
    right += channel([(10.6,10.5),(18.6,10.5),(21.3,7.8),(32.1,7.8),
                      (35.2,4.7),(40.,4.7)])
    right += step_down([(7.3,1.4),(40,1.4),(40,4.7),(35.2,4.7),(32.1,7.8),
                        (21.3,7.8),(18.6,10.5),(10.6,10.5),(10.6,8.2),(7.3,4.9)])
    right += pocket([(23.9,10.4),(31.7,10.4),(33.2,11.9),(25.4,11.9)],.90,.25)
    right += pocket([(11.9,4.4),(15.8,4.4),(17.1,5.7),(13.2,5.7)],.86,.16)
    right += pocket([(17.6,4.4),(19.,4.4),(20.3,5.7),(18.9,5.7)],.86,.16)
    return left + right + unit_number()

def rear_panels():
    a = channel([(-24.3,19),(-24.3,14.1),(-22.2,12.),(-22.2,5.4),(-18.2,1.4)])
    a += channel([(-40.,7.5),(-31.4,7.5),(-28.2,10.7),(-22.2,10.7)])
    a += pocket([(-36.6,9.9),(-33.1,9.9),(-31.4,11.6),(-36.6,11.6)],.8)
    a += channel([(-10.9,1.6),(-10.9,9.3),(-9.6,12.3),(-9.6,19.)])
    a += channel([(15.4,19.),(17.8,13.9),(17.8,8.3),(24.6,1.5)])
    a += channel([(17.8,11.8),(25.9,11.8),(27.9,9.8),(40,9.8)])
    a += step_down([(24.6,1.5),(40.,1.5),(40.,9.8),(27.9,9.8),(25.9,11.8),
                    (17.8,11.8),(17.8,8.3)])
    a += access_disc(31.4,6.1)
    for x in (21.7,24.6):
        a += pocket([(x,8.5),(x+1.1,8.5),(x+1.1,9.6),(x,9.6)],.84,.14)
    return a

def side_details(rear=False):
    tools = intake(rear) + (rear_panels() if rear else front_panels())
    wall = tools.rotate((90,0,0)).translate((0,-D/2,0))
    return wall.mirror((0,1,0)) if rear else wall

def usb_trim():
    seam = channel([(-17.5,13.4),(-5.4,13.4),(-3.2,15.6),(-3.2,19.)])
    seam += channel([(10.8,1.8),(10.8,9.8),(13.6,12.6),(17.5,12.6)])
    for x in (4.,6.5):
        seam += pocket([(x,14.),(x+.9,14.),(x+1.8,16.),(x+.9,16.)],.68,.15)
    return seam.rotate((90,0,-90)).translate((-W/2,0,0))

def latch_pocket(x, s):
    return M.batch_hull([rect(x,s*(D/2-WALL-.1),9.05,w,z,.08)
                         for z,w in [(14.05,.25),(14.97,2.12),(15.88,2.12),(16.99,.25)]])

def check_side_details(lid):
    assert usb_trim().min_gap(port(),2.) > 1.10
    assert len(unit_number().decompose())==2
    for s in (-1,1):
        rear = s > 0
        cuts = side_details(rear)
        gaps = [cuts.min_gap(latch_pocket(x,s),3.) for x in CLIP_X]
        assert min(gaps)>1.10, gaps
        vents = list(vent_profiles(rear))
        assert len(vents)==(10 if rear else 8)
        # Measure the webs and openings below the recess and the lip bevel.
        for profile in vents:
            hole = profile.extrude(WALL+.4).rotate((90,0,0))
            assert (lid ^ hole.translate((0,s*(D-WALL)/2+WALL/2+.2,0))).volume() < 1e-6
        prisms = [v.extrude(1.) for v in vents]
        web = min(a.min_gap(b,3.) for i,a in enumerate(prisms) for b in prisms[i+1:])
        assert web>1.25, web
        band = rect(0,s*(D/2-1.50),44,.90,4.,12.)
        area = sum(v.area() for v in vents)
        assert abs((band-lid).volume()-.90*area) < 1e-4
        print('Rear' if rear else 'Front',len(vents),'clear area mm2',round(area,2),
              'web mm',round(web,2),'pocket clearance',min(gaps))

def oled_opening():
    # R0.32 blends the straight throat into a 45 degree flare. Loft adjacent
    # rings only: a single hull would cut across the radius and widen the throat.
    z0,r=RIM_Z,.32
    profiles=[(H-4,0)]
    for theta in np.linspace(0,np.pi/4,7):
        profiles.append((z0+r*np.sin(theta),r*(1-np.cos(theta))))
    z,s=profiles[-1]
    profiles.append((H+.1,s+H+.1-z))
    # Index matching vertices on the rings to avoid coincident boolean seams.
    from manifold3d import Mesh64
    points,faces=[],[]
    for z,s in profiles:
        for i,(sx,sy) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
            for angle in np.linspace(i*np.pi/2,(i+1)*np.pi/2,19):
                points.append((DISPLAY_X+sx*(VIEW_W/2-VIEW_R)+(VIEW_R+s)*np.cos(angle),
                               DISPLAY_Y+sy*(VIEW_D/2-VIEW_R)+(VIEW_R+s)*np.sin(angle),z))
    n=len(points)//len(profiles)
    last=len(points)-n
    for i in range(1,n-1):
        faces.extend([(0,i+1,i),(last,last+i,last+i+1)])
    for base in range(0,last,n):
        for i in range(n):
            a,b=base+i,base+(i+1)%n
            faces.extend([(a,b,b+n),(a,b+n,a+n)])
    return M(Mesh64(np.array(points,dtype='d'),np.array(faces,dtype=np.uint64)))

def top(classic=False):
    a=skin(OUTLINE,[(SEAM,.97),(SEAM+1,0),(H-2.45,0),(H-.01,2.45)])
    a-=outline(OUTLINE,WALL).extrude(H-TOP+1).translate((0,0,-1))
    for s in (-1,1):
        for x in CLIP_X:
            a-=M.batch_hull([rect(x,s*(D/2-WALL-.2),9.25,w,z,.05)
                           for z,w in [(SEAM-.12,2.3),(SEAM+1.18,.25)]])
            a-=latch_pocket(x,s)
    for s in (-1,1):a-=rect(-44.72,s*9.9,2.26,2,SEAM-.3,3.95)
    a+=hold_downs()
    # The shaft enters from below. Keep both flange guide rails intact.
    a-=sma_port()
    a-=rect(46,0,3.2,SMA_SLOT,0,SMA_Z+SMA_SEAM/2)
    for s in (-1,1):
        a+=rect(42.85,s*(F_WIDTH/2+.95),4.15,1.4,4.2,14.8)
        a+=rect(42.85,s*6,4.15,4.7,13.5,5.5)
        # Access to EN and BOOT with the decorative plate removed.
        a-=disc(-35.15,s*7.4,18,3.2,4)

    a+=usb_land(True)
    a-=port()
    a-=rect(-46,0,6,USB_TAB+.4,0,USB_Z+USB_SEAM/2)
    a-=disc(BUTTON_X,0,H-5,BUTTON_D,8)
    a-=disc(RX,RY,H-5,RESET_D,8)
    a=(a+light_well())-led_port()-light_profile(5.,GUIDE_SEAT+.40,6.80,H-.8,1.)
    if classic:
        # Keep the original opening and blind grooves on the graphite AMS plate.
        a-=rect(DISPLAY_X,DISPLAY_Y,28.4,19.2,H-TOP-.1,.7,.80)
        a-=M.batch_hull([rect(DISPLAY_X,DISPLAY_Y,25.2+2*s,15.6+2*s,z,.01,1.35+s)
                        for z,s in [(H-4,0),(H-1,0),(H-.01,1),(H+.12,1)]])
        for s in (-1,1):
            for i in range(6):
                a-=rect(0,0,1.52,9.8,0,1.35).rotate((0,0,-27*s)).rotate((90,0,0)).translate((s*(5+i*3.25),-19.28,12.3))
    else:
        pocket=H-TOP-.1
        a-=rect(DISPLAY_X,DISPLAY_Y,28.4,19.2,pocket,RIM_Z-pocket,.80)
        a-=oled_opening()
        a-=side_details()+side_details(rear=True)+usb_trim()
    a-=rect(0,-20,12,3,SEAM-.35,1.2,.8)
    return a
def base():
    a=skin(OUTLINE,[(0,1.6),(.7,.9),(SEAM-.01,.9)])
    for s in (-1,1):
        for x in CLIP_X:a+=latch(x,s)
        # The right supports take the button load. Left side is soldered to the ESP.
        if s>0:
            # Support the FR-4 between the solder fillets. Limit width to retain clearance.
            a+=rect(RX,RY,3.4,6.2,SEAM-.1,CARD_Z-SEAM+.1,.55)
        else:a+=rect(15,-9.5,6,5,SEAM-.1,CARD_Z-SEAM+.1,.8)
        a+=rect(16,s*16,7,1.35,SEAM-.1,CARD_Z-SEAM+1.5,.35)
        if s<0: a+=rect(22.5,s*10,1.35,6,SEAM-.1,CARD_Z-SEAM+1.5,.35)
        # Rear fences rise behind the key only once the bottom is snapped on.
        a+=rect(F_KEY-1.4,s*6,2.4,3.8,SEAM-.1,11.35)
        a+=rect(F_BACK+.8,s*6,1.2,3.7,SEAM-.1,5.5)
        a+=rect(F_KEY+1,s*6,2.4,3.7,SEAM-.1,2.35)
    a+=board_seat()
    # Four lands support the underside. The centre stays clear of solder.
    a+=skin(OUTLINE,[(SEAM-.12,1.03),(SEAM+1,0),(USB_Z-USB_SEAM/2-.01,0)]) ^ rect(-46.20,0,2.65,USB_TAB,1.5,6)
    a+=usb_land(False)
    a-=port()
    a+=sma_tongue()
    # Open at both Y ends so the strap can cross under the X-directed cable.
    a+=tie_bridge()
    return a

# T18R 111-01910. Trimmed tail, approximate pawl, head height and teeth.
TIE_X,TIE_W,TIE_T=26.,2.5,1.
TUNNEL_W,TUNNEL_H=3.40,2.
def tie_bridge():
    return (rect(TIE_X,0,6.4,4.2,SEAM-.15,3.65,.45)
            -rect(TIE_X,0,TUNNEL_W,6,SEAM,TUNNEL_H))

def cable_tie():
    # YZ section: pass through the bridge, surround both coax runs and
    # return through the head on the front side of the loop.
    width=7.6
    low,high=SEAM+TUNNEL_H/2,12.5
    def contour(delta):
        r=1.9+delta/2
        return CS.square((width+delta-2*r,high-low+delta-2*r),center=True).offset(r,quality=64)
    ring=(contour(TIE_T)-contour(-TIE_T)).translate((0,(low+high)/2))
    ring-=CS.square((3.6,5),center=True).translate((-3.8,high+.7))
    tail=-width/2
    strap=ring.extrude(TIE_W).rotate((90,0,90)).translate((TIE_X-TIE_W/2,0,0))
    strap+=rect(TIE_X,tail,TIE_W,TIE_T,10.35,4.45)
    head=rect(TIE_X,tail,4.45,4.80,10.60,3.80,.46)
    head-=rect(TIE_X,tail,2.92,1.36,10.35,4.6,.12)
    head-=M.batch_hull([rect(TIE_X,tail,w,d,z,.02,.12)
                        for z,w,d in [(14.02,2.92,1.36),(14.44,3.62,2.)]])
    strap+=head
    for z in np.arange(5.3,14.8,.57):
        strap-=rect(TIE_X,tail+TIE_T/2,1.76,.24,z,.22)
    for z in np.arange(5.3,10.45,.57):
        strap-=rect(TIE_X,-tail-TIE_T/2,1.76,.24,z,.22)
    for y in np.arange(-1.23,1.6,.57):
        strap-=rect(TIE_X,y,1.76,.22,high-.62,.24)
    return strap

def check_tie(lid,plate,assembly):
    tie=cable_tie()
    assert tie.status()==Error.NoError and len(tie.decompose())==1
    feed=rect(TIE_X,0,TIE_W,12,SEAM+(TUNNEL_H-TIE_T)/2,TIE_T)
    assert feed.min_gap(plate,1)>.44
    for name,part in assembly.items():
        assert (tie^part).volume()<1e-6,('tie',name)
    gaps=[tie.min_gap(p,8) for p in (plate,cable(),lid)]
    print('T18R to bridge, coax, lid (mm)',*[round(g,3) for g in gaps])
    assert gaps[0]>.24 and gaps[1]>.5 and gaps[2]>1
    for x,y in switch_pins():
        assert tie.min_gap(disc(x,y,8.9,2.4,2.3),6)>1.
    for dz in np.linspace(0,22,23):
        assert (tie^lid.translate((0,0,dz))).volume()<1e-6
def flange():
    body=usb(F_BACK,SMA_Z,F_WIDTH,F_HEIGHT,F_THICK,1.3)
    for sign in (-1,1):
        body-=side(F_BACK-.1,SMA_Z,F_HOLE,F_THICK+.2).translate((0,sign*F_PITCH/2,0))
    return body+side(F_FACE-.05,SMA_Z,6.35,8.05)+side(33.6,SMA_Z,5.3,F_BACK-33.59)

# Purchased straight SMA stub. Exposed length is measured from the right wall.
# Blind socket represents thread clearance. The internal RF elements are omitted.
ANT_LENGTH,ANT_DIAMETER,ANT_HEX_AF=48.,8.,8.
ANT_HEX_RADIUS=ANT_HEX_AF/np.sqrt(3)
ANT_TIP=W/2+ANT_LENGTH
# Warm copper on the removable SMA coupling only. The fixed jack is unchanged.
ANT_COPPER='dd8c5a'
def short_antenna():
    z=SMA_Z
    # The wrench size is across opposite flats. Cut the two end bevels
    # on a lathe profile to leave the six faces flat along their length.
    ang=np.arange(6)*np.pi/3
    outline=ANT_HEX_RADIUS*np.column_stack((np.cos(ang),np.sin(ang)))
    blank=CS([outline]).extrude(8.).translate((0,0,46.55))
    outer=ANT_HEX_RADIUS+.12
    end=ANT_HEX_AF/2-.10
    turned=CS([[(0,46.55),(end,46.55),(outer,47.04),
                (outer,54.06),(end,54.55),(0,54.55)]]).revolve(quality=120)
    bore=side(46,z,6.86,7.25)
    grip=(blank^turned).rotate((0,90,0)).translate((0,0,z))-bore
    rim=side(54.55,z,7.5,1.1)
    # Revolve the rubber jacket on the connector axis. Two shallow relief
    # grooves at the root and a radiused end leave one continuous short rod.
    R=ANT_DIAMETER/2
    profile=[(0,55.65),(R+.35,55.65),(R+.35,56.7),(R+.17,56.88)]
    for x in (57.,58.55):
        profile.extend([(R-.22,x),(R-.22,x+.4),(R+.17,x+.56),
                        (R+.17,x+1.24),(R+.06,x+1.4)])
    fillet=1.85
    profile.extend((R-fillet+fillet*np.cos(a),ANT_TIP-fillet+fillet*np.sin(a))
                   for a in np.linspace(0,np.pi/2,17))
    profile.append((0,ANT_TIP))
    jacket=CS([profile]).revolve(quality=96).rotate((0,90,0)).translate((0,0,z))
    return [('Antenna grip',ANT_COPPER,grip),('Antenna rim',ANT_COPPER,rim),
            ('Antenna stub','242932',jacket)]

def check_end_fits(lid,plate):
    # Sweep the seated plug to the outside. Offset both bodies together at
    # each corner of a proposed alignment budget, not a measured tolerance.
    for dy in (-.16,0,.16):
        for dz in (-.16,0,.16):
            socket=receptacle().translate((.12,dy,dz))
            sweep=usb(-66,USB_Z+dz,PLUG_W,PLUG_H,66+USB_FACE-.05+.12,PLUG_R)
            sweep=sweep.translate((0,dy,0))
            for shell in (lid,plate):
                assert (socket^shell).volume()<1e-6, ('USB socket',dy,dz)
                assert (sweep^shell).volume()<1e-6, ('USB plug',dy,dz)
    print('USB inner',JACK_W+2*JACK_GAP,JACK_H+2*JACK_GAP,'outer pocket',USB_W,USB_H)
    parts=short_antenna()
    thread=side(F_FACE,SMA_Z,6.50,8.11)
    for label,_,part in parts:
        assert part.status()==Error.NoError and len(part.decompose())==1,label
        for other in (lid,plate,thread):
            assert (part^other).volume()<1e-6,label
        assert (tilt(part)^stand()).volume()<1e-6,label
    # A circumscribed cylinder covers the nut corners at every rotation.
    sweep=side(46.55,SMA_Z,2*ANT_HEX_RADIUS/np.cos(np.pi/96),12)
    for shell in (lid,plate):
        assert (sweep^shell).volume()<1e-6
    vertices=parts[0][-1].to_mesh().vert_properties
    yz=vertices[:,1:3]-[0,SMA_Z]
    a=np.arange(6)*np.pi/3
    assert np.allclose((yz@np.array([np.cos(a),np.sin(a)])).max(0),ANT_HEX_AF/2)
    assert np.isclose(np.linalg.norm(yz,axis=1).max(),ANT_HEX_RADIUS)
    boxes=np.array([solid.bounding_box() for _,_,solid in parts])
    assert np.allclose(boxes[:,1:3]+boxes[:,4:6],(0,2*SMA_Z))
    assert np.allclose(boxes[:-1,3],boxes[1:,0]) and np.isclose(boxes[-1,3],ANT_TIP)
    assert boxes[:,2].min()>0 and boxes[:,5].max()<H
    print('Straight SMA stub, exposed / overall X (mm)',ANT_LENGTH,W+ANT_LENGTH)

def saddle(dia=2.05):
    # Print back-down, pins up. Engages both unthreaded 2.5 mm holes.
    a=rect(F_KEY+1,0,2,F_WIDTH,4.3,8.9)-rect(F_KEY+1,0,4,7.2,6.55,10)
    for sign in (-1,1):
        pin=side(F_BACK-.1,SMA_Z,dia,1.1)+M.batch_hull([
            side(F_BACK+.98,SMA_Z,dia,.02),side(F_BACK+1.24,SMA_Z,dia-.50,.01)])
        a+=pin.translate((0,sign*F_PITCH/2,0))
    return a
# The clearance cylinder is a keep-out for rigid parts, not the plug surface.
IPEX_X,IPEX_Y,IPEX_CABLE_Z=4.8,-6.84,8.15
IPEX_TOP,IPEX_D,IPEX_LIMIT=8.88,2.70,10.65
EVA_SIDE,EVA_FREE,EVA_TAPE=5.,2.50,.10   # free thickness includes single-sided tape
EVA_X,EVA_Y=IPEX_X-.50,IPEX_Y  # shift toward USB to stay off the strain relief
EVA_GAP=CARD_Z-IPEX_TOP
EVA_SQUEEZE=EVA_FREE-EVA_GAP

def ipex_plug():
    x,y=IPEX_X,IPEX_Y
    cap=disc(x,y,6.90,IPEX_D,IPEX_TOP-6.90,64)-disc(x,y,6.85,2.24,.60,64)
    return cap+rect(x+1.45,y,2.70,1.55,IPEX_CABLE_Z-.65,1.30,.14)

def eva_pad(free=False):
    # Both layers stay with the underside of HMI-04D. Only the foam shortens.
    # A flat compressed face is a visualization, not a foam constitutive model.
    bottom=CARD_Z-EVA_FREE if free else IPEX_TOP
    bond=CARD_Z-EVA_TAPE
    return [('IPEX EVA','16b8aa',rect(EVA_X,EVA_Y,EVA_SIDE,EVA_SIDE,bottom,bond-bottom)),
            ('EVA adhesive','ffbd59',rect(EVA_X,EVA_Y,EVA_SIDE,EVA_SIDE,bond,EVA_TAPE))]

def check_eva(assembly):
    # Evaluate the actual seated example. The conservative tall-plug keep-out
    # is a different configuration and would require a much thinner pad.
    assert 0<EVA_TAPE<EVA_GAP<EVA_FREE
    foam,adhesive=[obj for _,_,obj in eva_pad()]
    plug=ipex_plug()
    pad=foam+adhesive
    assert abs(plug.bounding_box()[-1]-IPEX_TOP)<1e-6
    assert abs(pad.bounding_box()[-1]-CARD_Z)<1e-6
    assert abs(pad.bounding_box()[2]-IPEX_TOP)<1e-6
    assert abs(eva_pad(True)[0][2].bounding_box()[2]-(CARD_Z-EVA_FREE))<1e-6
    for name,solid in assembly.items():
        if name!='ufl':
            assert (pad^solid).volume()<1e-6,('EVA',name)
    # Check uncompressed overhangs as well as the contact patch. The square
    # must cover the full cap and land on FR-4 even after placement error.
    free=eva_pad(True)[0][-1]+adhesive
    cap=disc(IPEX_X,IPEX_Y,IPEX_TOP-.02,IPEX_D,.02,64)
    assert (cap-plug).volume()<1e-6
    crimp=rect(IPEX_X+3.24,IPEX_Y,1.12,1.46,IPEX_CABLE_Z-.73,1.46,.10)
    coax=cable()-rect(IPEX_X,IPEX_Y,7.6,3,IPEX_CABLE_Z-1,2)
    for dx in (-.20,0,.20):
        for dy in (-.20,0,.20):
            test=free.translate((dx,dy,0))
            assert (cap-test).volume()<1e-6
            assert (adhesive.translate((dx,dy,EVA_TAPE))-assembly['upper']).volume()<1e-6
            assert test.min_gap(crimp,3)>.47 and test.min_gap(coax,4)>1.59
            assert test.min_gap(assembly['module'],1)>.19
            for x,y in switch_pins():
                assert test.min_gap(disc(x,y,8.90,2.4,2.30),5)>.5
    print('EVA square / crimp / shield (mm)',EVA_SIDE,round(free.min_gap(crimp,3),2),
          round(free.min_gap(assembly['module'],1),2))
    print('EVA gap / free / compression (mm)',round(EVA_GAP,2),EVA_FREE,round(EVA_SQUEEZE,2),
          'foam strain %',round(100*EVA_SQUEEZE/(EVA_FREE-EVA_TAPE),2))

def route():
    # 100 mm overall estimate. Oval service loop, low entry, high exit.
    from math import pi,cos,sin
    points=[(IPEX_X,IPEX_Y,IPEX_CABLE_Z),(8.5,IPEX_Y,IPEX_CABLE_Z)]
    for t in np.linspace(0,1,21)[1:]:
        u=t*t*(3-2*t)
        points.append((8.5+16.5*t,IPEX_Y*(1-u),IPEX_CABLE_Z-1.45*u))
    r,left,right=7.1,26.3,29.3
    for i in range(2):
        for a in np.linspace(-pi/2+i*pi,pi/2+i*pi,37):
            turns=(a+pi/2)/(2*pi)
            points.append(((left if i else right)+r*cos(a), r+r*sin(a),6.7+3.5*turns))
    points.append((33.03,0,10.2))
    return points
def cable():
    pts=[M.sphere(.565,quality=12).translate(v) for v in route()]
    return M.batch_boolean([M.batch_hull([a,b]) for a,b in zip(pts,pts[1:])],__import__('manifold3d').OpType.Add)
def pinxy():
    return [(PCB_X+4.04+2.54*i,sign*12.7) for sign in (1,-1) for i in range(19)]
def upperpcb():
    a=CS([outline_points()[:-1]]).extrude(1.6).translate((PCB_X,-15,CARD_Z))
    assert a.volume()>2000
    for x,y in vias:a-=disc(x+PCB_X,y-15,11,.30,2,16)
    for x,y in pinxy()+[(DISPLAY_X-3.81+2.54*i,12+DISPLAY_Y) for i in range(4)]+switch_pins():
        a-=disc(x,y,11,1,2,24)
    return a
def hmi_ink():
    # Component-side plotted stroke legend for the HMI board assembly.
    from legend import art
    from shapely import LineString, union_all, orient_polygons
    g=orient_polygons(union_all([LineString(path).buffer(w/2,quad_segs=5) for side,w,path in art() if side=='F' and w]))
    curves=[list(loop.coords)[:-1] for item in g.geoms for loop in (item.exterior,*item.interiors)]
    return CS(curves).extrude(.012).translate((PCB_X,-15,CARD_Z+1.6))
def headers():
    # .64 square pins, chamfered 2.54 mm insulators.
    a=M()
    for x,y in pinxy():
        a+=rect(x,y,2.54,2.54,5.2,2.54,.35)+rect(x,y,.64,.64,2.9,10.6)
    return a
J2_GAP=2.54
OLED_BASE,OLED_THICK=CARD_Z+1.6+J2_GAP,1.6
GLASS_TOP=OLED_BASE+OLED_THICK+2.
def j2_body():
    b=rect(*oledxy(0,12),10.16,2.54,CARD_Z+1.6,J2_GAP,.23)
    for x in (-3.81,-1.27,1.27,3.81):
        b-=rect(*oledxy(x,12),.65,.65,12.7,3.)
        for z in (12.7,OLED_BASE-.06):
            b-=disc(*oledxy(x,12),z,1.86,.18,32)
    return b
def oledxy(dx,dy):return DISPLAY_X+dx,DISPLAY_Y+dy
def oled_pcb():
    b=rect(DISPLAY_X,DISPLAY_Y,27.5,27.8,OLED_BASE,OLED_THICK,.72)
    for i in (-1,1):
        for j in (-1,1):b-=disc(*oledxy(i*11.72,j*11.88),OLED_BASE-.1,2.15,2.,36)
    for i in range(4):b-=disc(*oledxy((i-1.5)*2.54,12),OLED_BASE-.1,1.,2.,32)
    return b
def oled_saddle():
    # Removable, unglued anti-flex support. Print with the long edge down.
    # Clear P2 solder tips by 0.58 and keep the crossbar below the flex.
    z=CARD_Z+1.6
    m=rect(*oledxy(0,-6.85),26.24,2.7,z,1.40)
    for x in (-11.72,11.72):
        m+=rect(*oledxy(x,-6.85),2.80,2.70,z,2.40)
        m+=rect(*oledxy(x,-10.55),2.80,5.10,z+1.28,1.12)
        # Sloped underside printed without support, in the lower mounting holes.
        m+=M.batch_hull([rect(*oledxy(x,y),1.16,.02,h,.02) for y,h in
            [(-11.13,15.18),(-12.58,15.18),(-12.58,16.08),(-12.03,16.08)]])
    return m
def oled_details():
    # Representative 4-pin module, not a vendor component placement drawing.
    z=OLED_BASE
    def block(x,y,w,d,h):
        return rect(*oledxy(x,y),w,d,z-h,h)
    cap=[];res=[];ends=[];pads=[];marks=[]
    for kind,x,y in [('C',x,4.25) for x in (-10,-7,-4,-1,2,5,8)]+[('R',x,.3) for x in (-10,-7,-4,2,5,8)]:
        h=.92 if kind=='C' else .60
        (cap if kind=='C' else res).append(block(x,y,.82,1.14,h))
        for side_ in [-1,1]:
            ends.append(block(x,y+side_*.71,.82,.30,h))
            pads.append(block(x,y+side_*.81,1.04,.71,.06))
        if kind=='R':marks.append(block(x,y,.4,.13,h+.01))
    fpc=[block(0,-7.75,9.3,12.9,.16),rect(*oledxy(0,-14.12),9.3,.16,z-.16,2.11),
         rect(*oledxy(0,-11.13),9.3,6.15,z+1.72,.23)]
    lines=[block(-4.1+i*.42,-5,.12,6.6,.19) for i in range(20)]
    bridges=[block(-4.1+i*.42,-1.57,.23,1.06,.26) for i in range(20)]
    holes=[]
    for x in (-11.72,11.72):
        for y in (-11.88,11.88):
            for zz in (z-.04,z+OLED_THICK):
                holes.append(disc(*oledxy(x,y),zz,2.95,.04,40)-disc(*oledxy(x,y),zz-.01,2.15,.07,40))
    for x in (-3.81,-1.27,1.27,3.81):
        for zz in (z-.04,z+OLED_THICK):
            holes.append(disc(*oledxy(x,12),zz,1.82,.04,32)-disc(*oledxy(x,12),zz-.01,1,.07,32))
    rests=[oled_saddle()]
    return [('Ceramic','be9559',cap),('Resistors','242632',res),('Ends','b9bdc3',ends),('Pads','b4a383',pads),
            ('Mark','eeeee9',marks),('FPC','ae6018',fpc),('Flex tracks','efab32',lines),('Flex pads','d9b452',bridges),
            ('Rings','d3b46d',holes),('Saddle','e0e5df',rests),('J2 housing','242832',[j2_body()])]
def j2_pins():
    return [rect(*oledxy(x,12),.64,.64,10.5,GLASS_TOP-1.45-10.5) for x in (-3.81,-1.27,1.27,3.81)]
def oled_glass():return rect(DISPLAY_X,DISPLAY_Y,GLASS_W,GLASS_D,OLED_BASE+OLED_THICK,2,.32)
def parts():
    main=rect(PCB_X+PCB_L/2,0,PCB_L,PCB_W,PCB_Z,1.6)
    # Nominal bores shown only for orientation, no mounting posts.
    for s in (-1,1):
        for dx in (1.88,PCB_L-1.88): main-=disc(PCB_X+dx,s*12.47,PCB_Z-.1,2,2,32)
        for i in range(19): main-=disc(PCB_X+4.04+2.54*i,s*12.7,PCB_Z-.1,1,2,20)
    return {
        'pcb':main,
        'module':rect(-5.9,0,31.4,18,PCB_Z+1.6,.9)+rect(-9.14,0,23.14,16.5,6.09,2.41),
        'ufl':disc(IPEX_X,IPEX_Y,6.1,4,IPEX_LIMIT-6.1),
        'battery':rect(-24,0,4.4,9,5.2,5),
        'en':rect(-35.15,7.4,3.8,3.8,5.2,2.2),
        'boot':rect(-35.15,-7.4,3.8,3.8,5.2,2.2),
        'rgb':rect(LED_X,LED_Y,2,2,5.2,.93),
        'typec':receptacle(),
        'usb_plug':plug_body(),
        'sma':flange(), 'keyplate':saddle(),
        'upper':upperpcb(), 'rails':headers(),
        'oled':oled_pcb()+oled_glass(),
        'display back':M.batch_boolean([m for _,_,ms in oled_details() for m in ms],__import__('manifold3d').OpType.Add),
        'J2 pins':M.batch_boolean(j2_pins(),__import__('manifold3d').OpType.Add),
        'reset':b3f(RX,RY), 'switch':b3f(BUTTON_X,0),
    }
def tilt(m):
    return m.rotate((14,0,0)).translate((0,0,9.5))
def stand():
    # Slotted 14 degree display cradle. Two rails with a low front stop.
    a=M()
    for x in (-23,23):
        deck=tilt(rect(x,0,5.8,40,-2.1,2.1))
        foot=rect(x,0,5.8,41,0,2.6)
        stop=tilt(rect(x,-21.65,5.8,2.5,-2.1,6.9))
        rail=M.batch_hull([deck,foot])+stop
        void=CS.hull_points(np.array([(-10,3.2),(16,3.2),(16,10),(-10,3.7)],dtype='d'))
        rail-=void.extrude(8).rotate((90,0,90)).translate((x-4,0,0))
        a+=rail
    for y in (-17,17):
        a+=rect(0,y,47,6,0,2.6,.8)
    return a
def coupon():
    # Flat test plate, same bore diameters, USB clearance and OLED opening.
    a=rect(0,0,80,24,0,3.2,4.0)
    a-=oled_opening().translate((-22-DISPLAY_X,-DISPLAY_Y,-H)).rotate((180,0,0))
    a-=rect(1,0,USB_W,USB_H,-1,5,USB_R)
    a-=disc(16,0,-1,SMA_D,5)
    a-=disc(29,-3.8,-1,BUTTON_D,5)
    a-=disc(29+RX-BUTTON_X,RY-3.8,-1,RESET_D,5)
    return a
def check_oled(lid):
    # Project the complete AA (including square pixel corners) through both
    # parts at every XY limit. A straight witness prism also checks the coupon.
    mask,glass,test=faceplate(),oled_glass(),coupon()
    beam=rect(DISPLAY_X,DISPLAY_Y,AA_W,AA_D,GLASS_TOP,6)
    # Sweep every azimuth to 45 degrees from normal. Circumscribe the
    # circular offset so the 72-segment mesh encloses every corner ray.
    h=4.
    r=h*np.tan(np.radians(45))/np.cos(np.pi/72)
    cone=M.batch_hull([rect(DISPLAY_X,DISPLAY_Y,AA_W,AA_D,GLASS_TOP,.001),
                       rect(DISPLAY_X,DISPLAY_Y,AA_W+2*r,AA_D+2*r,GLASS_TOP+h-.001,.001,r)])
    clearance,oblique=[],[]
    for dx in (-STOP_X,0,STOP_X):
        for dy in (-STOP_Y,0,STOP_Y):
            for dz in (0,STOP_Z):
                ray=beam.translate((dx,dy,dz))
                clearance.append(min(part.min_gap(ray,2) for part in (lid,mask)))
                view=cone.translate((dx,dy,dz))
                oblique.append(min(part.min_gap(view,2) for part in (lid,mask)))
                assert lid.min_gap(glass.translate((dx,dy,dz)),1) >= .10
            check=rect(-22+dx,dy,AA_W,AA_D,-1,6)
            assert test.min_gap(check,2)>.44
    assert min(clearance)>.44, min(clearance)
    assert min(oblique)>.04, min(oblique)
    assert min((GLASS_W-VIEW_W)/2-STOP_X,(GLASS_D-VIEW_D)/2-STOP_Y)>1
    print('OLED AA',AA_W,AA_D,'minimum corner clearance',round(min(clearance),4),
          '45 degree cone clearance',round(min(oblique),4),
          'glass clearance',round(RIM_Z-GLASS_TOP,2),round(RIM_Z-GLASS_TOP-STOP_Z,2))

def stl(filename,m,allow_multiple=False):
    assert m.status()==Error.NoError and (allow_multiple or len(m.decompose())==1) and m.volume()>0
    mesh=m.to_mesh()
    coords=mesh.vert_properties[:,:3]
    faces=mesh.tri_verts
    tri=coords[faces]
    ns=np.cross(tri[:,1]-tri[:,0],tri[:,2]-tri[:,0])
    lengths=np.linalg.norm(ns,axis=1)
    assert (lengths>0).all()
    # Verify closed two-manifold edges again after conversion to STL floats.
    _,ids=np.unique(coords,axis=0,return_inverse=True)
    ids=ids.ravel()[faces]
    edges=np.sort(np.concatenate([ids[:,[0,1]],ids[:,[1,2]],ids[:,[2,0]]]),axis=1)
    assert (np.unique(edges,axis=0,return_counts=True)[1]==2).all()
    dest = Path(filename)
    if not dest.is_absolute():
        dest = part_dir(int(dest.name[:2])) / dest
    dest.parent.mkdir(parents=True, exist_ok=True)
    with dest.open("wb") as f:
        f.write(struct.pack('<80sI',b'AirBridge / mm',len(tri)))
        for normal,pts in zip(ns/lengths[:,None],tri):
            f.write(struct.pack('<12fH',*normal,*pts.ravel(),0))
    print(filename, 'triangles',len(faces),'cm3',round(m.volume()/1000,2),'bounds',m.bounding_box())
if __name__=='__main__':
    lid,plate=top(),base()
    check_side_details(lid)
    check_end_fits(lid,plate)
    assembly={'lid':lid,'base':plate,'cap':cap(),'reset cap':reset_cap(),**armor(),**parts()}
    check_eva(assembly)
    check_tie(lid,plate,assembly)
    for index,(name,a) in enumerate(assembly.items()):
        for other,b in list(assembly.items())[index+1:]:
            overlap=(a^b).volume()
            assert overlap<1e-5, (name,other,overlap)
    # Check all 4 edges, the unglued board and J2/OLED stack independently.
    main=assembly['pcb']
    for v in [(1,0,0),(-1,0,0),(0,1,0),(0,-1,0)]:
        assert (plate^main.translate(tuple(.175*i for i in v))).volume()<1e-6
        assert (plate^main.translate(tuple(.19*i for i in v))).volume()>.01
    for dz in (.14,.16):
        overlap=(hold_downs()^assembly['upper'].translate((0,0,dz))).volume()
        assert (overlap<1e-6)==(dz<STOP_Z)
    for dx in (-.175,.175):
        for dy in (-.175,.175):
            for dz in (0,.145):
                for part in ('typec','upper','oled','display back','pcb','rails','reset','switch'):
                    obj=assembly[part].translate((dx,dy,dz))
                    assert (obj^lid).volume()<1e-6 and (obj^plate).volume()<1e-6,(part,dx,dy,dz)
    for x,y in pinxy():
        solder=disc(x,y,12.8,1.9,.7)
        assert (solder^assembly['display back']).volume()<1e-6
    spacer=oled_saddle()
    for label,col,meshes in oled_details():
        if label!='Saddle':
            for part in meshes:assert (part^spacer).volume()<1e-6,label
    for dz in np.linspace(0,2,11):
        assert (spacer.translate((0,0,-dz))^oled_pcb()).volume()<1e-6
    assert (spacer.translate((0,0,.08))^oled_pcb()).volume()<1e-6
    assert (spacer.translate((0,0,.16))^oled_pcb()).volume()>.01
    stl('29-OLED-saddle.stl',spacer.translate((-DISPLAY_X,-DISPLAY_Y+5.50,-14.45)).rotate((-90,0,0)))
    check_oled(lid)
    armor_names=set(armor())
    for dz in np.linspace(0,14,29):
        rod=diffuser().translate((0,0,dz))
        for key,m in assembly.items():
            if key not in armor_names:assert (rod^m).volume()<1e-6,('guide',key,dz)
    rod=diffuser()
    for m in armor().values():assert (rod^m).volume()<1e-6
    assert (rod.translate((0,0,.21))^faceplate()).volume()>.001
    assert (rod.translate((0,0,-.01))^lid).volume()>.001
    for dx in (-.18,.18):
        for dy in (-.18,.18):
            for key in ('upper','pcb','typec','rgb','rails','en','boot'):
                assert (rod^assembly[key].translate((dx,dy,.15))).volume()<1e-6,key
    gap=GUIDE_BOTTOM-assembly['rgb'].bounding_box()[-1]
    assert gap-STOP_Z >= .50
    # The clipped corners limit |u|+|v| to 6.80-6.50 = .30, while each
    # straight edge allows .20. Check every vertex of the travel octagon.
    aperture=led_slot(2.15,SLIT_LENGTH+.80,H-.70,.40)
    angle=np.radians(LED_A)
    for i in (-1,1):
        for j in (-1,1):
            for u,v in ((i*.20,j*.10),(i*.10,j*.20)):
                moved=rod.translate((u*np.cos(angle)-v*np.sin(angle),
                                     u*np.sin(angle)+v*np.cos(angle),0))
                assert (lid^moved).volume()<1e-6
                assert (aperture-moved).volume()<1e-6
            blocked=rod.translate((.20*(i*np.cos(angle)-j*np.sin(angle)),
                                   .20*(i*np.sin(angle)+j*np.cos(angle)),0))
            assert (lid^blocked).volume()>.01
    print('RGB full slit, insertion, retention. LED gap',round(gap,2),'raised',round(gap-STOP_Z,2))
    stl('28-light-guide.stl',rod.translate((-LED_X,-LED_Y,-H+.2)).rotate((0,0,-LED_A)).rotate((180,0,0)))
    print('XY stops +/-0.18, Z stops 0.15, OLED solder envelopes and corners passed')
    # Install the joined boards vertically before seating the flange and lid.
    for dz in np.linspace(.1,12,26):
        for part in ('pcb','typec','upper','rails','oled','display back','J2 pins'):
            assert (plate^assembly[part].translate((0,0,dz))).volume()<1e-5,(part,dz)
    print('Board insertion sweep OK')
    # Sweep each plunger through the nominal .20 free play and .25 switch travel,
    # including lateral play in the retaining bores. Also check the solder side.
    mask=faceplate()
    for part,x,y,play in [(cap(),BUTTON_X,0,.198),(reset_cap(),RX,RY,.198),(cap(radial=.30),BUTTON_X,0,.298),(reset_cap(radial=.30),RX,RY,.298)]:
        for dx,dy in [(0,0),(play,0),(-play,0),(0,play),(0,-play)]:
            for travel in [0,.2,.45,.55]:
                shifted=part.translate((dx,dy,-travel))
                assert (shifted^lid).volume()<1e-6
                assert (shifted^mask).volume()<1e-6
    assert np.hypot(BUTTON_X-RX,RY)>5.7+3.35+.30+.30
    for x,y in switch_pins():
        fillet=disc(x,y,8.90,2.4,2.30)
        for key in ('base','pcb','module','rails'):
            assert (assembly[key]^fillet).volume()<1e-6,(key,x,y)
        assert (fillet^cable()).volume()<1e-6
    print('B3F-1000 x2: 8 solder fillets, 0.55 mm stroke and lateral play OK',RX,RY)
    # Light path through both plates. The other four decorative grooves stay blind.
    beam=led_slot(1.35,SLIT_LENGTH,10.9,13.)
    for name,m in assembly.items():
        assert (beam^m).volume()<1e-6,('RGB',name)
    for i in (-1,1,2,3):
        assert (mask^disc(LED_X+i*2.85,0,H-.1,1.,1)).volume()>.5
    for dy in (-7.4,7.4):
        assert ((lid+rod)^disc(-35.15,dy,6,3.15,20)).volume()<1e-5
    # Verify both 45-degree bevel edges against neighbouring square slots.
    for i in (-1,0,1,2,3):
        for h in (1.25,1.5,1.7,1.79):
            w=.675+(max(0.,h-1.4) if i==0 else 0.)
            for s in (-1,1):
                for delta in (-.012,.012):
                    pin=rect((w+delta)*s,0,.008,1.,H+h,.002).rotate((0,0,LED_A)).translate((LED_X+i*2.85,0,0))
                    assert ((pin^mask).volume()>1e-6)==(delta>0),(i,h,s,delta)
    print('5 slit profiles checked: C0.40 x 45 degrees on slit 2 only')
    print('RGB slot aligned, four blind grooves, both service holes clear')
    wire=cable()
    for dz in np.linspace(0,15,15):
        assert (saddle().translate((-2,0,-dz))^(wire+flange()+lid)).volume()<1e-5
    for dz in np.linspace(0,13,11):
        for part in ('upper','rails','oled','pcb','reset'):
            assert (assembly[part]^lid.translate((0,0,dz))).volume()<1e-5,part
        assert (assembly['typec']^lid.translate((0,0,dz))).volume()<1e-5
    print('Coax to tip (mm)',np.linalg.norm(np.diff(route(),axis=0),axis=1).sum()+F_FACE+8-route()[-1][0])
    for name,part in assembly.items():
        if name!='ufl':
            assert (part^wire).volume()<1e-5, name
    stl('18-gap-6mm.stl',rect(0,0,14,2,0,6))
    stl('04-SMA-key.stl',saddle().translate((-F_KEY,0,-SMA_Z)).rotate((0,-90,0)))
    # Full right end only, includes both snap pairs at x=28.
    slice_end=rect(36,0,28,50,-1,30)
    stl('19-SMA-test-lid.stl',(lid^slice_end).rotate((180,0,0)).translate((-35,0,H)))
    stl('20-SMA-test-base.stl',(plate^slice_end).translate((-35,0,0)))
    fixed=flange()+saddle()+wire
    # The prewired SMA with the keeper already fitted stays in the base.
    # Check the entire swept threaded section plus the flange, retainer
    # and coiled lead as the upper shell comes straight down.
    entry=side(F_FACE,SMA_Z,6.50,8)+rect(F_FACE+4,0,8,6.50,-1,SMA_Z+1)
    assert (entry^lid).volume()<1e-5
    assert (side(F_FACE,SMA_Z,6.50,8)^plate).volume()<1e-5
    assert (sma_tongue()^lid).volume()<1e-5
    for dz in np.linspace(0,22,45):
        lifted=lid.translate((0,0,dz))
        assert (fixed^lifted).volume()<1e-5, ('SMA insertion',dz)
        assert (sma_tongue()^lifted).volume()<1e-5, ('SMA split',dz)
    print('SMA split (mm): slot', SMA_SLOT, 'tongue', SMA_TONGUE,
          'side gap', SMA_SIDE_GAP, 'vertical gap', SMA_SEAM)
    for dx in np.linspace(0,5,11):
        assert (flange().translate((-dx,0,0))^lid).volume()<1e-5
        assert (saddle().translate((-dx,0,0))^(lid+flange())).volume()<1e-5
        assert (plate.translate((0,0,-dx*3))^fixed).volume()<1e-5

    usb_end=rect(-36,0,26,50,-1,30)
    stl('21-USB-test-lid.stl',(lid^usb_end).rotate((180,0,0)).translate((35,0,H)))
    stl('22-USB-test-base.stl',(plate^usb_end).translate((35,0,0)))
    stl('01-shell.stl',lid.rotate((180,0,0)).translate((0,0,H)))
    stl(PARTS / "options/classic/01-shell.stl",top(classic=True).rotate((180,0,0)).translate((0,0,H)))
    stl('02-base.stl',plate)
    stl('03-unified-plate.stl',faceplate().translate((0,0,-H)))
    stl('00-fit-check.stl',coupon())
    for no,fn in [(26,cap),(27,reset_cap)]:
        item=fn(radial=.30)
        stl(f'{no}-radial-0.3.stl',item.translate((0,0,-item.bounding_box()[2])))
    for no,gap in [(23,.2),(24,.4),(25,0.)]:
        item=reset_cap(gap)
        stl(f'{no}-reset-gap-{gap:.1f}.stl',item.translate((-RX,-RY,-item.bounding_box()[2])))
    for n,c in enumerate((.2,.4,0.)):
        b=cap(c)
        stl(str(12+n)+'-button-gap-'+str(round(c,1))+'.stl',b.translate((0,0,-b.bounding_box()[2])))
    cut=rect(28,17,12,9,-1,31)
    stl('15-test-socket.stl',(lid^cut).rotate((180,0,0)).translate((-28,17,H)))
    stl('16-test-clip.stl',(plate^cut).translate((-28,-17,0)))
    cradle=stand()
    for n,m in assembly.items():
        assert (tilt(m)^cradle).volume()<1e-5, n
    stl('17-desk-stand.stl',cradle)
