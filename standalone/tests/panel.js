// Exercise the embedded page without opening a socket or using external dependencies.
const assert = require("node:assert/strict");
const html = require("node:fs").readFileSync(__dirname + "/../main/index.html","utf8");
const elements = {}, uuid="9b45d4bd-bad7-4bbe-982a-04fad1ceef92";
const authHTML=html.match(/<form id="auth".*?>([^]*?)<\/form>/)[1];
assert.doesNotMatch(authHTML,/<button/);
const mockElement=()=>({
 value:"",textContent:"",attrs:{},
 setAttribute(key,value){this.attrs[key]=value},
 removeAttribute(key){delete this.attrs[key]},
 focus(){focused=this;this.onfocus?.()},
 select(){}
});
let focused, copied, copyAllowed=true;
for (const [,id,after] of html.matchAll(/\bid="([^"]+)"([^>]*)>/g))
 elements[id]={...mockElement(),hidden:after.includes("hidden")};
const cells=Array.from(authHTML.matchAll(/<input aria-label="管理码第 [1-4] 位" maxlength="1" required>/g),mockElement);
assert.equal(cells.length,4);
elements.auth.querySelectorAll=()=>cells;
const {list,right}=elements;
for(const select of [list,right]){
 select.options=[];
 select.replaceChildren = (...items)=>select.options=items;
 select.add = item=>select.options.push(item);
}
elements.single.checked=true;
const buttons = Array.from(html.matchAll(/data-act="([^"]+)"/g), m=>({dataset:{act:m[1]}}));
let setup = true, selected = "", history = [], streaming = false, demo=false;
let metrics="",roomName="卧室 (2) HomePod",stereo="";
const first="ABC001234567",second="ABC001234568";
const speakerName=id=>id===first?"卧室":"卧室 (2)";
const keys=[];
const ctx = {
 navigator:{clipboard:{writeText:async text=>{copied=text}}},
 window:{getSelection:()=>({removeAllRanges(){},addRange(){}})},
 document:{getElementById:id=>elements[id],querySelectorAll:()=>buttons,
    createRange:()=>({selectNodeContents(element){copied=element.textContent}}),
    execCommand:cmd=>cmd==="copy"&&copyAllowed},
 Option:class {constructor(text,value){this.text=text;this.value=value;this.dataset={}}},
 setInterval:()=>{},
 fetch:async (url, {headers,body})=>{
    assert.equal(url,"/api");
    const key=headers["X-AirBridge"];
    keys.push(key);
    history.push(body);
    if(key==="9999")return {ok:false,status:429,text:async()=>"尝试次数过多，请稍后再试"};
    if(key!=="A3B7")return {ok:false,status:400,text:async()=>"请核对设备管理码"};
    let result = "";
    if(body.startsWith("pick\n")){
      selected=body.slice(5);
      if(stereo){stereo="0";roomName=speakerName(selected)}
    }
    if(body.startsWith("stereo\n")||body==="swap"){
      [selected,stereo]=body==="swap"?[stereo,selected]:body.split("\n").slice(1);
      roomName="左 "+speakerName(selected)+" · 右 "+speakerName(stereo);
      result="左右音箱已保存";
    }
    if(body==="status")result=[+setup,+!setup,0,+streaming,+streaming,+(streaming||demo),
        0,streaming?48000:0,7,2,selected,streaming?1197:0,1200,+(streaming||demo),streaming?96000:0,16384,8192,
        +demo,uuid,...(metrics?[metrics]:[]),...(stereo?["stereo="+stereo]:[]),selected?roomName:""].join(" ");
    if(body==="scan")result="ABC001234567\t192.0.2.1\t卧室\nABC001234568\t192.0.2.2\t卧室 (2)\n";
    return {ok:true,text:async()=>result};
 }
};
require("node:vm").runInNewContext(html.split("<script>")[1].split("</script>")[0],ctx);
const event={preventDefault(){}};
function type(i,char){cells[i].value=char;return cells[i].oninput()}
function paste(i,text){return cells[i].onpaste({...event,clipboardData:{getData:()=>text}})}
function press(i,key){cells[i].onkeydown({...event,key})}
function code(){return cells.map(c=>c.value).join("")}
async function test(){
 assert.equal(elements.device.hidden,true);
 type(0,"!");
 assert.equal(code(),"");
 assert.equal(focused,undefined);
 paste(0,"a3456");
 assert.equal(history.length,0);
 type(0,"x");type(1,"3");
 assert.equal(code(),"X3");
 assert.equal(focused,cells[2]);
 press(2,"Backspace");
 assert.equal(focused,cells[1]);
 assert.equal(code(),"X");
 press(1,"ArrowLeft");
 assert.equal(focused,cells[0]);
 type(0,"a");
 press(1,"ArrowRight");
 assert.equal(focused,cells[2]);
 paste(1,"3b");
 assert.equal(code(),"A3B");
 assert.equal(focused,cells[3]);
 assert.equal(history.length,0);
 await type(3,"0");
 assert.equal(keys.at(-1),"A3B0");
 assert.equal(elements.msg.textContent,"请核对设备管理码");
 assert.equal(code(),"");
 assert.equal(focused,cells[0]);
 assert.ok(cells.every(c=>c.attrs["aria-invalid"]==="true"&&!c.readOnly));
 assert.equal(elements.device.hidden,true);
 await paste(0,"9999");
 assert.equal(elements.msg.textContent,"尝试次数过多，请稍后再试");
 assert.equal(code(),"");
 type(0,"x");
 const pending=paste(1," a3b7 ");
 assert.ok(cells.every(c=>c.readOnly));
 await elements.auth.onsubmit(event);
 await paste(0,"0000");
 await pending;
 assert.deepEqual(keys,["A3B0","9999","A3B7"]);
 assert.equal(code(),"");
 assert.ok(cells.every(c=>!c.attrs["aria-invalid"]));
 assert.equal(elements.access.hidden,true);
 assert.equal(elements.setup.hidden,false);
 assert.equal(focused,elements.setupTitle);
 assert.equal(elements.device.hidden,false);
 assert.equal(elements.uuid.textContent,uuid);
 await elements.copy.onclick();
 assert.equal(copied,uuid);
 assert.equal(elements.copied.textContent,"已复制");
 // The device is normally accessed over plain HTTP without a Clipboard API.
 delete ctx.navigator.clipboard;copied="";
 await elements.copy.onclick();
 assert.equal(copied,uuid);
 assert.equal(elements.copied.textContent,"已复制");
 copyAllowed=false;
 await elements.copy.onclick();
 assert.match(elements.copied.textContent,/选中/);
 elements.ssid.value="test"; elements.pass.value="test-only";
 await elements.network.onsubmit(event); await new Promise(setImmediate);
 assert.equal(elements.pass.value,"");
 assert.equal(history.at(-1),"wifi\ntest\ntest-only");
 setup=false;
 elements.access.hidden=false;
 type(0,"a");type(1,"3");type(2,"b");await type(3,"7");
 assert.equal(elements.control.hidden,false);
 assert.equal(focused,elements.state);
 assert.equal(elements.device.hidden,false);
 assert.equal(elements.uuid.textContent,uuid);
 assert.equal(elements.target.textContent,"尚未选择音箱");
 assert.equal(elements.diagnostics.hidden,true);
 metrics="rt=0,0,0,0,0,0,0,0,0";
 await ctx.update();
 assert.equal(elements.target.textContent,"尚未选择音箱");
 assert.equal(elements.wifi.textContent,"Wi-Fi 已连接 · 信号未知");
 assert.equal(elements.errno.textContent,"无");
 metrics="";
 await elements.scan.onclick();
 assert.equal(list.options.length,3);
 assert.equal(selected,"");
 list.value=list.options[2].value;
 await elements.selection.onsubmit(event); await new Promise(setImmediate);
 assert.equal(selected,"ABC001234568");
 assert.equal(elements.target.textContent,"播放到 卧室 (2) HomePod · 192.0.2.2");
 list.options=[];
 await ctx.update();
 assert.equal(elements.target.textContent,"播放到 卧室 (2) HomePod");
 assert.equal(history.includes("demo"),false);
 assert.doesNotMatch(elements.stats.textContent,/蓝牙缓冲/);
 demo=true;
 await ctx.update();
 assert.equal(elements.state.textContent,"AirPlay 试听中");
 demo=false;
 streaming=true;
 metrics="rt=4912,12,3,41,39,68,-61,12,4";
 await ctx.update();
 assert.equal(elements.diagnostics.hidden,false);
 assert.equal(elements.wifi.textContent,"Wi-Fi 已连接 · -61 dBm");
 assert.equal(elements.session.textContent,"AirPlay · 本次传输");
 assert.equal(elements.target.textContent,"播放到 卧室 (2) HomePod");
 assert.equal(elements.sent.textContent,"4912 包");
 assert.equal(elements.unsent.textContent,"3 包");
 assert.equal(elements.unsent.className,"warning");
 assert.equal(elements.congestion.textContent,"12 次");
 assert.equal(elements.late.textContent,"68 ms");
 assert.equal(elements.requests.textContent,"41 包");
 assert.equal(elements.resent.textContent,"39 包");
 assert.equal(elements.failed.textContent,"4 次");
 assert.equal(elements.errno.textContent,"12");
 assert.match(elements.stats.textContent,/缓冲裁剪或溢出 7 次.*缓冲不足 2 次/);
 assert.match(elements.stats.textContent,/48000 Hz.*蓝牙缓冲 1197 ms（目标 1200 ms）/);
 assert.match(elements.stats.textContent,/已接收 96000 帧/);
 assert.match(elements.stats.textContent,/蓝牙输入 -6 dBFS.*转发前 -12 dBFS/);
 assert.equal(elements.state.textContent,"蓝牙转发中");
 streaming=false;
 metrics="rt=4912,0,0,0,0,1,-62,0,4";
 await ctx.update();
 assert.equal(elements.session.textContent,"AirPlay · 最近传输");
 assert.equal(elements.unsent.className,"");
 metrics="";
 roomName="rt=卧室  HomePod";
 await ctx.update();
 assert.equal(elements.wifi.textContent,"Wi-Fi 已连接");
 assert.equal(elements.diagnostics.hidden,true);
 assert.equal(elements.target.textContent,"播放到 rt=卧室  HomePod");
 for(const btn of buttons)await btn.onclick();
 for(const cmd of ["demo","pair","stop"])assert.ok(history.includes(cmd));
 assert.ok(elements.mode.hidden&&elements.channelTools.hidden);
 assert.ok(history.includes("pick\n"+second));
 assert.ok(!history.includes("swap")&&!history.includes("channels"));
 // New firmware advertises the feature for both single and dual mode.
 metrics="rt=12,0,0,0,0,8,-53,0,0";
 stereo="0";
 roomName="卧室 (2)";
 await ctx.update();
 assert.equal(elements.mode.hidden,false);
 assert.equal(elements.channelTools.hidden,false);
 assert.equal(elements.swap.hidden,true);
 assert.ok(elements.single.checked&&right.disabled&&!right.required);
 await elements.channels.onclick();
 assert.deepEqual(history.slice(-2),["channels","status"]);
 elements.dual.checked=true;elements.dual.onchange();
 await elements.scan.onclick();
 assert.equal(elements.leftLabel.textContent,"左音箱");
 assert.equal(elements.rightField.hidden,false);
 assert.ok(right.required&&!right.disabled);
 assert.equal(list.value,second);
 assert.equal(right.options.length,3);
 assert.equal(right.value,"");
 const before=history.length;
 await elements.selection.onsubmit(event);
 assert.match(elements.msg.textContent,/分别选择/);
 right.value=second;
 await elements.selection.onsubmit(event);
 assert.match(elements.msg.textContent,/不同/);
 right.value=first;
 elements.reverse.onclick();
 assert.equal(history.length,before);
 await ctx.update();
 assert.ok(elements.dual.checked);
 assert.equal(list.value,first);
 assert.equal(right.value,second);
 await elements.selection.onsubmit(event);
 assert.deepEqual(history.slice(before),["status","stereo\n"+first+"\n"+second,"status"]);
 assert.equal(elements.target.textContent,"双音箱 · 左 卧室 · 右 卧室 (2)");
 assert.equal(elements.swap.hidden,false);
 assert.equal(elements.selection.hidden,true);
 assert.equal(elements.sent.textContent,"12 包");
 assert.equal(elements.wifi.textContent,"Wi-Fi 已连接 · -53 dBm");
 list.options=right.options=[];
 await elements.channels.onclick();
 assert.deepEqual(history.slice(-2),["channels","status"]);
 streaming=true;await ctx.update();
 assert.ok(elements.channels.disabled&&elements.swap.disabled);
 streaming=false;await ctx.update();
 assert.ok(!elements.channels.disabled&&!elements.swap.disabled);
 await elements.swap.onclick();
 assert.deepEqual(history.slice(-2),["swap","status"]);
 assert.equal(elements.target.textContent,"双音箱 · 左 卧室 (2) · 右 卧室");
 await elements.scan.onclick();
 assert.equal(list.value,second);
 assert.equal(right.value,first);
 elements.dual.checked=false;elements.single.onchange();
 assert.ok(right.disabled&&!right.required&&elements.rightField.hidden);
 await elements.selection.onsubmit(event);
 assert.deepEqual(history.slice(-2),["pick\n"+second,"status"]);
 assert.equal(elements.swap.hidden,true);
 assert.equal(elements.target.textContent,"播放到 卧室 (2) · 192.0.2.2");
 stereo="";roomName="stereo=卧室  HomePod";list.options=[];
 await ctx.update();
 assert.equal(elements.target.textContent,"播放到 stereo=卧室  HomePod");
 assert.ok(elements.mode.hidden&&elements.channelTools.hidden);
 assert.ok(keys.slice(2).every(k=>k==="A3B7"));
}
test().catch(err=>{console.error(err);process.exitCode=1});
