"""AirBridge HMI-04D. Two copper layers, all coordinates in mm from lower left."""
import math,itertools
from pathlib import Path
import csv
out=Path(__file__).resolve().parent
root=out.parents[1]
fab=root/'production'/'pcb'
gerber=fab/'HMI-04-JLC-Gerber.zip'
work=root/'.work'/'ab04'
W,H=65.50,30
# USB at left. X of first pad uses symmetric end margins on the 53.80 board.
LENGTH,DEPTH,SPAN,ROWS=53.80,27.94,45.72,25.40
OFFSET=0
def pin(i,side):
    return (round((LENGTH-SPAN)/2+i*2.54-OFFSET,2),round(H/2+side*ROWS/2,2))
from hmi_shape import contour, outline_points, vias, RESET_X, RESET_Y
edge=outline_points()
# Adjacent holes outside the six used nets have no connecting copper.
signals={(1,18):'EN',(1,6):'GND',(-1,19):'GND',(1,10):'KEY',(1,19):'3V3',(-1,13):'GND',(-1,14):'SDA',(-1,17):'SCL'}
pads=[('P1' if side>0 else 'P2',str(i+1),signals.get((side,i+1),''),*pin(i,side))
      for side in (1,-1) for i in range(19)]
pads += [('J2',str(i+1),n,round(34.19+2.54*i,2),24.46)
         for i,n in enumerate(('GND','3V3','SCL','SDA'))]
# OMRON B3F-1000, top view in the manufacturer's drawing. Opposite corners used.
def b3f(ref,x,y,upper_left,lower_right):
    return [(ref,str(k),n,round(x+dx,2),round(y+dy,2))
            for k,dx,dy,n in [(1,-3.25,-2.25,''),(2,3.25,-2.25,lower_right),
                              (3,-3.25,2.25,upper_left),(4,3.25,2.25,'')]]
pads += b3f('SW1',59,15,'GND','KEY') + b3f('SW2',RESET_X,RESET_Y,'EN','GND')
allpads=pads
traces=[
('F','EN',.30,[(47.22,27.70),(48.74,29.22),(50.54,29.22),(52.71,27.05),(54.25,27.05)]),
('F','3V3',.45,[(36.73,24.46),(38.37,26.10),(48.16,26.10),(49.76,27.7)]),
('F','SCL',.30,[(39.27,24.46),(39.27,15),(44.68,9.59),(44.68,2.30)]),
('B','SDA',.30,[(41.81,24.46),(41.81,22),(37.06,17.25),(37.06,2.30)]),
('B','KEY',.30,[(26.90,27.70),(28.52,26.08),(53.0,26.08),(60,19.08),(60,15),(62.25,12.75)])]
# Check pad connectivity, physical separations and edge clearance before exporting.
def pt(p,a,b):
    x,y=p; u,v=a; dx=b[0]-u;dy=b[1]-v
    if not (dx or dy):return math.dist(a,p)
    t=max(0,min(1,((x-u)*dx+(y-v)*dy)/(dx*dx+dy*dy)))
    return math.dist(p,(u+t*dx,v+t*dy))
def side(a,b,p):return (p[0]-a[0])*(b[1]-a[1])-(p[1]-a[1])*(b[0]-a[0])
def dist(a,b,c,d):
    if side(a,b,c)*side(a,b,d)<0 and side(c,d,a)*side(c,d,b)<0:return 0
    return min(pt(a,c,d),pt(b,c,d),pt(c,a,b),pt(d,a,b))
def verify():
    copper=[('*',n or r+k,.9,(x,y),(x,y)) for r,k,n,x,y in pads]
    copper+=[('*','GND',.325,v,v) for v in vias]
    graph={}
    for layer,net,w,points in traces:
        graph.setdefault(net,{})
        for a,b in itertools.pairwise(points):
            copper.append((layer,net,w/2,a,b))
            graph[net].setdefault(a,set()).add(b)
            graph[net].setdefault(b,set()).add(a)
    assert len(graph)==5 and len(pads)==50
    for net,g in graph.items():
        terminals={(x,y) for _,_,n,x,y in allpads if n==net}
        assert len(terminals)==2
        seen=set();todo=[next(iter(terminals))]
        while todo:
            p=todo.pop()
            if p not in seen: seen.add(p);todo.extend(g[p])
        assert terminals<=seen and set(g)==seen
    min_gap=100
    for l,n,r,a,b in copper:
        for x,y in (a,b):
            assert min(x,y,W-x,H-y)>=r+.4
        assert all(dist(a,b,c,d)>=r+.40 for c,d in itertools.pairwise(edge))
    for (l,n,r,a,b),(ll,nn,rr,c,d) in itertools.combinations(copper,2):
        if n==nn or ('*' not in (l,ll) and l!=ll):continue
        gap=dist(a,b,c,d)-r-rr
        assert gap>.22,(gap,n,nn,a,b,c,d)
        min_gap=min(min_gap,gap)
    print('6 nets, 50 pin holes, %d GND vias, pre-pour spacing %.3f mm'%(len(vias),min_gap))
