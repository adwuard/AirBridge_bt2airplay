"""Independent one-plate solder fixture, using the same P2S profile as the shell."""
import argparse
from zipfile import ZipFile
import json
import xml.etree.ElementTree as ET
import build as b

NAME = 'AB04-Solder'
PLATES=[('焊接 - 6 mm 定距条 ×2 + 翻面底托',[(30,128,93,1),(30,128,118,1),(31,128,155,1)])]

if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--verify-only', action='store_true',
                        help='Validate the existing fixture without running Bambu Studio')
    args = parser.parse_args()
    b.LABEL.update({30:'侧抽定距条',31:'翻面焊接底托'})
    if args.verify_only:
        b.verify(b.print_project(NAME), PLATES)
        raise SystemExit(0)
    # Reuse the released mono preset, including user machine settings.
    with ZipFile(b.print_project('AB04-P2S')) as src:
        config=json.loads(src.read('Metadata/project_settings.config'))
    dest=b.finish(b.project(NAME,PLATES,config),PLATES)
    b.verify(dest,PLATES)
    out=b.studio(NAME+'-slice','--slice','0','--export-3mf','check.3mf',dest)
    report=json.loads((out/'result.json').read_text())
    assert report['return_code']==0
    plate,=report['sliced_plates']
    assert not plate['warning_message'] and len(plate['objects'])==3
    with ZipFile(out/'check.3mf') as check:
        info=ET.fromstring(check.read('Metadata/slice_info.config')).find('plate')
        assert b.field(info,'support_used')==b.field(info,'outside')=='false'
        assert all(o.get('skipped')=='false' for o in info.findall('object'))
        assert b'G1 X' in check.read('Metadata/plate_1.gcode')
    print(plate['total_predication'],'seconds',sum(f['total_used_g'] for f in plate['filaments']),'g')
