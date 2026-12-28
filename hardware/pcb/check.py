"""Read exported layers independently and compare with the routing source."""
from kiutils.board import Board
from film import read, verify as check_plots
from board import fab, out, pads, traces, verify, W, H, edge, vias
verify()
b=Board().from_file(str(out/'HMI-04.kicad_pcb'))
assert len(b.footprints)==5 and len(b.nets)==7
assert len(b.traceItems)==len(vias)+sum(len(p)-1 for _,_,_,p in traces)
pts={(x,y) for _,_,_,x,y in pads}
assert len(b.zones)==2
assert set(vias)=={(round(t.position.X-80,3),round(80-t.position.Y,3)) for t in b.traceItems if hasattr(t,'drill')}
assert (out/'HMI-04-Gerber.zip').read_bytes()==(out/'LCEDA/HMI-04-JLC-Gerber.zip').read_bytes()
check_plots(*read(out/'HMI-04-Gerber.zip'))
# Cross-check the nominal CAD, KiCad pad centres and the actual plated drill set.
import sys
sys.path.insert(0,str(out.parent/'case'))
import model as m
def coord(x,y):return (round(x,3),round(y,3))
holes={coord(x-m.PCB_X,y+H/2) for x,y in m.pinxy()}
assert len(holes)==38 and holes=={(x,y) for ref,_,_,x,y in pads if ref.startswith('P')}
holes.update(coord(m.DISPLAY_X-3.81+i*2.54-m.PCB_X,m.DISPLAY_Y+12+H/2) for i in range(4))
holes.update(coord(m.BUTTON_X+dx-m.PCB_X,dy+H/2) for dx in (-3.25,3.25) for dy in (-2.25,2.25))
holes.update(coord(m.RX+dx-m.PCB_X,m.RY+dy+H/2) for dx in (-3.25,3.25) for dy in (-2.25,2.25))
assert len(holes)==50 and holes==pts
assert {coord(fp.position.X+p.position.X-80,80-fp.position.Y-p.position.Y)
        for fp in b.footprints for p in fp.pads if p.type=='thru_hole'}==holes
assert sum(n!='' and r.startswith('P') for r,k,n,x,y in pads)==8
assert (m.RX-m.PCB_X,m.RY+H/2)==(57.5,24.8)
assert all(len(fp.pads)==4 for fp in b.footprints[-2:])
solid=m.upperpcb()
for x,y in holes:
    probe=m.disc(x+m.PCB_X,y-H/2,m.CARD_Z-.1,.97,1.8,24)
    assert (probe^solid).volume()<1e-5
print('CAD / KiCad / drill: 38 header pins, 4 OLED pins, 8 switch pins OK')
