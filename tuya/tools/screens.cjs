// Generate the tutorial images via firmware screen_render.
// Run node tuya/tools/screens.cjs --write after changing the UI or glyphs.
const { execFileSync } = require('node:child_process');
const assert = require('node:assert/strict');
const zlib = require('node:zlib');
const fs = require('node:fs');
const path = require('node:path');
process.chdir(path.resolve(__dirname,'../..'));
fs.mkdirSync('.work/tuya',{recursive:true});
const exe = '.work/tuya/screens';
execFileSync('cc',['-std=c11','-Wall','-Wextra','-Werror','-DAIRBRIDGE_TUYA','-Istandalone/main',
  'standalone/main/controls.c','tuya/tests/screens.c','-o',exe]);
const data = execFileSync(exe);
const labels = ['setup','online','rejoin','license','ready','pairing','connected','streaming','qos','session','delay'];
assert.equal(data.length,labels.length*1024);
function int(v) {const a=Buffer.alloc(4);a.writeUInt32BE(v);return a;}
function block(type,data) {
  const b=Buffer.concat([Buffer.from(type),data]);
  return Buffer.concat([int(data.length),b,int(zlib.crc32(b))]);
}
labels.forEach((key,i)=>{
  const file = 'tuya/panel/src/art/oled_'+key+'.png';
  const bytes = Buffer.alloc((512*3+1)*256);
  let k=0;
  for(let y=0;y<256;y++) {
    bytes[k++]=0;
    for(let x=0;x<512;x++) {
      const lit = data[i*1024+(y>>5)*128+(x>>2)] & (1<<((y>>2)%8));
      bytes[k++]=lit?163:12;
      bytes[k++]=lit?222:19;
      bytes[k++]=lit?255:26;
    }
  }
  if (process.argv[2]==='--write') {
    const png=Buffer.concat([Buffer.from('89504e470d0a1a0a','hex'),
      block('IHDR',Buffer.concat([int(512),int(256),Buffer.from([8,2,0,0,0])])),
      block('IDAT',zlib.deflateSync(bytes,{level:9})),block('IEND',Buffer.alloc(0))]);
    fs.writeFileSync(file,png);
  }
  const png = fs.readFileSync(file);
  assert(zlib.inflateSync(png.subarray(41,41+png.readUInt32BE(33))).equals(bytes),'Stale OLED example '+file);
});
console.log(labels.length+' OLED guide images match the Tuya framebuffer.');
