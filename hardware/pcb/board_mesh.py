"""Generate a standalone two-sided inspection GLB from the exported JLC photoplot."""
from pathlib import Path
import sys
from manifold3d import CrossSection as CS
from shapely import Point, union_all, orient_polygons
from film import P, read, polygons
import board as b
sys.path.insert(0,str(b.out.parent/'case'))
import export

def plate(g,z,h):
    rings=[]
    for poly in polygons(orient_polygons(g.simplify(.006, preserve_topology=True))):
        rings.extend([list(ring.coords)[:-1] for ring in (poly.exterior,*poly.interiors)])
    shape=CS(rings).extrude(h).translate((-32.75,-15,z))
    assert shape.volume()>0
    return shape

outline,layers=read(P/'HMI-04-JLC-Gerber.zip')
bores=union_all([Point(x,y).buffer(.5,quad_segs=20) for *_,x,y in b.pads])
vias=union_all([Point(p).buffer(.15) for p in b.vias])
holes=bores|vias
parts=[('HMI-04D / Core','112442',[plate(outline-holes,-.765,1.53)])]
for side,z,s in [('T',.765,1),('B',-.765,-1)]:
    copper,ink,mask=[layers['G'+side+k] for k in ('L','O','S')]
    def surface(geom,h,d):
        return [plate(geom,z+(h if s==1 else -h-d),d)]
    parts.extend([(side+' / Mask','172a4c',surface(outline-copper-mask,0,.026)),
                  (side+' / Copper under mask','1c417e',surface(copper-mask-vias,0,.035)),
                  (side+' / Annuli','dca54c',surface((copper&mask)-bores,0,.035)),
                  (side+' / Tented vias','0d2341',surface(vias,0,.019)),
                  (side+' / esp_bt2airplay white legend','fffef7',surface(ink,.035,.012))])
export.save(str((P/'HMI-04D.glb').resolve()),parts)