def kicad():
    nets=['','GND','3V3','SCL','SDA','KEY','EN']
    body=['(kicad_pcb (version 20221018) (generator airbridge)',
    '(general (thickness 1.6)) (paper "A4")',
    '(layers (0 "F.Cu" signal) (31 "B.Cu" signal) (36 "B.SilkS" user "B.Silkscreen") (37 "F.SilkS" user "F.Silkscreen") (38 "B.Mask" user) (39 "F.Mask" user) (44 "Edge.Cuts" user) (49 "F.Fab" user))',
    '(setup (pad_to_mask_clearance 0.07))']
    for i,n in enumerate(nets):body.append(f'(net {i} "{n}")')
    def pos(p):return '%.4f %.4f'%(80+p[0],80-p[1])
    for a,b in itertools.pairwise(edge):
        body.append(f'(gr_line (start {pos(a)}) (end {pos(b)}) (layer "Edge.Cuts") (width 0.1))')
    for r,part in [('P1','TOP 1x19'),('P2','BOTTOM 1x19'),('J2','GND 3V3 SCL SDA'),('SW1','B3F-1000'),('SW2','B3F-1000')]:
        group=[t for t in pads if t[0]==r]; ox,oy=group[0][3:]
        body.append(f'(footprint "AirBridge:{r}" (layer "F.Cu") (at {pos((ox,oy))}) (attr through_hole)')
        for tag,name,y in [('reference',r,1.7),('value',part,3.4)]:
            body.append(f'(fp_text {tag} "{name}" (at 0 {y}) (layer "F.SilkS") hide (effects (font (size 1 1) (thickness 0.15))))')
        for _,k,n,x,y in group:
            net=f'(net {nets.index(n)} "{n}")' if n else ''
            body.append(f'(pad "{k}" thru_hole circle (at {x-ox:.4f} {oy-y:.4f}) (size 1.8 1.8) (drill 1) (layers "*.Cu" "*.Mask") {net})')
        body.append(')')
    for layer,n,w,coords in traces:
        for a,b in itertools.pairwise(coords):
            body.append(f'(segment (start {pos(a)}) (end {pos(b)}) (width {w}) (layer "{layer}.Cu") (net {nets.index(n)}))')
    for v in vias:
        body.append(f'(via (at {pos(v)}) (size 0.65) (drill 0.3) (layers "F.Cu" "B.Cu") (net 1))')
    for side in ['F','B']:
        path=' '.join('(xy '+pos(p)+')' for p in outline_points(.42)[:-1])
        body.append(f'(zone (net 1) (net_name "GND") (layer "{side}.Cu") (hatch edge 0.5) '
            f'(connect_pads (clearance 0.254)) (min_thickness 0.2032) '
            f'(fill yes (thermal_gap 0.254) (thermal_bridge_width 0.254)) (polygon (pts {path})))')
    from legend import art
    for side,width,points in art():
        layer=f'{side}.SilkS'
        if width:
            for p,q in itertools.pairwise(points):
                body.append(f'(gr_line (start {pos(p)}) (end {pos(q)}) (layer "{layer}") (width {width}))')
        else:
            path=' '.join('(xy '+pos(p)+')' for p in points[:-1])
            body.append(f'(gr_poly (pts {path}) (layer "{layer}") (width 0) (fill solid))')
    (out/'HMI-04.kicad_pcb').write_text('\n'.join(body+[')']))
if __name__=='__main__':
    verify();kicad()
    with (out/'wiring.csv').open('w') as f:
        writer=csv.writer(f); writer.writerow(['Ref','Pad','Signal','X_mm','Y_mm']);writer.writerows(allpads)
