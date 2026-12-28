// Orthographic renderer shared by the offline viewer and the compact preview.
// The depth and part buffers also make selection independent of depth ordering.
const specs = {
  '03':['03','装饰面板', 56,0,103, '四色区域连成一片。试合键帽后，再用薄可移胶贴合上壳。'],
  '01':['01','机甲上壳', 40,0,77, '正面 8 道斜栅，背面 7 道斜栅和 3 个横孔。屏框内口 23.20 × 12.40 mm，R0.80。顶面贴热床，SMA 槽向下开口。'],
  '29':['29','OLED 加高托架',-9,0,27,'AMS 第 1 盘，单色第 3 盘。两端支脚高 2.40 mm，短凸台对准屏板下侧两孔，孔距 23.44 mm。保留 J2 的 2.54 mm 胶座。'],
  '28':['28','全窗导光件', 42,-7,65,'总高 13.40 mm，出光端长 10.00 mm，覆盖第二条斜栅。配套新版 01 和 03。从上壳外插入，窄端朝 LED，宽肩落入浅槽，最后贴装饰板压住宽肩。选 AMS 第 3 盘的 5 号 PETG Translucent，或单色第 6 盘换透光料。'],
  '12':['12','配置键帽', 33,-26,43, '红色键帽直径 9.4 mm，单边留 0.2 mm。从壳内装入，宽边留在内侧。'],
  '23':['23','复位键帽', 30,17,43, '白色键帽直径 5.0 mm，单边留 0.2 mm。短按松开重启，保留设置。两键都用 B3F-1000。'],
  '04':['04','SMA 压片', 40,-3,30, 'U 形开口朝向屏幕。两柱从背面插入法兰孔，合上底盖后限位。'],
  '02':['02','补口底盖', -45,0,-39, '四边八处挡块、底部四托台和壳内四个限位柱共同固定板卡，无需粘胶。合盖前检查尾线和键帽，避免压线。'],
  D:['E1','OLED 屏幕', -6,0,38, 'SSD1306，背面布局为示例。保留 J2 的 2.54 mm 高胶座。背面普通区限高 1.90 mm，排针焊点区 1.20 mm。旋转查看背面阻容、排线和 29 号托架。'],
  H:['E2','HMI 上板', -10,0,17, 'HMI-04D · 65.5 × 30 mm。左侧缺口避让开发板接口。'],
  T:['E8','尼龙自锁扎带',0,-25,7,'T18R，2.5 × 100 mm。横穿 02 线桥，圈住两段同轴线，锁头朝外。留松量，剪平余尾。拆机先剪开扎带。'],
  E:['E7','IPEX 防脱泡棉', -10,0,17, '5 × 5 mm 单面背胶 EVA，贴 HMI 背面，中心从扣头向 USB-C 偏 0.50 mm。按实测净隙选厚。'],
  P:['E3','双排针', -15,0,4, '两排各 19 针，节距 2.54 mm。用两件 30 号定距条和 31 号底托定位。先点焊每排第 4 和第 17 针。'],
  M:['E4','ESP32 主板', -24,0,-11, 'WROVER-IE · USB-C 朝左。主板和上板之间留 6 mm 净空。'],
  S:['E5','SMA 尾线', 26,0,3, '左端 IPEX 扣头和压线套随蓝色同轴线移动。主板上只留焊接座。右端为双孔 SMA 法兰。'],
  A:['E6','SMA 短棒天线', 60,0,3,'示例天线外露 48 mm，哑光黑棒身 Ø8 mm。铜质六角螺母对边 8 mm，对角约 9.24 mm。拆盖前先旋下天线。']
};
const smaSpecs = {
  '01':['19','C 槽上壳',0,0,20,'开口朝下，槽宽 10.4 mm。合盖时对准 SMA 轴线，竖直落下。'],
  '02':['20','补口底盖',0,0,0,'向上补口宽 10 mm。两侧各留 0.20 mm，上下留 0.24 mm。'],
  '04':['04','双柱压片',0,0,0,'两柱插入法兰背面的两个通孔，开口向上，跨过热缩套。'],
  S:['E5','SMA 接头',0,0,0,'双孔法兰横置。此处只显示接头，隐藏了同轴线，装配时要预留线圈。'],
  A:['E6','SMA 短棒天线',16,0,0,specs.A[5]]
};
const usbSpecs = {
  '01':['21','USB-C 上壳',0,0,16,'上半孔与下半孔使用同一轮廓切出，内孔 9.55 × 3.90 mm，圆角 R1.75。'],
  '02':['22','USB-C 底盖',0,0,0,'上下壳接缝 0.20 mm。开口中心距底 7.00 mm。'],
  M:['E4','主板与母座',0,0,0,'试装视图仅显示主板左端。母座外廓按 8.95 × 3.30 mm，前端比外壁内缩 1.35 mm。'],
  C:['C1','USB-C 插头',-12,0,0,'线头包胶按 15 × 7.6 mm、圆角 R2 模拟。金属舌片仅作示意，请用实际线材试插。']
};
const views = {
  iso:['轴测', 27, 24], split:['天线斜视', 27, 18], jack:['插口斜视', -77, 9], cable:['试插侧视', -36, 21], top:['俯视', 0, 90], front:['正视', 0, 0],
  left:['USB-C 端', -90, 0], right:['SMA 端', 90, 0], bottom:['仰视', 0, -90],
  back:['后视', 180, 0], grille:['正面斜栅', -3, 10], rear:['背面斜栅', 174, 12], oled:['OLED 屏窗', 0, 90], tail:['尾线斜视', 12, 44],
  support:['OLED 加高托架',0,-65], tie:['扎带与线桥',46,34]
};
const clamp=(a,b,c)=>Math.min(c,Math.max(b,a));
const dot=(v,x,y,z)=>v[0]*x+v[1]*y+v[2]*z;
async function unpack(data) {
  const bytes=Uint8Array.from(atob(data.blob), c=>c.charCodeAt(0));
  const stream=new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'));
  const binary=await new Response(stream).arrayBuffer();
  const groups=new Map();
  let off=0;
  let partIndex=0;
  for (const [key,hex,n,m] of data.meshes) {
    if(!groups.has(key)) groups.set(key,{key,id:groups.size+1,meshes:[],lo:[Infinity,Infinity,Infinity],hi:[-Infinity,-Infinity,-Infinity]});
    const g=groups.get(key);
    const p=new Float32Array(n*3), d=new Int32Array(binary,off,n*3);
    off+=d.byteLength;
    for(let a=0;a<3;a++) {
      let value=0;
      for(let i=0;i<n;i++) {
        value+=d[a*n+i];
        p[3*i+a]=value/1000;
        g.lo[a]=Math.min(g.lo[a],value/1000);
        g.hi[a]=Math.max(g.hi[a],value/1000);
      }
    }
    const t=new Int16Array(binary,off,m);
    off+=t.byteLength;
    for(let i=1;i<m;i++) t[i]+=t[i-1];
    const normal=new Float32Array(m);
    for(let i=0;i<m;i+=3) {
      const a=t[i]*3,b=t[i+1]*3,c=t[i+2]*3;
      const x=p[b]-p[a],y=p[b+1]-p[a+1],z=p[b+2]-p[a+2];
      const X=p[c]-p[a],Y=p[c+1]-p[a+1],Z=p[c+2]-p[a+2];
      const nx=y*Z-z*Y,ny=z*X-x*Z,nz=x*Y-y*X,l=Math.hypot(nx,ny,nz)||1;
      normal[i]=nx/l;normal[i+1]=ny/l;normal[i+2]=nz/l;
    }
    const color=parseInt(hex,16);
    g.meshes.push({p,t,normal,name:data.names?.[partIndex++],q:new Float32Array(3*n),color:[color>>16,color>>8&255,color&255],
      metal:['dd8c5a','dca54c','d9a348','b8c1c6','bfc2bc'].includes(hex), lit:hex==='deffff'});
  }
  if(off!==binary.byteLength)throw Error('模型数据长度不一致');
  for(const g of groups.values())g.size=g.hi.map((v,k)=>+(v-g.lo[k]).toFixed(2));
  return groups;
}
function camera(groups,state,width,height,padding) {
  const a=state.az*Math.PI/180,e=state.el*Math.PI/180;
  const ca=Math.cos(a),sa=Math.sin(a),ce=Math.cos(e),se=Math.sin(e);
  const U=[ca,sa,0],V=[se*sa,-se*ca,-ce],W=[ce*sa,-ce*ca,se];
  let left=Infinity,right=-Infinity,top=Infinity,bottom=-Infinity;
  const nodes=[];
  for(const g of groups.values()) {
    if(state.hidden?.has(g.key) || state.only&&state.only!==g.key)continue;
    const s=state.bed?null:(state.usb?usbSpecs:state.sma?smaSpecs:specs)[g.key];
    let k=state.amount/100;
    if(state.usb&&!state.hidden.has('C')&&g.key==='01') k=0;
    if(state.sma&&!state.hidden.has('A')) {
      k=g.key==='A'?Math.min(1,k*4):Math.max(0,(k-.25)/.75);
    }
    const mount=g.key==='E'?specs.H:s;
    const offset=mount?[mount[2]*k,mount[3]*k,mount[4]*k]:[0,0,0];
    if(state.evaView){
      offset[0]=offset[1]=0;
      offset[2]=['H','E'].includes(g.key)?3*k:0;
    } else if(!state.bed&&!state.usb&&!state.sma&&(g.key==='M'||g.key==='S')) {
      // Separate axially by 2.1 mm before moving the harness sideways.
      offset[0]=s[2]*Math.max(0,(k-.15)/.85);
    }
    const ox=dot(U,...offset),oy=dot(V,...offset),oz=dot(W,...offset);
    for(const x of [g.lo[0],g.hi[0]])for(const y of [g.lo[1],g.hi[1]])for(const z of [g.lo[2],g.hi[2]]) {
      const u=dot(U,x,y,z)+ox,v=dot(V,x,y,z)+oy;
      left=Math.min(left,u);right=Math.max(right,u);top=Math.min(top,v);bottom=Math.max(bottom,v);
    }
    nodes.push({g,ox,oy,oz});
  }
  if(state.crop){
    const [x,y,z,w,h]=state.crop,u=dot(U,x,y,z),v=dot(V,x,y,z);
    left=u-w/2;right=u+w/2;top=v-h/2;bottom=v+h/2;
  }
  const scale=state.zoom*Math.min((width-2*padding[0])/(right-left||1),(height-2*padding[1])/(bottom-top||1));
  const sx=width/2-(left+right)*scale/2,sy=height/2-(top+bottom)*scale/2;
  return {U,V,W,nodes,scale,sx,sy};
}
function drawMesh(mesh,ctx,g,tx,ty,tz) {
  const {p,q,t,normal,metal,lit}=mesh;
  const {U,V,W,width,height,scale,depth,ids,pixels,normalMap,state}=ctx;
  const full=!state.bed&&!state.sma&&!state.usb;
  const glowing=full && g.key==='28' && state.amount===0 && !state.only &&
    !state.hidden.has('M') && !state.hidden.has('03') && !state.hidden.has('01');
  const color=glowing ? [36,225,250] : full && state.white===false && !state.mono && ['01','02','29'].includes(g.key) ? [37,45,58] :
    full && state.mono && ['01','02','03','04','12','23','29'].includes(g.key) ? [39,47,60] : mesh.color;
  const active=state.focus===g.key&&!state.only;
  const faded=state.focus&&!active&&!state.only;
  // The tape stays on HMI. Release compression over the first 0.18 mm
  // of relative plug travel, without shifting the cable or receptacle.
  const pad=mesh.name==='IPEX EVA'&&state.pad;
  const lift=pad?Math.min(pad.squeeze,(state.evaView?3:specs.H[4]-specs.S[4])*state.amount/100):0;
  const bond=pad?pad.top-pad.tape:0;
  for(let i=0;i<p.length;i+=3) {
    const x=p[i],y=p[i+1],z=p[i+2]-(pad&&p[i+2]<bond-.001?lift:0);
    q[i]=tx+dot(U,x,y,z)*scale;
    q[i+1]=ty+dot(V,x,y,z)*scale;
    q[i+2]=tz+dot(W,x,y,z)*scale;
  }
  for(let j=0;j<t.length;j+=3) {
    const nx=normal[j],ny=normal[j+1],nz=normal[j+2],w=dot(W,nx,ny,nz);
    if(w<=0.00001) continue;
    const i=t[j]*3,b=t[j+1]*3,c=t[j+2]*3;
    const x0=q[i],x1=q[b],x2=q[c],y0=q[i+1],y1=q[b+1],y2=q[c+1];
    const low=Math.max(0,Math.ceil(Math.min(y0,y1,y2))),high=Math.min(height-1,Math.floor(Math.max(y0,y1,y2)));
    if(low>high||Math.min(x0,x1,x2)>=width||Math.max(x0,x1,x2)<0)continue;
    const u=dot(U,nx,ny,nz),v=dot(V,nx,ny,nz);
    const key=Math.max(0,-.48*u-.66*v+.575*w);
    const rim=Math.max(0,.79*u-.58*v-.2*w);
    let brightness=.48+.42*key+.16*Math.max(nz,0)+.23*rim;
    let spec=4+11*key*key+14*rim*rim+8*(1-w)**3;
    if(metal) {
      const gloss=Math.max(0,-.25*u-.36*v+.898*w);
      brightness+=.1*key+.14*rim;
      spec+=55*gloss**14+22*rim**5;
    }
    if(lit||glowing){brightness=1;spec=0;}
    if(active)brightness*=1.16;
    let r=color[0]*brightness+spec,green=color[1]*brightness+spec,blue=color[2]*brightness+spec*1.06;
    if(faded) {
      const gray=(r+green+blue)/3;
      r=r*.36+gray*.29+60;green=green*.36+gray*.29+64;blue=blue*.36+gray*.29+68;
    }
    const pixel=0xff000000|(Math.min(255,blue)<<16)|(Math.min(255,green)<<8)|Math.min(255,r);
    const packed=((u*126+127)<<16)|((v*126+127)<<8)|(w*126);
    const sa=(x1-x0)/(y1-y0),sb=(x2-x1)/(y2-y1),sc=(x0-x2)/(y0-y2);
    const dx=-u/w,dy=-v/w;
    for(let y=low;y<=high;y++) {
      let min=Infinity,max=-Infinity;
      if((y0<=y&&y<y1)||(y1<=y&&y<y0))min=max=x0+(y-y0)*sa;
      if((y1<=y&&y<y2)||(y2<=y&&y<y1)) {
        const x=x1+(y-y1)*sb;
        min=Math.min(x,min);max=Math.max(x,max);
      }
      if((y2<=y&&y<y0)||(y0<=y&&y<y2)) {
        const x=x2+(y-y2)*sc;
        min=Math.min(x,min);max=Math.max(x,max);
      }
      const from=Math.max(0,Math.ceil(min-0.0001)),to=Math.min(width-1,Math.floor(max+0.0001));
      let z=q[i+2]+(from-x0)*dx+(y-y0)*dy;
      for(let at=y*width+from,end=y*width+to;at<=end;at++,z+=dx) {
        if(z>depth[at] && (!ctx.cutDepth || z <= ctx.cutDepth[at])) {
          depth[at]=z;pixels[at]=pixel;ids[at]=g.id;normalMap[at]=packed;
        }
      }
    }
  }
}
function shade(ctx) {
  const {width,height,depth,normalMap,ids,rgba,scale,selected}=ctx;
  // Screen-space contact shading. Compare offsets along the normal instead
  // of the view direction to avoid darkening sloped planar faces.
  const samples=[],length=clamp(scale*3,8,54);
  for(let i=0;i<20;i++) {
    const a=i*2.39996,r=1.6+length*((i+.5)/20)**2;
    const dx=Math.round(Math.cos(a)*r),dy=Math.round(Math.sin(a)*r);
    samples.push([dx,dy,dy*width+dx,dx*dx+dy*dy]);
  }
  const limit=scale*10;
  for(let i=0;i<ids.length;i++) {
    if(!ids[i]) continue;
    const packed=normalMap[i],nx=(packed>>16)-127,ny=(packed>>8&255)-127,nz=packed&255;
    let ambient=0;
    const z=depth[i];
    for(let j=0;j<samples.length;j++) {
      const s=samples[j],dz=depth[i+s[2]]-z;
      if(dz< -limit||dz>limit)continue;
      const h=nx*s[0]+ny*s[1]+nz*dz;
      if(h>20)ambient+=Math.max(0,h/(126*Math.sqrt(s[3]+dz*dz))-.08)*(1-Math.abs(dz)/limit);
    }
    const k=i*4;
    const edge=selected&&ids[i]===selected&&(ids[i-1]!==selected||ids[i+1]!==selected||ids[i-width]!==selected||ids[i+width]!==selected);
    if(edge){rgba[k]=30;rgba[k+1]=120;rgba[k+2]=255;}
    else {
      const light=Math.max(.44,1-ambient*.056);
      rgba[k]*=light;rgba[k+1]*=light;rgba[k+2]*=light;
    }
  }
}
function render(canvas,groups,state,quick=false,padding=[16,16]) {
  const rect=canvas.getBoundingClientRect();
  if(rect.width<2||rect.height<2)return;
  const ratio=quick?Math.min(1,850/rect.width):Math.min(2.25,1950/rect.width,1950/rect.height);
  const width=Math.round(rect.width*ratio),height=Math.round(rect.height*ratio);
  if(canvas.width!==width)canvas.width=width;
  if(canvas.height!==height)canvas.height=height;
  const painter=canvas.getContext('2d');
  let mem=canvas.buffers;
  if(!mem||mem.width!==width||mem.height!==height) {
    const n=width*height,image=painter.createImageData(width,height);
    mem=canvas.buffers={width,height,image,rgba:image.data,ids:new Uint8Array(n),
      normalMap:new Uint32Array(n),depth:new Float32Array(n),pixels:new Uint32Array(image.data.buffer)};
  }
  mem.depth.fill(-Infinity);mem.pixels.fill(0);mem.ids.fill(0);
  const cam=camera(groups,state,width,height,padding.map(x=>x*ratio));
  const ctx={...mem,...cam,state,ratio,selected:groups.get(state.focus)?.id};
  for(const {g,ox,oy,oz} of cam.nodes) {
    for(const mesh of g.meshes) drawMesh(mesh,ctx,g,cam.sx+ox*cam.scale,cam.sy+oy*cam.scale,oz*cam.scale);
  }
  if(!quick)shade(ctx);
  painter.putImageData(mem.image,0,0);
  canvas.frame=ctx;
  return ctx;
}
function pickPart(canvas,e) {
  const f=canvas.frame,r=canvas.getBoundingClientRect();
  if(!f)return null;
  const i=Math.floor((e.clientX-r.left)*f.ratio)+Math.floor((e.clientY-r.top)*f.ratio)*f.width;
  return f.nodes.find(n=>n.g.id===f.ids[i])?.g.key??null;
}
function gestures(canvas,act) {
  let active=new Map(),distance=0,moved=false;
  function length() {
    const [a,b]=[...active.values()];
    return Math.hypot(a[0]-b[0],a[1]-b[1]);
  }
  canvas.addEventListener('pointerdown',e=>{
    if(e.button!==0)return;
    canvas.setPointerCapture(e.pointerId);
    active.set(e.pointerId,[e.clientX,e.clientY]);
    moved=active.size>1;
    if(moved)distance=length();
  });
  canvas.addEventListener('pointermove',e=>{
    const last=active.get(e.pointerId);
    if(!last)return;
    const dx=e.clientX-last[0],dy=e.clientY-last[1];
    if(!moved&&Math.abs(dx)+Math.abs(dy)<3)return;
    moved=true;active.set(e.pointerId,[e.clientX,e.clientY]);
    if(active.size===1)act('rotate',dx,dy);
    else {const d=length();if(distance>0)act('zoom',d/distance);distance=d;}
  });
  function finish(e) {
    if(!active.delete(e.pointerId))return;
    if(!moved&&e.type==='pointerup')act('select',pickPart(canvas,e));
    if(!active.size)act('end');
  }
  canvas.addEventListener('pointerup',finish);
  canvas.addEventListener('pointercancel',finish);
  canvas.addEventListener('wheel',e=>{
    e.preventDefault();
    act('zoom',Math.exp(-clamp(e.deltaY,-120,120)*.002));
  },{passive:false});
}
