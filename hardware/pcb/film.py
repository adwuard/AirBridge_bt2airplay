"""Read the actual JLC photoplot, not original artwork. Units mm, origin lower left."""
from collections import Counter
import re, sys
from pathlib import Path
from zipfile import ZipFile
from gerbonara import GerberFile
from gerbonara.graphic_objects import Line, Arc, Flash, Region
from shapely import box, Point, Polygon, LineString, union_all
from shapely.affinity import scale
from PIL import Image, ImageDraw, ImageFilter, ImageChops, ImageOps
import numpy as np
import zxingcpp
import board as b
from legend import URL
def path(o):
    if isinstance(o,Arc):
        return [(o.x1,o.y1)]+[(l.x2,l.y2) for l in o.approximate(max_error=.0007)]
    return [(o.x1,o.y1),(o.x2,o.y2)]
def primitive(o):
    assert o.polarity_dark
    if isinstance(o,Flash):return Point(o.x,o.y).buffer(o.aperture.diameter/2,quad_segs=42)
    if isinstance(o,Region):
        assert not any(o.arc_centers)
        return Polygon(o.outline).buffer(0)
    return LineString(path(o)).buffer(o.aperture.diameter/2,quad_segs=18)
def read(zpath):
    with ZipFile(zpath) as z:
        assert z.testzip() is None, 'Corrupt Gerber archive'
        def raw(ext):
            name,=[n for n in z.namelist() if n.endswith(ext)]
            return z.read(name).decode()
        drill=raw('Drill_PTH_Through.DRL')
        assert 'METRIC' in drill
        tools={k:float(v) for k,v in re.findall(r'^T(\d+)C([\d.]+)',drill,re.M)}
        holes=[]
        for l in drill.splitlines():
            if re.fullmatch(r'T\d+',l):d=tools[l[1:]]
            if m:=re.match(r'^X([\d.]+)Y([\d.]+)',l): holes.append((*map(float,m.groups()),d))
        layers={e:GerberFile.from_string(raw('.'+e)).objects for e in ['GKO','GTL','GBL','GTO','GBO','GTS','GBS']}
    edges=layers.pop('GKO')
    assert len(edges)==16 and sum(isinstance(o,Arc) for o in edges)==8
    outline=Polygon([p for o in edges for p in path(o)])
    assert outline.is_valid and outline.hausdorff_distance(Polygon(b.edge))<.003
    assert Counter(holes)==Counter([(*p,.3) for p in b.vias]+[(x,y,1) for *_,x,y in b.pads])
    for k in ['GTS','GBS']:
        assert Counter((o.x,o.y,o.aperture.diameter) for o in layers[k] if hasattr(o.aperture,'diameter'))==Counter((x,y,1.94) for *_,x,y in b.pads)
    plots={k:union_all([primitive(o) for o in objs]) for k,objs in layers.items()}
    return outline,plots
def verify(outline,plots):
    all_vias=union_all([Point(p).buffer(.15) for p in b.vias])
    for k in 'TB':
        cu,ink,mask=[plots['G'+k+suffix] for suffix in ('L','O','S')]
        assert outline.contains(cu) and outline.contains(ink)
        d1,d2,d3,d4=cu.distance(outline.boundary),ink.distance(mask),ink.distance(all_vias),ink.distance(outline.boundary)
        parts=list(cu.geoms)
        g=next(g for g in parts if g.contains(Point(34.52,2.30)))
        print('G'+k,'copper edge, ink vs mask, drill, edge:',*[round(d,3) for d in (d1,d2,d3,d4)],'mm; copper %.1f%%'%(100*cu.area/outline.area))
        assert d1>.38 and d2>.16 and d3>.14 and d4>.25
        assert all(g.contains(Point(p)) for p in b.vias), [p for p in b.vias if not g.contains(Point(p))]
        pads=b.allpads if k=='T' else b.pads
        targets={'T':{'SCL','3V3','EN'},'B':{'SDA','KEY'}}[k]|{'GND'}
        assigned=[]
        for i,grp in enumerate(parts):
            found=[(r,nm,n) for r,nm,n,x,y in pads if grp.contains(Point(x,y))]
            if not found:raise ValueError(('Floating copper',k,grp.bounds,grp.area))
            ns={n for r,num,n in found}
            assert len(ns)==1,(k,found)
            net=next(iter(ns))
            if net in targets:assert len(found)==sum(n==net for r,num,n,x,y in pads),(k,found)
            else:assert len(found)==1,(k,found)
            assigned+=found
        assert Counter(assigned)==Counter((r,num,n) for r,num,n,x,y in pads)
        print(len(parts),'copper regions, 0 isolated islands, all ground vias connected')
