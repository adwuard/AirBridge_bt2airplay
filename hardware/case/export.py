from electronics import lettering
"""GLB inspection models. Authoring dimensions in mm, glTF storage in metres."""
import json
from electronics import *
from model import *
from ab04_paths import MODELS
def save(name,groups,assemblies=()):
    raw=bytearray()
    doc=dict(asset=dict(version='2.0',generator='AB-04 fit study'),scene=0,scenes=[dict(nodes=[])],
             nodes=[],meshes=[],materials=[],accessors=[],bufferViews=[],buffers=[])
    def acc(a,kind):
        idx=len(doc['accessors'])
        pos=kind=='VEC3'
        doc['bufferViews'].append(dict(buffer=0,byteOffset=len(raw),byteLength=a.nbytes,
                                      target=34962 if pos else 34963))
        doc['accessors'].append(dict(bufferView=idx,componentType=5126 if pos else 5125,
                count=len(a),type=kind,min=np.atleast_1d(a.min(axis=0)).tolist(),
                max=np.atleast_1d(a.max(axis=0)).tolist()))
        raw.extend(a.tobytes())
        return idx
    for label,col,objs in groups:
        vs=[];fs=[];n=0
        for m in objs:
            mesh=m.to_mesh()
            p=mesh.vert_properties[:,:3]
            vs.append(p);fs.append(mesh.tri_verts+n);n+=len(p)
        xyz=np.vstack(vs)[:,[0,2,1]]*np.array([.001,.001,-.001])
        ids=np.vstack(fs).ravel().astype('<u4')
        assert ids.max()<len(xyz) and len(ids)%3==0 and np.isfinite(xyz).all()
        j=len(doc['nodes'])
        c=[(b/255.)**2.2 for b in bytes.fromhex(col)]+[1.]
        metal=.98 if col==ANT_COPPER else .56 if col in ['dca54c','b8c1c6','bfc2bc','d9a348'] else .02
        doc['materials'].append(dict(name=col,pbrMetallicRoughness=dict(baseColorFactor=c,
                        metallicFactor=metal,roughnessFactor=.29 if col==ANT_COPPER else .42)))
        doc['scenes'][0]['nodes'].append(j)
        doc['nodes'].append(dict(mesh=j,name=label))
        doc['meshes'].append(dict(name=label,primitives=[dict(attributes={'POSITION':acc(xyz.astype('<f4'),'VEC3')},
                                                   indices=acc(ids,'SCALAR'),material=j)]))
    # Meshes use one assembly coordinate frame. Parenting them makes
    # moving Coax in a glTF editor move both terminations along with it.
    index={n['name']:j for j,n in enumerate(doc['nodes'])}
    roots=doc['scenes'][0]['nodes']
    for bundle in assemblies:
        parent,*children=[index[label] for label,_,_ in bundle]
        doc['nodes'][parent]['children']=children
        for child in children:roots.remove(child)
    doc['buffers'].append(dict(byteLength=len(raw)))
    desc=json.dumps(doc,separators=(',',':')).encode()
    desc+=b' '*(-len(desc)%4)
    size=28+len(desc)+len(raw)
    blob=struct.pack('<4sIIII',b'glTF',2,size,len(desc),0x4e4f534a)+desc+struct.pack('<II',len(raw),0x004e4942)+raw
    assert len(blob)==size and size%4==0
    dest = MODELS / name
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_bytes(blob)
    print(name,size)
def kit():
    return [('WROVER-IE '+c,c,ms) for c,ms in devkit().items()]
if __name__=='__main__':
    save('WROVER-IE.glb',kit())
    items=kit()
    wire=pigtail()
    gold='dca54c'; dark='191b21'
    items+=[('2x19 insulators',dark,[rect(x,y,2.51,2.54,5.24,2.5,.35) for x,y in pinxy()]),
            ('38 pins',gold,[rect(x,y,.64,.64,2.9,10.6) for x,y in pinxy()]),
            ('HMI-04','173f86',[upperpcb()]),('HMI legend','fffdf2',[hmi_ink()]),
            ('Annuli',gold,[disc(x,y,12.8,1.8,.05,28)-disc(x,y,12.75,1,.3,28) for x,y in pinxy()]),
            ('Switch',dark,[parts()['switch']]),
            ('Reset switch',dark,[parts()['reset']]),
            ('Switch shields','b8c1c6',[rect(x,y,5.85,5.85,16.2,.09)-disc(x,y,16.1,3.7,.3) for x,y in [(RX,RY),(BUTTON_X,0)]]),
            ('Switch pads',gold,[disc(x,y,12.8,1.8,.035)-disc(x,y,12.7,1,.3) for x,y in switch_pins()]),
            ('Switch pins','babdc2',[rect(x,y,.7,.3,9.65,3.7) for x,y in switch_pins()]),
            ('OLED strip',gold,j2_pins())]
    display=[('OLED PCB','152433',[oled_pcb()]),('SSD1306','070a13',[oled_glass()])]
    display.extend(('OLED '+label,color,ms) for label,color,ms in oled_details())
    display.append(('OLED legend','eef2e9',[g for i,name in enumerate(('GND','3V3','SCL','SDA'))
        for g in lettering(name,DISPLAY_X-3.81+2.54*i,DISPLAY_Y+10.14,OLED_BASE+OLED_THICK+.015,.85)]))
    save('OLED.glb',display+[('OLED strip',gold,j2_pins())])
    save('Light-guide.glb',[('RGB window','eff5fa',[diffuser()])])
    items.extend(display)
    # Attach both foam and adhesive to the HMI, never to the removable coax.
    pad=[(name,color,[solid]) for name,color,solid in eva_pad()]
    hmi=[next(item for item in items if item[0]=='HMI-04'),*pad]
    items.extend(pad)
    items.extend((label,color,[solid]) for label,color,solid in wire)
    data=np.frombuffer((HERE/'screen.raw').read_bytes()[1024:],np.uint8).reshape(8,128)
    items.append(('Demo screen','deffff',[rect(DISPLAY_X+(x-63.5)*OLED_PITCH,DISPLAY_Y+(31.5-y)*OLED_PITCH,
                 .161,.161,GLASS_TOP+.002,.007) for y in range(64) for x in range(128) if data[y//8,x]&(1<<(y%8))]))
    save('Stack.glb',items,[wire,hmi])
    items+=[('Bottom','f2f2ea',[base()]),('T18R cable tie','292e39',[cable_tie()]),
            ('Shell','f2f2ea',[top()]),('SMA key','e03231',[saddle()]),
            ('Keycap','e03231',[cap()]),('Reset cap','f2f2ea',[reset_cap()]),('RGB window','f0f6fc',[diffuser()])]
    palette=dict(blue='1856c8',graphite='202430',white='f2f2ea',red='e63137')
    for n,m in armor().items():items.append((n,palette[n.split('-')[1]],[m]))
    antenna=short_antenna()
    items.extend((label,color,[solid]) for label,color,solid in antenna)
    save('AB04.glb',items,[wire,antenna,hmi])
