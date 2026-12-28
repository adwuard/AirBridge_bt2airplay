"""Rebuild AB-04 in an empty folder in the native EasyEDA Pro eprj3 format.
Source of truth: board.py, dimensions in mm. Run on a new output dir only.
See https://github.com/easyeda/easyeda-eprj3-format for the project schema.
"""
import argparse, json, hashlib, datetime, time
from pathlib import Path
import board as b

NAME='AirBridge-AB04'
SCH='HMI'
PAGE='Connectors'
PCB='HMI-04'
when=int(time.time()*1000)
stamp=datetime.datetime.fromtimestamp(when/1000).strftime('%Y-%m-%d %H:%M:%S')
def uid(s): return hashlib.sha256((NAME+'/'+s).encode()).hexdigest()[:16]
def js(data):return json.dumps(data,ensure_ascii=False,separators=(',',':'))
def mil(v):return round(v/.0254,5)
refs=['P1','P2','J2','SW1','SW2']
nets=['','3V3','GND','SCL','SDA','KEY','EN']
names=['WROVER-IE A','WROVER-IE B','OLED I2C','B3F-1000','B3F-1000']
fpnames=['P2.54-1x19','P2.54-1x19','P2.54-1x4','B3F-6x6','B3F-6x6']
pins=[
 '5V CMD D3 D2 IO13 GND IO12 IO14 RGB27 IO26 IO25 IO33 IO32 IO35 IO34 VN VP EN 3V3'.split(),
 'CLK D0 D1 IO15 IO2 IO0 IO4 NC NC IO5 IO18 IO19 GND IO21 RX0 TX0 IO22 IO23 GND'.split(),
 ['GND','3V3','SCL','SDA'],['A1','A2','B1','B2'],['A1','A2','B1','B2']]
def rows(i):return [p for p in b.allpads if p[0]==refs[i]]
def idpart(i):return 'pid'+uid('part'+refs[min(i,3)])
def idsym(i):return uid('symbol'+refs[min(i,3)])
def idfp(i):return uid('fp'+fpnames[i])
def iddev(i):return uid('dev'+refs[min(i,3)])
def anchor(i):return ((4.04,27.70),(4.04,2.3),(34.19,24.46),(59,15),(b.RESET_X,b.RESET_Y))[i]
def index():
    def item(kind,**kw):
        idx=uid(kind)
        return {idx:dict(uuid=idx,**kw)}
    version=dict(source='',version=str(when),updateTime=when)
    profile=dict(boards=item('board',title='AB-04',zIndex=1),
        schematics=item('sch',name=SCH,board=uid('board'),**version),
        sheets=item('page',title=PAGE,schematic_uuid=uid('sch'),zIndex=1,**version),
        pcbs=item('pcb',title=PCB,board=uid('board'),parent_uuid='',**version),
        panels={},blockSymbols={},simSchematics={},simulations={},owner=dict(uuid=''))
    return dict(name=NAME,owner_uuid='',creator_uuid='',modifier_uuid='',created_at=stamp,updated_at=stamp,
        content='',archive=False,cbb_project=0,thumb='',ticket=1,g_ticket=1,boards=[],block_symbol_attrs_groups={},
        default_sheet='',branch_uuid='',pcb_count=1,format='folder',profile=profile,
        config=dict(defaultSheet='',settings={}))
class File:
    def __init__(self):self.lines=[]
    def doc(self,kind,u,title,**meta):
        self.lines.append(js(dict(type='DOCHEAD'))+'||'+js(dict(docType=kind,uuid=u,client=uid('client'),
            updateTime=when,version=str(when),editVersion='2.3.0',user={}))+'|')
        self.kind=kind
        self.n=0
        self.atom('META','META',title=title,source='',**meta)
    def atom(self,t,k=None,**data):
        if self.kind in ('SYMBOL','SCH_PAGE') and t in ('RECT','ATTR','COMPONENT','TEXT','PIN','LINE','WIRE'):
            data['yAxisDirection']='up'
        self.n+=1
        if k is None:k='e'+str(self.n)
        if isinstance(k,list): k=js([t]+k)
        self.lines.append(js(dict(type=t,ticket=self.n,id=k))+'||'+js(data)+'|')
        return k
    def write(self,p):
        p.parent.mkdir(exist_ok=True,parents=True)
        p.write_text('\n'.join(self.lines)+'\n',encoding='utf-8')