def polygons(g):
    if g.is_empty:return
    if g.geom_type=='Polygon':yield g
    elif hasattr(g,'geoms'):
        for a in g.geoms:yield from polygons(a)
def raster(g,s):
    mask=Image.new('L',(round(65.5*s),30*s))
    d=ImageDraw.Draw(mask)
    for a in sorted(polygons(g),key=lambda p:-p.area):
        for loop,fill in [(a.exterior,255)]+[(h,0) for h in a.interiors]:
            d.polygon([(round(x*s),round((30-y)*s)) for x,y in loop.coords],fill)
    return mask
def render(outline,plots,k,s=64):
    face,cu,ink,openings=[raster(g,s) for g in (outline,plots['G'+k+'L'],plots['G'+k+'O'],plots['G'+k+'S'])]
    W,H=face.size
    base=Image.new('RGB',(W,H),'#0b1830')
    base.paste('#16386c',mask=cu)
    ridges=ImageChops.subtract(cu,ImageChops.offset(cu,1,2)).filter(ImageFilter.GaussianBlur(1.2))
    base.paste('#315084',mask=ridges)
    base.paste('#12203c',mask=openings)
    draw=ImageDraw.Draw(base)
    def dot(x,y,r,color):
        cx=x*s;cy=(30-y)*s;rr=r*s
        draw.ellipse((cx-rr,cy-rr,cx+rr,cy+rr),color)
    for x,y in b.vias:
        for r,col in [(.217,'#17315a'),(.166,'#0b213f'),(.126,'#07132b')]:dot(x,y,r,col)
    pads=Image.new('L',(W,H));mask_draw=ImageDraw.Draw(pads)
    for *_,x,y in b.pads:
        x,y=x*s,(30-y)*s
        mask_draw.ellipse((x-.90*s,y-.90*s,x+.90*s,y+.90*s),255)
    # Approximate a deep blue mask and ENIG annuli under a soft linear light.
    ramp=np.linspace(0,1,W)
    value=np.interp(ramp,[0,.22,.42,.68,.86,1],[.07,.88,.27,.81,.26,.72])
    gold=np.column_stack([191+64*value,132+95*value,57+94*value])
    base.paste(Image.fromarray(gold.astype('uint8')[None,:,:]).resize((W,H)),mask=pads)
    for *_,x,y in b.pads:
        dot(x,y,.55,'#835427');dot(x,y,.49,'#081425')
    base.paste('#fcfcf4',mask=ink)
    base.putalpha(face)
    if k=='B':base=ImageOps.mirror(base)
    return base
def present(img,s):
    marg=int(2.4*s)
    res=Image.new('RGB',(img.width+marg*2,img.height+marg*2),'#edf0f4')
    a=img.getchannel('A')
    res.paste('#9ea9b6',(marg,marg+int(s*.53),marg+img.width,marg+int(s*.53)+img.height),a)
    res=res.filter(ImageFilter.GaussianBlur(.57*s))
    res.paste('#101f37',(marg,marg+int(s*.26),marg+img.width,marg+int(s*.26)+img.height),a)
    res.paste(img,(marg,marg),a)
    return res
def proof(zpath=b.gerber,dest=b.work,s=64):
    outline,plots=read(zpath)
    dest.mkdir(parents=True,exist_ok=True)
    pair=[]
    for k in ['T','B']:
        render_img=render(outline,plots,k,s)
        result=present(render_img,s)
        img=result.resize((2094,1044),Image.Resampling.LANCZOS)
        img.save(dest/('front.png' if k=='T' else 'back.png'))
        pair.append(img.resize((1140,568),Image.Resampling.LANCZOS))
    both=Image.new('RGB',(1140,1136),'white')
    both.paste(pair[0]);both.paste(pair[1],(0,568));both.save(dest/'proof.png')
    decoded=zxingcpp.read_barcode(pair[1])
    assert decoded and decoded.text==URL
    print('Back silkscreen QR matches legend.py')
    verify(outline,plots)
if __name__=='__main__':
    proof(Path(sys.argv[1]) if len(sys.argv)>1 else b.gerber,Path(sys.argv[2]) if len(sys.argv)>2 else b.work)
