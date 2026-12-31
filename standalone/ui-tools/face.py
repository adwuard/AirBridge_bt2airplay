"""Regenerate AirBridge's OFL bitmap subset from unifont-16.0.04.hex.gz."""
import gzip,sys,re
from pathlib import Path
base=Path(__file__).resolve().parents[1]/"main"
chars=set(''.join(chr(i) for i in range(32,127)))|set(re.findall('[一-鿿]',(base/'controls.c').read_text()))|set('卧室主次客厅书房阳台浴卫厨餐儿童衣帽间影音娱乐工作办公室一二三四五楼左右前后家起居大小组合设备单双声道（）')
with gzip.open(sys.argv[1],'rt') as f:
    glyphs={chr(int(k,16)):v for k,v in (s.strip().split(':') for s in f) if chr(int(k,16)) in chars}
assert not chars-glyphs.keys()
with (base/'face.h').open('w') as out:
    print('// AirBridge face. Subset derived from GNU Unifont 16.0.04 under SIL OFL 1.1. See NOTICE and OFL-1.1.txt.',file=out)
    print('static const struct { const char *text; unsigned width; uint16_t bits[16]; } face[] = {',file=out)
    for c in sorted(chars):
        s=glyphs[c]; n=len(s)//16
        bits=','.join('0x'+s[i:i+n].ljust(4,'0') for i in range(0,len(s),n))
        print('{"'+c.replace('\\','\\\\').replace('"','\\"')+'",'+str(n*4)+',{'+bits+'}},',file=out)
    print('};',file=out)
