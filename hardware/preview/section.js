// The cut and the shaded remainder share the assembly vertices, in mm.
// Walk connected triangle edges to recover closed, oriented planar contours.
function sectionLoops(mesh,axis,offset){
  const {p,t}=mesh,links=new Map(),n=p.length/3;
  for(let j=0;j<t.length;j+=3){
    const a=t[j],b=t[j+1],c=t[j+2];
    const aa=p[3*a+axis]<offset,bb=p[3*b+axis]<offset,cc=p[3*c+axis]<offset;
    if(aa===bb&&bb===cc)continue;
    let first,last;
    for(let k=0;k<3;k++){
      const u=t[j+k],v=t[j+(k+1)%3],d=p[3*u+axis]-offset,e=p[3*v+axis]-offset;
      if((d<0)===(e<0))continue;
      const key=u<v?u*n+v:v*n+u;
      if(d<0){
        const s=d/(d-e);
        first={key,pt:[0,1,2].map(i=>p[3*u+i]+s*(p[3*v+i]-p[3*u+i]))};
      }else last=key;
    }
    links.set(first.key,{point:first.pt,next:last});
  }
  const loops=[];
  while(links.size){
    const initial=links.keys().next().value,loop=[];
    let key=initial;
    do{
      const edge=links.get(key);
      if(!edge)throw Error('未闭合剖面 '+mesh.name+' / '+offset);
      loop.push(edge.point);links.delete(key);key=edge.next;
    }while(key!==initial);
    if(loop.length>2)loops.push(loop);
  }
  return loops;
}