def layers(f,lib=False):
    fixed='TOP BOTTOM TOP_SILK BOT_SILK TOP_SOLDER_MASK BOT_SOLDER_MASK TOP_PASTE_MASK BOT_PASTE_MASK TOP_ASSEMBLY BOT_ASSEMBLY OUTLINE MULTI DOCUMENT MECHANICAL'.split()
    other='HOLE COMPONENT_SHAPE COMPONENT_MARKING PIN_SOLDERING PIN_FLOATING COMPONENT_MODEL 3D_SHELL_OUTLINE 3D_SHELL_TOP 3D_SHELL_BOTTOM DRILL_DRAWING OTHER TOP_STIFFENER BOTTOM_STIFFENER'.split()
    colors='ff3030 326bff ffdf57 51dfc2 993c9b 6c398c a5a5a5 8e8899 5083a0 408e60 ff43bd e7cb9d e4e8ee 94b1ba'.split()
    for i,t in enumerate(fixed+['SIGNAL']*32+other+['SUBSTRATE'],1):
        if i==60:i=361
        color=colors[i-1] if i<=14 else '8f9aab'
        layer_name=t.title().replace('_',' ')+' Layer' if t!='SIGNAL' else 'Inner'+str(i-14)
        if i==361:layer_name='Dielectric1'
        enabled=i<=14 or i in (47,48,49,50,51,53,54,55,56,57)
        f.atom('LAYER',[i],layerId=i,layerType=t,layerName=layer_name,use=enabled,show=i in (1,2,3,11,12,47,48),
            locked=False,activeColor='#'+color,activateTransparency=1,
            inactiveColor='#'+''.join('%02x'%(v//2) for v in bytes.fromhex(color)),inactiveTransparency=1)
    if not lib:
        for lid,mm,z in [(3,0,1),(7,0,2),(5,.01,3),(1,.035,1000),(361,1.51,1001),(2,.035,9000),(6,.01,10000),(8,0,10001),(4,0,10002)]:
            f.atom('LAYER_PHYS',[lid],material='FR4' if lid==361 else None,thickness=mil(mm),
                permittivity=4.5 if lid==361 else None,lossTangent=0 if lid==361 else None,isKeepIsland=True,zIndex=z)
    f.atom('ACTIVE_LAYER','ACTIVE_LAYER',layerId=1)
    f.atom('CANVAS','CANVAS',originX=0,originY=0,unit='mm',gridXSize=mil(.5),gridYSize=mil(.5),
        snapXSize=mil(.05),snapYSize=mil(.05),altSnapXSize=mil(.01),altSnapYSize=mil(.01),
        gridType='GRID',multiGridType='NONE',multiGridRatio=5,highlightValue=.5,layerBrightness='NORMAL')

def pa(f,owner,key,value):
    return f.atom('ATTR',parentId=owner,layerId=3,groupId=0,x=None,y=None,key=key,value=value,
        keyVisible=False,valueVisible=False,fontFamily='default',fontSize=40,strokeWidth=6,bold=False,italic=False,
        origin='LEFT_BOTTOM',angle=0,reverse=False,expansion=0,mirror=False,locked=False,zIndex=f.n)
def footprint(f,i):
    f.doc('FOOTPRINT',idfp(i),fpnames[i],tags=[],description=fpnames[i])
    layers(f,True)
    x0,y0=anchor(i)
    for ref,k,n,x,y in rows(i):
        f.atom('PAD','pad'+k,groupId=0,netName='',layerId=12,num=k,centerX=mil(x-x0),centerY=mil(y-y0),
            padAngle=0,hole=dict(holeType='ROUND',width=mil(1),height=mil(1),cornerRadius=0),
            defaultPad=dict(padType='ELLIPSE',width=mil(1.8),height=mil(1.8)),specialPad=[],padOffsetX=0,padOffsetY=0,
            relativeAngle=0,plated=True,padType='NORMAL',topSolderExpansion=mil(.07),bottomSolderExpansion=mil(.07),
            topPasteExpansion=None,bottomPasteExpansion=None,locked=False,zIndex=f.n,
            connectMode=None,spokeSpace=None,spokeWidth=None,spokeAngle=None,padLen=0)
    pa(f,'','Footprint',fpnames[i]);pa(f,'','Designator',refs[i].rstrip('12')+'?')

def library(f):
    for i in range(4):symbol(f,i)
    for i in [0,2,3]:footprint(f,i)
    for i,ref in enumerate(refs[:4]):
        attrs={'Symbol':idsym(i),'Footprint':idfp(i),'Designator':ref.rstrip('12')+'?',
            'Name':names[i],'Value':names[i],'Convert to PCB':'yes','Add into BOM':'yes'}
        f.doc('DEVICE',iddev(i),names[i],tags=[],images=[],attributes=attrs)
def pcb(f):
    f.doc('PCB',uid('pcb'),PCB,parent='',board=uid('board'),zIndex=None)
    layers(f)
    for net in nets:
        f.atom('NET',[net],netType=None,specialColor=None,retLine=True,differentialName=None,
            isPositiveNet=False,equalLengthGroupName=None)
    for i,ref in enumerate(refs):
        cid=uid('cmp/'+ref)
        attrs={'Unique ID':'gge'+str(i+1),'Group ID':'','Channel ID':f'$1I{i+1}','Reuse Block':'',
            'DeviceName':js(dict(uuid=iddev(i),name=names[i],source=''))}
        x,y=anchor(i)
        f.atom('COMPONENT',cid,partitionId='',groupId=0,layerId=1,x=mil(x),y=mil(y),angle=0,
            attrs=attrs,locked=False,zIndex=-1,pinSwap=False,pinSwapInfo={cid+'pad'+r[1]:dict(pinClass='',differentialPairClass='') for r in rows(i)},footprintPrimitives=True)
        for j,(k,v) in enumerate([('Footprint',idfp(i)),('Designator',ref),('Device',iddev(i))]):
            lid=f'e{len(rows(i))+64+j}' if j!=2 else 'device'
            f.atom('ATTR',cid+lid,partitionId='',groupID=0,parentId=cid,layerId=3,x=None,y=None,
                key=k,value=v,keyVisible=False,valueVisible=False,fontFamily='default',fontSize=40,
                strokeWidth=6,bold=0,italic=0,origin='LEFT_BOTTOM',angle=0,reverse=False,expansion=0,
                mirror=False,locked=False,zIndex=-1,specialColor=None)
        for _,k,n,x,y in rows(i):
            f.atom('PAD_NET',[cid,k,'pad'+k],partitionId='',padNet=n,padLen=None,propagationDelay=None,attrsMap={})
    def outline(offset):
        pts=b.contour(offset)
        data=[mil(v) for v in pts[0]]
        for point in pts[1:]:
            if len(point)==2:data.extend(['L',*map(mil,point)])
            else:data.extend(['ARC',point[0],*map(mil,point[1:])])
        return data
    f.atom('POLY',uid('board-outline'),partitionId='',groupId=0,netName='',layerId=11,width=mil(.1),
           path=outline(0),locked=False,zIndex=-1,polyType='BOARD_OUTLINE')
    for x,y in b.vias:
        f.atom('VIA',uid('stitch'+str((x,y))),partitionId='',groupId=0,locked=False,netName='GND',
            ruleName='',centerX=mil(x),centerY=mil(y),holeDiameter=mil(.3),viaDiameter=mil(.65),
            viaType='NORMAL',topSolderExpansion=-1000,bottomSolderExpansion=-1000,unusedInnerLayers=[])
    for layer in (1,2):
        f.atom('POUR',uid('pour'+str(layer)),partitionId='',groupId=0,netName='GND',layerId=layer,
            width=.2,name='GND / '+('TOP' if layer==1 else 'BOTTOM'),order=0,path=[outline(.42)],
            pourType=dict(pourType='SOLID',fineness=8),keepIsland=False,locked=False,zIndex=-1)
    from legend import art
    for i,(side,w,pts) in enumerate(art()):
        data=[mil(c) for pt in pts for c in pt]
        data.insert(2,'L')
        opts=dict(partitionId='',groupId=0,netName='',layerId=dict(F=3,B=4)[side],locked=False,zIndex=-1)
        if w:
            f.atom('POLY',uid('ink'+str(i)),**opts,width=mil(w),path=data,polyType='NORMAL')
        else:
            f.atom('FILL',uid('ink'+str(i)),**opts,width=.2,fillStyle='SOLID',path=[data],
                isBridgingCopper=False,networkList=[],refs=[])
    for layer,net,w,pts in b.traces:
        for (x,y),(a,c) in zip(pts,pts[1:]):
            f.atom('LINE',uid('trace'+str(f.n)),partitionId='',groupId=0,netName=net,layerId={'F':1,'B':2}[layer],
                startX=mil(x),startY=mil(y),endX=mil(a),endY=mil(c),width=mil(w),locked=False,zIndex=-1)

def sa(f,p,k,v,x=None,y=None,show=False,size=9,align='LEFT_MIDDLE',**kw):
    f.atom('ATTR',uid('attr'+str(f.n)+p+k),parentId=p,key=k,value=v,keyVisible=False,valueVisible=show,x=x,y=y,
        rotation=0,color=None,fillColor=None,fontFamily=None,fontSize=size,underline=False,italic=False,
        fontWeight=False,align=align,zIndex=f.n,locked=False,**kw)
def symbol(f,i):
    f.doc('SYMBOL',idsym(i),names[i],description=names[i],tags=[],docType=2)
    f.atom('CANVAS','CANVAS',originX=0,originY=0)
    part=idpart(i); height=len(pins[i])*20
    f.atom('PART',part,BBOX=[-50,10-height,50,10],title='')
    common=dict(partId=part,groupId='')
    f.atom('RECT','box',**common,locked=False,zIndex=1,dotX1=-50,dotY1=10-height,dotX2=50,dotY2=10,
        radiusX=2,radiusY=2,rotation=0,strokeColor=None,strokeStyle='SOLID',fillColor=None,
        strokeWidth=1,fillStyle='NONE')
    s=1 if i<2 else -1
    for j,pin in enumerate(pins[i]):
        y=-20*j
        p=f.atom('PIN','pin'+str(j+1),**common,locked=False,zIndex=f.n,display=True,x=s*70,y=y,
            length=20,rotation=180 if s==1 else 0,color=None,pinShape='NONE')
        sa(f,p,'Pin Name',pin,s*42,y,True,10,'RIGHT_MIDDLE' if s==1 else 'LEFT_MIDDLE',**common)
        sa(f,p,'Pin Number',str(j+1),s*60,y+2,True,8,'CENTER_BOTTOM',**common)
        sa(f,p,'Pin Type','Passive',**common)
    sa(f,'','Name',names[i],**common)
    sa(f,'','Designator',refs[i].rstrip('12')+'?',**common)

def schematic(f):
    f.doc('SCH_PAGE',uid('page'),PAGE,schematic=uid('sch'),zIndex=1)
    f.atom('CANVAS','CANVAS',originX=0,originY=0)
    def text(x,y,label,size=12,color='#25456A'):
        f.atom('TEXT',uid('text'+str(f.n)),x=x,y=y,rotation=0,value=label,fontSize=size,color=color,fillColor=None,
            fontFamily=None,fontWeight=False,italic=False,strikeout=False,underline=False,align='LEFT_MIDDLE',
            locked=False,zIndex=f.n)
    text(65,-45,'esp_bt2airplay   /   AB-04      •      WROVER-IE    +    SSD1306',22)
    text(65,-78,'HMI-04D    /     65.50 × 30.00 mm     /     2 layers     /     1.60 mm FR-4',12)
    text(65,-575,'P1  /  P2     2.54 mm pitch     ·     25.40 mm row spacing     ·     pin 1 at USB-C end')
    text(65,-601,'J2     3.3 V only     ·     SDA = GPIO21     ·     SCL = GPIO22     ·     pull-ups on OLED module')
    text(65,-627,'SW1     GPIO26 to GND     ·     internal pull-up     ·     pads 1 and 4 isolated on both switches')
    text(65,-677,'GND     P1.6  /  P2.13  /  P2.19     +     38 vias     ·     30 isolated header pads',10)
    text(65,-703,'GitHub     /     github.com/adwuard/esp_bt2airplay',10,'#315B99')
    for i,(x,y) in enumerate([(120,-160),(410,-160),(815,-160),(815,-305),(815,-455)]):
        ref=refs[i];s=1 if i<2 else -1
        cid=uid('sch/'+ref)
        attrs=dict(Footprints='[]',Devices='[]',Symbols='[]',pinClass={},differentialPairClass={},
             DeviceName=js(dict(uuid=iddev(i),name=names[i],source='')),
             FootprintName=js(dict(uuid=idfp(i),name=fpnames[i],source='')),
             SymbolName=js(dict(uuid=idsym(i),name=names[i],source='')))
        f.atom('COMPONENT',cid,partId=idpart(i),x=x,y=y,rotation=0,isMirror=False,attrs=attrs,zIndex=f.n,locked=False)
        for k,v in [('Symbol',idsym(i)),('Device',iddev(i)),('Footprint',idfp(i)),('Unique ID','gge'+str(i+1))]:
            sa(f,cid,k,v)
        sa(f,cid,'Designator',ref,x-50,y+48,True,14)
        sa(f,cid,'Name',names[i],x-50,y+27,True,11)
        for _,k,n,_,_ in rows(i):
            start=x+s*70;end=x+s*160;hy=y-20*(int(k)-1)
            if not n:
                sa(f,cid+'-pin'+k,'NO_CONNECT','yes',start,hy,True,None,'LEFT_BOTTOM')
                continue
            w=f.atom('WIRE',uid('wire'+ref+k),zIndex=f.n)
            f.atom('LINE',uid('segment'+ref+k),startX=start,startY=hy,endX=end,endY=hy,lineGroup=w,
                fillColor=None,fillStyle=None,strokeColor=None,strokeStyle=None,strokeWidth=None)
            sa(f,w,'NET',n,start+s*52,hy,True,10,'CENTER_BOTTOM')
    text(755,-250,'GND   3V3   SCL   SDA',10)
    text(765,-393,'Pair / Wi-Fi',10)
    text(765,-541,'Hardware reset · P1.18',10)
    text(65,-651,'SW2     EN to GND     ·     normally open     ·     5V at P1.1 is not routed to J2',11)

def generate(out):
    b.verify()
    if (out/(NAME+'.eprj3')).exists():raise FileExistsError('Choose an empty folder to protect your edits.')
    out.mkdir(exist_ok=True,parents=True)
    (out/(NAME+'.eprj3')).write_text(json.dumps(index(),indent=2),encoding='utf-8')
    root=out/'sch'/SCH
    f=File();library(f);pcb(f);f.write(out/'pcb'/(PCB+'.epcb2'))
    f=File();library(f);schematic(f);f.write(root/(PAGE+'.esch2'))
    f=File();f.doc('SCH',uid('sch'),SCH,board=uid('board'),zIndex=None);f.write(root/(SCH+'.ecfg'))
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('dest',type=Path)
    generate(p.parse_args().dest/NAME)
