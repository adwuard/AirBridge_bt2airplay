"""HMI-04D outline in mm with tangent arcs. Datum is the lower left of the bounding box."""
import math

def contour(d=0):
    # Offsetting a concave corner increases its radius. Angles follow PCBA top view.
    return [(1.50,d),(63.10,d),(90,65.5-d,2.40),(65.5-d,27.60),
            (90,63.10,30-d),(1.5,30-d),(90,d,28.50),(d,26.95),
            (90,1.40,25.55+d),(22.05,25.55+d),(-90,23.25+d,24.35),
            (23.25+d,5.65),(-90,22.05,4.45-d),(1.4,4.45-d),
            (90,d,3.05),(d,1.5),(90,1.5,d)]

def outline_points(d=0, steps=20):
    result=[]
    for part in contour(d):
        if len(part)==2:
            result.append(part)
            continue
        angle,x,y=part
        a,b=result[-1]
        k=1 if angle==90 else -1
        cx,cy=(a+x-k*(y-b))/2,(b+y+k*(x-a))/2
        for n in range(1,steps):
            t=math.radians(n*angle/steps)
            result.append((cx+(a-cx)*math.cos(t)-(b-cy)*math.sin(t),
                           cy+(a-cx)*math.sin(t)+(b-cy)*math.cos(t)))
        result.append((x,y))
    return result

# Via drill 0.30 / land 0.65. Keep via holes away from long silk runs and exposed pads.
vias=[(1.52,2.24),(1.52,26.48)]
RESET_X, RESET_Y = 57.5,24.8
for x in (7.85,15.47,23.09,30.71,38.33,45.95,53.57,60.4):
    vias.extend([(x,.94),(x,29.06)])
vias += [(24.2,y) for y in (6.0,10.5,15,19.5,24)]
vias += [(64.5,y) for y in (4.30,9.65,15,20.35,25.70)]
vias += [(52.35,y) for y in (4.3,10.95,15,20.35,24.7)]
vias += [(31.4,24.4),(44.6,24.4),(32.1,4.35),(39.6,4.35),(47.2,4.35)]