function initSection(groups,checks){
  const canvas=$('cutCanvas'),map=$('cutMap'),page=$('cutPage');
  const axes='XYZ',bounds=[[-46.99,94.99],[-19.99,19.99],[.01,22.85]];
  const nominal=checks.samples[0].gaps,min=checks.minimum,fixed=checks.fixed;
  const val=(x,n=2)=>Number(x).toFixed(n);
  const parts=[
    {axis:1,pos:0,title:'整机中轴',brief:'板组定位与纵向空间',
     text:'从 USB-C 看向 SMA，屏幕与按键共用上板。中轴穿过上板的 U 形缺口，主板和上板的两排焊针见排针剖面。',
     metrics:[['主体长',94],['壳体高度',20.4],['含键帽总高',22.86]],
     top:[[-34.85,16,'导光件'],[-6,18,'OLED'],[15,20,'配置键'],[26,12.5,'扎带'],[50,13,'SMA 六角套']],
     bottom:[[-43,7,'USB-C'],[-12,6.8,'ESP32'],[27,6.7,'同轴线'],[76,10.2,'天线 48 mm']]},
    {axis:0,pos:-7.27,title:'OLED 堆叠',brief:'先量屏幕总高',
     text:'玻璃距屏框 '+val(nominal.screen)+' mm，上抬 0.15 mm 后余 '+val(min.screen)+' mm。保留 J2 胶座，核对屏高。AA 按居中 21.76 × 10.88 mm 计算。',
     metrics:[['AA 最小边距',min.aa],['J2 胶座',2.54],['上抬后屏边',min.screen]],
     top:[[-9.4,13.6,'29 号屏托'],[0,17.9,'OLED 玻璃'],[9.46,14.5,'J2 排针']],
     bottom:[[-11,4.35,'主板'],[0,7.1,'屏蔽罩'],[10.6,11.95,'HMI 上板']]},
    {axis:0,pos:15,title:'配置键与复位键',brief:'优先排查按键预压',
     text:'剖面穿过红键中心，距白键中心 1.50 mm。上抬后，键帽在上止点时的余隙仅剩 0.05 mm。若松手后仍导通，先复测叠高，再试 13、24 号帽，预计余隙 '+val(min.sw1Spare)+' mm。',
     metrics:[['单边侧隙',.20],['轴向余隙',nominal.sw1],['上抬后余隙',min.sw1,true]],
     top:[[-11.6,15,'上限位柱'],[0,19.9,'红色配置键'],[9.8,19.9,'白色复位键']],
     bottom:[[-9.5,6.5,'上板支柱'],[0,15,'SW1'],[9.8,6.5,'复位键支柱']]},
    {axis:0,pos:-44.5,title:'USB-C 收口',brief:'重点检查插口圆角',
     text:'对中时内孔单边留 0.30 mm。Y 偏移 0.18 mm 且 Z 上抬 0.15 mm 时，圆角约剩 '+val(min.usb,3)+' mm。15 × 7.6 mm 包胶沿轴线直插，扫过的最小净空约 '+val(min.plugPath,3)+' mm。用 21、22 号试件验证实物。',
     metrics:[['母座外宽',8.95],['内孔宽度',9.55],['偏移后圆角',min.usb,true,3]],
     top:[[-9,4,'端部挡块'],[0,8.53,'母座外壳'],[9,4,'端部挡块']],
     bottom:[[0,7,'USB-C 舌片']]},
    {axis:0,pos:-34.85,title:'LED 与光窗',brief:'导光件可从外侧装入',
     text:'第二条斜栅内口长 9.20 mm，背板开长 9.80 mm，10.00 mm 导光端覆盖全窗。剖面横穿斜栅，实际宽度沿槽的法向量取。宽肩由装饰板挡住，窄端留空，不压灯珠。此处不预测亮度。',
     metrics:[['外口宽度',2.15],['灯端间隙',nominal.led],['上抬后间隙',min.led]],
     top:[[-7.4,19.45,'BOOT 孔'],[0,16,'28 号导光件'],[7.4,19.45,'EN 孔']],
     bottom:[[-9.15,2.8,'主板托台'],[0,5.9,'RGB 灯珠'],[9.15,2.8,'主板托台']]},
    {axis:1,pos:12.70,title:'排针与上限位',brief:'限位柱落在上板空白区',
     text:'板组焊满后由底盖托台和上壳限位柱共同约束。限位柱与上板接触时，上抬达到设计边界。上限位只挡住板组，避免给屏幕施压。',
     metrics:[['焊针间距',2.54],['上限位间隙',nominal.hold],['板间净距',6]],
     top:[[-42.38,15,'限位柱'],[-10,11.9,'HMI 上板'],[13.5,14,'SW2 外壳']],
     bottom:[[-34,4.4,'主板'],[-14.56,8.5,'P1 排针'],[33.66,8.08,'尾线回环']]},
    {axis:0,pos:5.72,title:'屏托与焊点',brief:'先比对孔距，再装托架',
     text:'29 号托架伸入右下安装孔，托脚距屏板背面仅 0.14 mm。按 P2 焊点与余脚合计高 0.70 mm 计算，跨接臂净空 0.58 mm。阻容与排线布局以实物为准。',
     metrics:[['屏托高度',2.40],['托脚余隙',fixed.saddle,true],['跨焊点净空',fixed.tips]],
     top:[[-14.42,15.6,'定位凸台'],[-9.2,14.5,'屏托支脚'],[5.2,17.8,'玻璃边缘']],
     bottom:[[-12.7,9.6,'P2 排针'],[-6.84,8,'IPEX'],[12.7,9.6,'P1 排针']]},
    {axis:1,pos:-6.84,title:'IPEX 与尾线',brief:'E7 · 上板背面单面背胶 EVA',
     text:'青色方垫贴在上板背面，向 USB-C 偏 0.50 mm。示例含胶厚 '+val(checks.eva.free)+' mm，按实测净隙选厚。橙色虚线为硬件预留上界，余量 '+val(fixed.ipex)+' mm 仅供硬件避让。',
     metrics:[['扣头到上板',fixed.plugGap],['装配压缩量',checks.eva.squeeze],['线与焊点',fixed.wireSolder]],
     top:[[-8,17.9,'OLED'],[checks.eva.x,9.9,'E7 泡棉'],[42,11,'法兰压片']],
     bottom:[[-35,6.25,'BOOT'],[-7.7,7,'屏蔽罩'],[7.55,8.1,'压线套']]},
    {axis:0,pos:44,title:'SMA 双孔法兰',brief:'两根短柱防转，底盖挡退',
     text:'切过法兰与压片的两根短柱。两侧孔径 2.50 mm，短柱直径 2.05 mm。六角螺母对边 8 mm。装好后用手确认法兰不随天线转动。',
     metrics:[['法兰厚度',1.6],['柱孔单边',.225,false,3],['孔中心距',12]],
     top:[[-6,10.2,'压片左柱'],[6,10.2,'压片右柱']],
     bottom:[[-8.9,5,'法兰导轨'],[0,9,'SMA 法兰'],[8.9,5,'法兰导轨']]},
    {axis:2,pos:4.4,title:'主板四边定位',brief:'四边各两处限位',
     text:'这一层穿过主板板厚。底盖八个挡块限制平移，下面另有四个托台。0.18 mm 为单边设计间隙，单轴总游隙约 0.36 mm。试装时留意 USB 插拔是否带动板卡。',
     metrics:[['板长',53.8],['板宽',27.94],['单边预留',.18]],
     top:[[-44.9,8.92,'USB 端挡块'],[-4,14.95,'侧挡块'],[10.75,9.15,'尾端挡块']],
     bottom:[[-31,-16.75,'底盖卡扣'],[-16,-4,'主板'],[15,-9.5,'上板支柱']]},
    {axis:2,pos:10.20,title:'SMA 轴线与壳扣',brief:'检查卡扣和尾线通道',
     text:'沿 SMA 中轴水平切开。右侧金色是法兰和天线螺母，蓝色为同轴线。线圈并不在同一高度，只有切到的线段显示为剖面。右端轴线离底面 10.20 mm。',
     metrics:[['轴线高度',10.2],['壳孔直径',6.9],['右端沉台',12.4]],
     top:[[-31,16.75,'左卡扣'],[13.5,9.8,'复位支柱'],[42,6,'双柱压片']],
     bottom:[[-12, -12.7,'P2'],[29,0,'同轴线'],[50,-3.8,'六角螺母']]}
  ];
  const legend=[['外壳','#556c87'],['主板','#137e78'],['上板','#2862c9'],['屏幕','#7754bb'],['导光件','#4adcee'],['铜件','#df993c']];
  const coord=(ax,x)=>axes[ax]+' '+(x>0?'+':'')+val(x);
  const letter=i=>String.fromCharCode(i+65);
  const code=i=>letter(i)+'–'+letter(i);
  let axis=1,offset=0,index=0,solid=true,labels=true,zoom=1,pan=[0,0],raf=0,timeout=0;
  const all=[];
  for(const g of groups.values())for(const m of g.meshes)all.push({g,m});
  function color(g,m){
    const name=m.name;
    if(name==='WROVER-IE 181d25')return legend[1][1];
    if(name==='HMI-04')return legend[2][1];
    if(name==='OLED PCB')return legend[3][1];
    if(name==='SSD1306')return '#392f67';
    if(name==='WROVER-IE bfc2bc')return '#96a9b8';
    if(name==='RGB window')return legend[4][1];
    if(name==='Shell')return legend[0][1];
    if(name==='Bottom')return '#344e67';
    if(name==='OLED Saddle')return '#c2ceea';
    if(name==='Antenna stub')return '#344356';
    if(name==='Coax')return '#1377dc';
    if(name==='T18R cable tie')return '#202738';
    if(name==='IPEX EVA')return '#13bcad';
    if(m.metal&&m.color[0]>m.color[1])return legend[5][1];
    return 'rgb('+m.color.join(',')+')';
  }
  // Cross-section lines lie exactly on the clipping plane. A tiny offset into
  // the retained solid resolves a plane passing through a vertex or a flat face.
  let cache;
  function geometry(){
    if(cache?.axis===axis&&cache.offset===offset)return cache;
    const sign=axis===1?-1:1,cut=offset-sign*.00004;
    const visible=all.filter(({g})=>sign*(cut-(sign>0?g.lo:g.hi)[axis])>=0);
    const strokes=visible.map(({g,m})=>({ink:color(g,m),name:m.name,loops:sectionLoops(m,axis,cut)}))
                         .filter(item=>item.loops.length);
    return cache={axis,offset,cut,visible,strokes};
  }
  const reference=(x,y)=>axis===0?[offset,x,y]:axis===1?[x,offset,y]:[x,y,offset];
  function paint(target,w,h,quick=false,wide=false){
    const {cut,visible,strokes}=geometry(),sel=parts[index];
    const textOn=labels&&sel&&zoom<1.22&&Math.abs(pan[0])+Math.abs(pan[1])<10;
    const ratio=quick?1:Math.min(2.5,2700/Math.max(w,h));
    const W=Math.round(w*ratio),H=Math.round(h*ratio);
    if(target.width!==W)target.width=W;
    if(target.height!==H)target.height=H;
    const ctx=target.getContext('2d');
    ctx.setTransform(1,0,0,1,0,0);ctx.clearRect(0,0,W,H);
    const [az,el]=solid?[[83,10],wide?[-8,14]:[-14,18],[-8,70]][axis]:[[90,0],[0,0],[0,90]][axis];
    const cam=camera(groups,{az,el,amount:0,zoom:1,hidden:new Set()},W,H,[0,0]);
    const {U,V,W:N}=cam;
    const projected=p=>[dot(U,...p),dot(V,...p)];
    // Fit the retained bounding box. Ignore the purchased antenna on levels
    // that don't touch it, and keep the transverse section centred.
    const points=[];
    let lim=axis===0?[-20,20,0,22.86]:axis===1?[-47,95,0,22.86]:[-47,95,-20,20];
    if(axis!==0 && (axis===2&&offset<5.58||axis===1&&offset>4.62||!solid&&axis===1&&offset< -4.62||!solid&&axis===2&&offset>14.82))lim[1]=47;
    for(const u of lim.slice(0,2))for(const v of lim.slice(2)){
      const xyz=reference(u,v);
      points.push(projected(xyz));
      if(solid){
        xyz[axis]=[-47,20,0][axis];
        points.push(projected(xyz));
      }
    }
    const x=points.map(v=>v[0]),y=points.map(v=>v[1]);
    const x0=Math.min(...x),x1=Math.max(...x),y0=Math.min(...y),y1=Math.max(...y);
    const border=textOn?Math.min(wide?50:71,h*.23):16;
    const s=Math.min((w-28)/(x1-x0),(h-2*border)/(y1-y0))*zoom;
    const ox=w/2-s*(x0+x1)/2+pan[0],oy=h/2-s*(y0+y1)/2+pan[1];
    const xy=p=>[ox+s*dot(U,...p),oy+s*dot(V,...p)];
    if(solid){
      const size=W*H;
      if(target.mem?.size!==size){
        const image=ctx.createImageData(W,H);
        target.mem={size,image,pixels:new Uint32Array(image.data.buffer),rgba:image.data,ids:new Uint8Array(size),
           normalMap:new Uint32Array(size),depth:new Float32Array(size),cutDepth:new Float32Array(size)};
      }
      const mem=target.mem;
      mem.pixels.fill(0);mem.depth.fill(-Infinity);mem.ids.fill(0);
      const frame={...mem,U,V,W:N,width:W,height:H,state:{},scale:s*ratio};
      // Solve the clipping plane in camera space so angled faces, holes and
      // thin parts remain at their true depth behind the exposed section.
      const dx=-U[axis]/N[axis],dy=-V[axis]/N[axis];
      const z0=(cut*s/N[axis]-ox*dx-oy*dy)*ratio;
      for(let j=0,idx=0;j<H;j++){
        let z=z0+dy*j;
        for(let i=0;i<W;i++,idx++,z+=dx)mem.cutDepth[idx]=z;
      }
      for(const {g,m} of visible)drawMesh(m,frame,g,ox*ratio,oy*ratio,0);
      if(!quick)shade(frame);
      ctx.putImageData(mem.image,0,0);
    }
    ctx.scale(ratio,ratio);
    ctx.lineJoin='round';
    const hatch=document.createElement('canvas');
    hatch.width=hatch.height=Math.round(ratio*6);
    const hp=hatch.getContext('2d'),n=hatch.width;
    hp.strokeStyle='#ffffff68';hp.lineWidth=ratio*.85;
    hp.beginPath();hp.moveTo(-1,n+1);hp.lineTo(n+1,-1);hp.stroke();
    const pattern=ctx.createPattern(hatch,'repeat');pattern.setTransform(new DOMMatrix().scale(1/ratio));
    for(const part of strokes){
      const path=new Path2D();
      for(const loop of part.loops){
        path.moveTo(...xy(loop[0]));
        for(let i=1;i<loop.length;i++)path.lineTo(...xy(loop[i]));
        path.closePath();
      }
      ctx.fillStyle=part.ink;ctx.fill(path);
      if(['Bottom','Shell','HMI-04','WROVER-IE 181d25','OLED PCB','SMA key','Antenna grip','Flange','Keycap','Reset cap'].includes(part.name)){
        ctx.fillStyle=pattern;ctx.fill(path);
      }
      ctx.lineWidth=.68;ctx.strokeStyle='#172f4bbb';ctx.stroke(path);
    }
    if(!strokes.length){
      ctx.font='14px sans-serif';ctx.fillStyle='#5e7290';ctx.textAlign='center';
      ctx.fillText('此处没有实体，请移动剖面',w/2,h/2);
    }
    if(labels&&axis===1&&Math.abs(offset+6.84)<1.98){
      const r=Math.sqrt(4-(offset+6.84)**2);
      ctx.save();ctx.setLineDash([4,3]);ctx.strokeStyle='#ce5026';ctx.lineWidth=1.6;
      ctx.beginPath();
      for(const pt of [[4.8-r,6.1],[4.8-r,10.65],[4.8+r,10.65],[4.8+r,6.1]])ctx.lineTo(...xy(reference(...pt)));
      ctx.closePath();ctx.stroke();ctx.restore();
    }
    if(textOn){
      const size=w<520?11:w<850?12:13;
      ctx.font='550 '+size+'px -apple-system, "PingFang SC", sans-serif';
      ctx.textAlign='center';ctx.textBaseline='middle';
      for(const sign of [-1,1]){
        let items=(sign<0?sel.top:sel.bottom).map(([u,v,title])=>{
          const [x,y]=xy(reference(u,v));
          return {x,y,title,width:ctx.measureText(title).width+16};
        }).sort((a,b)=>a.x-b.x);
        while(items.length>1&&items.reduce((sum,i)=>sum+i.width+6,0)>w-4)items.splice(1,1);
        let cursor=3;
        for(const q of items){q.at=Math.max(cursor+q.width/2,q.x);cursor=q.at+q.width/2+6;}
        cursor=w-3;
        for(const q of items.slice().reverse()){q.at=Math.min(cursor-q.width/2,q.at);cursor=q.at-q.width/2-6;}
        const row=sign<0?Math.max(14,oy+y0*s-36):Math.min(h-14,oy+y1*s+36);
        for(const q of items){
          ctx.strokeStyle='#506986';ctx.lineWidth=.95;ctx.beginPath();ctx.moveTo(q.x,q.y);
          ctx.lineTo(q.x,row-sign*25);ctx.lineTo(q.at,row-sign*12);ctx.stroke();
          ctx.beginPath();ctx.arc(q.x,q.y,3.4,0,7);ctx.fillStyle='#0064cd';ctx.fill();
          ctx.strokeStyle='white';ctx.lineWidth=1.2;ctx.stroke();
          ctx.beginPath();ctx.roundRect(q.at-q.width/2,row-12,q.width,24,6);
          ctx.fillStyle='#fffffffa';ctx.fill();ctx.strokeStyle='#d0ddeb';ctx.lineWidth=1;ctx.stroke();
          ctx.fillStyle='#203956';ctx.fillText(q.title,q.at,row+.4);
        }
      }
    }
    if(!solid&&w>460){
      const mm=[20,10,5,2,1].find(n=>n*s<=w*.13)||1;
      ctx.beginPath();ctx.moveTo(10,h-10);ctx.lineTo(10,h-5);ctx.lineTo(10+mm*s,h-5);ctx.lineTo(10+mm*s,h-10);
      ctx.lineWidth=1.4;ctx.strokeStyle='#244768';ctx.stroke();
      ctx.font='11px monospace';ctx.fillStyle='#244768';ctx.textAlign='left';ctx.fillText(mm+' mm',16+mm*s,h-6);
    }
    target.cutInfo={axis,offset,strokes:strokes.length,solid,scale:s};
  }
  function locator(){
    const w=map.clientWidth,h=map.clientHeight;
    map.width=w*2;map.height=h*2;
    const c=map.getContext('2d'),plan=axis!==2,arm=axis===0&&offset>47;
    const length=arm?142:94;
    const s=Math.min((w-26)/length,(h-16)/(plan?40:23)),cx=(w-(length-94)*s)/2,cy=plan?h/2:h/2+10.2*s;
    c.setTransform(s*2,0,0,-s*2,2*cx,2*cy);
    const box=(x,y,w,h,col)=>{c.fillStyle=col;c.fillRect(x,y,w,h)};
    if(plan){
      c.beginPath();
      for(const [x,y] of [[-47,-16.5],[-39,-20],[39,-20],[47,-12],[47,12],[39,20],[-38,20],[-47,16.5]])c.lineTo(x,y);
      c.closePath();c.fillStyle='#c7d5e4';c.fill();
      box(-44,-14,53.8,28,'#92c1c0');box(-19.75,-16.44,27.5,27.8,'#837fae');
      box(-18.8,-10.54,25.6,16,'#454b77');box(-36,-3,2.1,6,'#ecfdff');
      for(const [x,y,r,col] of [[15,0,4.7,'#de4c3b'],[13.5,9.8,2.5,'white']]){
        c.beginPath();c.fillStyle=col;c.arc(x,y,r,0,7);c.fill();
      }
      box(-46,-4.48,7,8.96,'#5d718b');box(43,-3.25,10,6.5,'#cf8937');
      if(arm)box(54,-4,41,8,'#455465');
    }else{
      box(-47,0,94,20.4,'#cedbea');box(-44,3.6,53.8,1.6,'#137e78');box(-21,11.2,42,1.6,'#2862c9');
      box(-19.75,15.34,27.5,3.6,'#7754bb');box(10.3,17.3,9.4,5.55,'#e85045');box(-36,7.2,2.1,13,'#4adcee');
    }
    c.strokeStyle='#ea3b21';c.lineWidth=1.65/s;c.beginPath();
    if(axis===0){c.moveTo(offset,-23);c.lineTo(offset,23)}
    else{c.moveTo(-51,offset);c.lineTo(51,offset)}
    c.stroke();map.proj={s,cx,cy};
  }
  function redraw(quick){
    if(page.hidden)return;
    paint(canvas,canvas.clientWidth,canvas.clientHeight,quick);
    locator();
  }
  function scheduleCut(){
    if(!raf)raf=requestAnimationFrame(()=>{raf=0;redraw(true)});
    clearTimeout(timeout);timeout=setTimeout(()=>redraw(false),115);
  }
  function resetPan(){pan=[0,0];zoom=1}
  function update(){
    const sel=parts[index];
    const range=bounds[axis];
    for(const node of [$('cutInput'),$('cutRange')]){
      node.min=range[0];node.max=range[1];node.value=val(offset);
    }
    pressed($('cut3d'),solid);pressed($('cut2d'),!solid);pressed($('cutLabel'),labels);
    for(const btn of $('cutAxis').children)pressed(btn,+btn.dataset.plane===axis);
    [...$('cutList').children].forEach((b,i)=>pressed(b,i===index));
    $('cutJump').value=index;
    $('cutHeading').textContent=sel?.title||'自由剖切';
    $('cutId').textContent=sel?code(index):axes[axis];
    $('cutCoord').textContent=coord(axis,offset)+' mm';
    $('cutHint').textContent=labels&&axis===1&&Math.abs(offset+6.84)<1.98?'橙色虚线为扣座预留包络':'拖动平移 · 滚轮缩放 · 斜线标记剖面';
    const metrics=sel?.metrics||[['剖切位置',offset],['距负向边界',offset-range[0]+.01],['距正向边界',range[1]-offset+.01]];
    $('cutMeasure').innerHTML=metrics.map(([label,n,warn,dec])=>'<div><span>'+label+'</span><b class="'+(warn?'tight':'')+'">'+val(n,dec)+'</b><small>mm</small></div>').join('');
    const extra=parts[index]?.brief||['X 向右为正','Y 向背面为正','Z 从壳底向上'][axis];
    $('cutNote').innerHTML='<strong>'+extra+'</strong><p>'+(sel?.text||'拖动滑块浏览切面。切换至平面剖视可查看实际截线和比例尺。选择预设恢复对应的装配标注。')+'</p><details><summary>模型基准与计算范围</summary><p>壳体平面中心为 X、Y 零点，Z 从底面起算。X 剖保留左段，Y 剖保留后段，Z 剖保留下段。颜色区分切到的实体。图示为标称位置，侧栏及下方数值为相关零件的三维检查结果。</p><p>刚体检查包括标称位置和 X、Y 各 ±0.18 mm、Z 为 0 或 +0.15 mm 的八个组合。不含变形、板翘、实际焊锡及制造误差。天线、开关与小器件内部按外形示意。</p></details>';
    scheduleCut();
  }
  function preset(i){
    index=i;({axis,pos:offset}=parts[i]);resetPan();update();
  }
  function move(x){
    if(!Number.isFinite(x))return;
    offset=+clamp(x,...bounds[axis]).toFixed(2);
    index=parts.findIndex(v=>v.axis===axis&&v.pos===offset);
    update();
  }
  $('cutLegend').innerHTML=legend.map(([k,v])=>'<span><i style="background:'+v+'"></i>'+k+'</span>').join('');
  const jump=$('cutJump');jump.add(new Option('选择剖面','-1'));jump.options[0].disabled=true;
  parts.forEach((v,i)=>{
    const btn=document.createElement('button');
    btn.innerHTML='<b class="code">'+letter(i)+'</b>'+v.title+'<small>'+coord(v.axis,v.pos)+'</small>';
    btn.onclick=()=>preset(i);$('cutList').append(btn);
    jump.add(new Option(code(i)+'　'+v.title+'　'+coord(v.axis,v.pos)+' mm',i));
  });
  jump.onchange=()=>preset(+jump.value);
  for(const btn of $('cutAxis').children)btn.onclick=()=>{
    axis=+btn.dataset.plane;resetPan();move([0,0,4.4][axis]);
  };
  $('cutRange').oninput=e=>move(+e.target.value);
  $('cutInput').onchange=e=>move(e.target.value===''?offset:e.target.valueAsNumber);
  $('cutInput').onkeydown=e=>{if(e.key==='Enter')e.target.blur()};
  map.onclick=e=>{const {s,cx,cy}=map.proj;move(axis===0?(e.offsetX-cx)/s:(cy-e.offsetY)/s)};
  $('cut3d').onclick=()=>{solid=true;resetPan();update()};
  $('cut2d').onclick=()=>{solid=false;resetPan();update()};
  $('cutBack').onclick=()=>preset(0);
  $('cutFit').onclick=()=>{resetPan();scheduleCut()};
  $('cutLabel').onclick=()=>{labels=!labels;if(labels)resetPan();update()};
  function magnify(f){
    const z=clamp(zoom*f,.65,10);
    pan=pan.map(x=>x*z/zoom);zoom=z;scheduleCut();
  }
  $('cutIn').onclick=()=>magnify(1.25);
  $('cutOut').onclick=()=>magnify(.8);
  gestures(canvas,(action,x,y)=>{
    if(action==='rotate'){pan[0]+=x;pan[1]+=y;scheduleCut()}
    if(action==='zoom')magnify(x);
  });
  $('cutSave').onclick=()=>{
    const out=document.createElement('canvas'),img=document.createElement('canvas');
    const h=axis===0?620:460;
    const pv=pan;pan=[0,0];const z=zoom;zoom=1;
    paint(img,1120,h);pan=pv;zoom=z;
    out.width=2240;out.height=(h+180)*2;
    const c=out.getContext('2d');c.scale(2,2);c.fillStyle='#f5f8fc';c.fillRect(0,0,1120,h+180);
    c.fillStyle='#183452';c.font='600 22px sans-serif';c.fillText('AB-04    /    '+$('cutId').textContent+'    '+$('cutHeading').textContent,32,45);
    c.fillStyle='#195abd';c.font='16px monospace';c.fillText(coord(axis,offset)+' mm',944,44);
    c.drawImage(img,0,64,1120,h);
    c.fillStyle='#183452';c.font='600 18px sans-serif';
    [...$('cutMeasure').children].forEach((node,i)=>c.fillText(node.firstChild.textContent+'    '+node.children[1].textContent+' mm',42+360*i,h+110));
    c.fillStyle='#546c86';c.font='14px sans-serif';c.fillText('esp_bt2airplay    /    HMI-04D      ·      标称模型，装配预留与位移结果需实测复核      ·      单位 mm',42,h+151);
    const link=document.createElement('a');link.download='AB04-'+axes[axis]+'-'+val(offset)+'.png';link.href=out.toDataURL();link.click();
  };
  // The reference sheet uses the same clip planes as the live view. Keep
  // the user's custom slice and pan intact while drawing the four panels.
  $('cutReport').onclick=()=>{
    const save=[axis,offset,index,solid,labels,zoom,pan,cache];
    const out=document.createElement('canvas'),img=document.createElement('canvas');
    const w=1200,h=926;
    out.width=w*2;out.height=h*2;
    const c=out.getContext('2d'),navy='#142f4d',sub='#48607c',accent='#145bba',hot='#b74321';
    c.scale(2,2);
    const box=(x,y,width,height,fill)=>{c.fillStyle=fill;c.fillRect(x,y,width,height)};
    const label=(text,x,y,size,color=navy,bold=500,align='left')=>{
      c.font=bold+' '+size+'px -apple-system, "PingFang SC", sans-serif';
      c.fillStyle=color;c.textAlign=align;c.fillText(text,x,y);
    };
    const draw=(i,x,y,width,height,angle)=>{
      index=i;axis=parts[i].axis;offset=parts[i].pos;solid=angle;labels=true;resetPan();
      paint(img,width,height,false,i===0);c.drawImage(img,x,y,width,height);
    };
    try{
      box(0,0,w,h,'#edf3fa');box(0,0,w,92,navy);box(32,26,5,40,'#f65b41');
      label('AB-04   整机剖面分析',55,57,29,'#fff',650);
      label('esp_bt2airplay    /    HMI-04D',w-32,38,16,'#fff',600,'right');
      label('WROVER-IE    ·    直式 SMA 天线    ·    单位 mm',w-32,65,14,'#c8d9eb',500,'right');
      box(28,112,1144,358,'#f9fbfe');
      label('A–A    整机中轴     /     Y 0.00',50,139,18,navy,650);
      label('机身 94 × 40 × 20.4      含键帽高 22.86      含天线长 142',1150,139,16,sub,500,'right');
      draw(0,46,158,1108,308,true);
      const panels=[
        ['玻璃与屏框',nominal.screen,min.screen,2,'核对屏高。AA 最小边距 '+val(min.aa)+' mm，勿压玻璃。'],
        ['键帽轴向余隙',nominal.sw1,min.sw1,2,'若松手后仍导通，复核叠高并试 13 / 24 号帽。'],
        ['母座与壳孔',nominal.usb,min.usb,3,'用 21 / 22 号试件检查插到底时的圆角。']
      ];
      panels.forEach(([title,a,b,dec,note],j)=>{
        const x=28+j*386,i=j+1,p=parts[i];
        box(x,486,372,354,'#fff');
        label(code(i)+'    '+p.title,x+17,518,17,navy,650);
        label(coord(0,p.pos),x+355,518,14,sub,500,'right');
        draw(i,x+7,522,358,222,false);
        box(x+17,751,338,1,'#dce6f1');
        label(title,x+17,787,16,navy,600);
        label(val(a)+'   →   '+val(b,dec),x+355,787,21,j?hot:accent,650,'right');
        label(note,x+17,818,14,sub);
      });
      label('读图',30,878,16,navy,650);
      label('箭头从标称净空指向八组偏移中的最小值。板组 X、Y 各偏移 ±0.18，Z 取 0 或上抬 0.15。',94,878,16,navy);
      label('各图均为标称位置，比例独立。结果仅适用于模型，未计入打印收缩、板翘、装配倾斜和实际焊点差异。',94,906,14,sub);
      const a=document.createElement('a');a.download='AB04-section.png';a.href=out.toDataURL();a.click();
    }finally{
      [axis,offset,index,solid,labels,zoom,pan,cache]=save;
    }
  };
  new ResizeObserver(scheduleCut).observe($('cutFrame'));
  return {open:update};
}
