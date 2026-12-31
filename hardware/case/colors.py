"""3MF Core: one build item with four positive, co-registered material regions."""
from model import *
from xml.etree import ElementTree as E
from zipfile import ZipFile, ZIP_DEFLATED
colors = [('Graphite','#202430'),('Blue','#1856C8'),('Ivory','#F2F2EA'),('Red','#E63137')]
lookup={'graphite':0,'blue':1,'white':2,'red':3,'yellow':3}
models=[M() for _ in colors]
for name,m in armor().items():
    models[lookup[name.split('-')[1]]]+=m.translate((0,0,-H))
assert abs(sum(m.volume() for m in models)-faceplate().volume())<.001
doc=E.Element('model',{'unit':'millimeter','xml:lang':'en-US','xmlns':'http://schemas.microsoft.com/3dmanufacturing/core/2015/02'})
E.SubElement(doc,'metadata',name='Title').text='AirBridge AB-04 - one-piece faceplate'
res=E.SubElement(doc,'resources')
mats=E.SubElement(res,'basematerials',id='1')
for name,hexcode in colors:E.SubElement(mats,'base',name=name,displaycolor=hexcode)
out=PARTS/'plate-regions'
out.mkdir(exist_ok=True, parents=True)
for i,((n,col),model) in enumerate(zip(colors,models)):
    mm=model.to_mesh()
    assert model.status()==Error.NoError
    stl(out/(n+'.stl'),model,allow_multiple=True)
    obj=E.SubElement(res,'object',id=str(i+2),type='model',name=n,pid='1',pindex=str(i))
    mesh=E.SubElement(obj,'mesh')
    v=E.SubElement(mesh,'vertices')
    for x,y,z in mm.vert_properties[:,:3]:
        E.SubElement(v,'vertex',x=f'{x:.6f}',y=f'{y:.6f}',z=f'{z:.6f}')
    t=E.SubElement(mesh,'triangles')
    for a,b,c in mm.tri_verts:E.SubElement(t,'triangle',v1=str(a),v2=str(b),v3=str(c))
obj=E.SubElement(res,'object',id='6',type='model',name='AB-04 Faceplate')
parts=E.SubElement(obj,'components')
for i in range(2,6):E.SubElement(parts,'component',objectid=str(i))
E.SubElement(E.SubElement(doc,'build'),'item',objectid='6',transform='1 0 0 0 1 0 0 0 1 50 25 0')
with ZipFile(PARTS/'03-faceplate-4C.3mf','w',ZIP_DEFLATED) as pkg:
    pkg.writestr('[Content_Types].xml','''<?xml version="1.0" encoding="UTF-8"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>
<Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/>
</Types>''')
    pkg.writestr('_rels/.rels','''<?xml version="1.0" encoding="UTF-8"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
<Relationship Target="/3D/3dmodel.model" Id="rel0" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>
</Relationships>''')
    pkg.writestr('3D/3dmodel.model',E.tostring(doc,encoding='utf-8',xml_declaration=True))
with ZipFile(PARTS/'03-faceplate-4C.3mf') as pkg:
    assert pkg.testzip() is None
    scene=E.fromstring(pkg.read('3D/3dmodel.model'))
    assert len(scene.findall('.//{*}item'))==1 and len(scene.findall('.//{*}component'))==4
