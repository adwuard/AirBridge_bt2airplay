// Render the final page of the MiniApp demo without a device or browser.
const fs = require('node:fs');
const path = require('node:path');
const { simulation, device } = require('../tuya/panel/tools/mock.cjs')();
const points = [];
device.onDpDataChange(({ dps }) => points.push(JSON.parse(dps[103]).q));
simulation.trend();
const mean = Math.round(points.reduce((sum, row) => sum + row[2], 0) / points.length);
const svg = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1100 370" width="1100" height="370">',
  '<title>AirBridge demo · Output bitrate and Bluetooth input buffer</title>',
  '<rect width="1100" height="370" rx="24" fill="#171e2b"/>',
  '<g font-family="Arial,sans-serif" fill="#f2f6ff">'];
const label = (x,y,text,size=17,color='#becadd',anchor='start') =>
  svg.push(`<text x="${x}" y="${y}" font-size="${size}" fill="${color}" text-anchor="${anchor}">${text}</text>`);
for (const [x,field,max,title] of [[96,2,2000,'Output bitrate  /  kbps'],[632,3,1600,'Input buffer  /  ms']]) {
  const y = n => 284 - Math.round(n * 184 / max);
  label(x-56,48,title,25,'white');
  for (let i=0;i<=4;i++) {
    const n = max*i/4;
    label(x-12,y(n)+6,n,16,'#b4bfd0','end');
    svg.push(`<path d="M${x} ${y(n)}h428" stroke="#343e51"/>`);
  }
  points.slice(-12).forEach((row,i)=>{
    const n = row[field];
    const color = field===3 && n<300 ? '#ff827e' : field===3 && n<600 ? '#ffbd73' : '#92a7ff';
    svg.push(`<rect x="${x+7+i*36}" y="${y(n)}" width="18" height="${284-y(n)}" rx="3" fill="${color}"/>`);
    if (field===3 && n<300) label(x+16+i*36,y(n)-10,n,17,color,'middle');
  });
  for (const [n,color] of field===2 ? [[mean,'#93e4d6']] : [[600,'#ffbd73'],[300,'#ff827e']])
    svg.push(`<path d="M${x} ${y(n)}h428" stroke="${color}" stroke-width="2" stroke-dasharray="5 4"/>`);
  label(x-56,335,field===2 ? 'Session mean  ·  '+mean+' kbps' : 'Watch  < 600 ms'.replace('<','&lt;'),19,field===2?'#93e4d6':'#ffbd73');
  if (field===3) label(x+190,335,'Low  &lt; 300 ms',19,'#ff827e');
}
svg.push('</g></svg>');
fs.writeFileSync(path.join(__dirname,'../docs/images/quality.svg'),svg.join('\n')+'\n');
