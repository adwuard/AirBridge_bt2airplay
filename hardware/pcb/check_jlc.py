"""Compare the client export, DRC/netlist snapshots and Gerbers with board.py."""
from collections import Counter
import json
from zipfile import ZipFile
from film import proof
import board as b

folder = b.out/'LCEDA'
expected = {(r,k):n for r,k,n,_,_ in b.allpads}
b.verify()
client = json.loads((folder/'checks.json').read_text())
for kind, record in client.items():
    assert {(ref,k):n for ref, pins in record['components'].items()
            for k,n in pins.items()} == expected, kind
assert client['sch']['drc'] == [] and client['pcb']['drc']['state']=='passed'
assert client['pcb']['drc']['totalCount']==0
with ZipFile(folder/'AirBridge-AB04.epro2') as z:
    assert z.testzip() is None
    lines = z.read('AirBridge-AB04.epru').decode().splitlines()
refs, nets, docs = {}, [], Counter()
via_match=[]
filled=0
pour_layers=[]
doc = ''
for line in lines:
    if '||' not in line: continue
    head, value = line.removesuffix('|').split('||',1)
    h = json.loads(head)
    v = json.loads(value) if value else {}
    if h['type']=='DOCHEAD':
        doc = v['docType']
        docs[doc] += 1
    if doc!='PCB': continue
    if h['type']=='VIA':
        assert v['netName']=='GND'
        via_match.append(tuple(round(v[k]*.0254,3) for k in ['centerX','centerY','viaDiameter','holeDiameter']))
    if h['type']=='POUR':
        assert v['netName']=='GND' and not v['keepIsland']
        pour_layers.append(v['layerId'])
    if h['type']=='POURED' and v['pourFill']:filled+=1
    if h['type']=='ATTR' and v['key']=='Designator':
        refs[v['parentId']] = v['value']
    if h['type']=='PAD_NET':
        _, part, pin, _ = json.loads(h['id'])
        nets.append((part,pin,v['padNet']))
assert docs['PCB']==docs['SCH_PAGE']==1 and docs['FOOTPRINT']==3
assert len(nets)==50 and {(refs[p],k):n for p,k,n in nets}==expected
print('Native single-file project / schematic / PCB: 50 pins match including NC')
assert sorted(pour_layers)==[1,2] and filled==2
assert Counter(via_match)==Counter((x,y,.65,.3) for x,y in b.vias)
proof(folder/'HMI-04-JLC-Gerber.zip',folder)
