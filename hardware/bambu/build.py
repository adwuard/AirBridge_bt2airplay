"""Build unsliced AB-04 projects using the installed Bambu Studio presets and CLI."""
import argparse
import sys
import json
import os
from pathlib import Path
from subprocess import run
from zipfile import ZipFile, ZIP_DEFLATED
import xml.etree.ElementTree as ET
import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "case"))
from ab04_paths import PARTS, part_dir, print_project
TMP = HERE.parents[1] / '.work' / 'ab04'
APP = Path(os.getenv('BAMBU_CONTENTS', '/Applications/BambuStudio.app/Contents'))
CLI = APP / 'MacOS/BambuStudio'
PROFILES = APP / 'Resources/profiles/BBL'
COLORS = ['#252D3A', '#1856C8', '#F2F2EA', '#E63137']
NAMES = ['Graphite', 'Blue', 'Ivory', 'Red']
MACHINE = 'Bambu Lab P2S 0.4 nozzle'
PROCESS = '0.20mm Standard @BBL P2S'
FILAMENT = 'Generic PETG @BBL P2S'
TRANSLUCENT = 'Bambu PETG Translucent @BBL P2S 0.4 nozzle'
GUIDE_COLOR = '#D9EFFF'  # Preview tint for the clear guide, separate from opaque ivory.
INVALID_NAME_CHARS = frozenset(r'<>:/\|?*"')


def check_name(name):
    # Studio's CLI can slice a plate whose name the desktop app rejects.
    if not name.strip() or INVALID_NAME_CHARS.intersection(name):
        raise ValueError(f'Invalid Bambu Studio name: {name!r}')


def studio(tag, *args):
    out = TMP / tag
    out.mkdir(exist_ok=True, parents=True)
    with (out / 'studio.log').open('w') as log:
        run([CLI, '--datadir', TMP / 'data', '--debug', '3', '--outputdir', out,
             '--arrange', '0', '--orient', '0', *args], check=True, cwd=out,
            stdout=log, stderr=log)
    return out


def preset(kind, name):
    # The CLI accepts full JSON only. It silently substitutes its generic defaults
    # if given leaf files that rely on inheritance or machine templates.
    leaf = json.loads((PROFILES / kind / (name + '.json')).read_text())
    parent = leaf.pop('inherits', '')
    result = preset(kind, parent) if parent else {}
    for template in leaf.pop('include', []):
        result.update(preset(kind, template))
    result.update(leaf)
    return result


def project_filaments(name):
    return [FILAMENT] * 4 + [TRANSLUCENT] if 'AMS' in name else [FILAMENT]


def settings(project_name):
    TMP.mkdir(exist_ok=True, parents=True)
    (TMP / 'data').mkdir(exist_ok=True)
    inputs = []
    colors = project_colors(project_name)
    profiles = [('machine', MACHINE), ('process', PROCESS)]
    profiles.extend(('filament', name) for name in project_filaments(project_name))
    for index, (kind, name) in enumerate(profiles):
        profile = preset(kind, name)
        key = {'machine': 'printer', 'process': 'print', 'filament': 'filament'}[kind]
        profile[key + '_settings_id'] = [name] if kind == 'filament' else name
        if kind == 'filament':
            profile['filament_colour'] = profile['default_filament_colour'] = [colors[index-2]]
        file = TMP / f'{kind}{index}.json'
        file.write_text(json.dumps(profile, indent=2))
        inputs.append(str(file))
    out = studio(f'presets{len(colors)}', '--load-settings', ';'.join(inputs[:2]),
                 '--load-filaments', ';'.join(inputs[2:]), '--export-3mf',
                 'seed.3mf', PARTS / '01-shell.stl')
    with ZipFile(out / 'seed.3mf') as z:
        config = json.loads(z.read('Metadata/project_settings.config'))
    return config


# Part number, axis-aligned bounding box centre on the bed in mm, filament (1-based).
FIT = ('01 试装 - SMA 下开口 + 补口', [
    (19, 98, 128, 1), (20, 134, 128, 1), (4, 164, 128, 1)])
USB = ('02 试装 - USB-C 9.55 × 3.90 + 卡扣', [
    (21, 93, 145, 1), (22, 129, 145, 1), (15, 162, 155, 1),
    (16, 162, 135, 1), (0, 128, 102, 1), (12, 184, 107, 1), (23, 184, 128, 1)])
MONO = ('03 正式 - 单色全套 + 29 OLED 加高托架', [
    (1, 116, 175, 1), (2, 116, 126, 1), (3, 116, 79, 1),
    (4, 186, 147, 1), (12, 186, 110, 1), (23, 186, 87, 1), (29, 188, 178, 1)])
TOOLS = ('04 选用 - 量块 + 备用键帽', [
    (18, 110, 136, 1), (18, 110, 120, 1), (13, 145, 141, 1), (14, 145, 115, 1), (24, 172, 141, 1), (25, 172, 115, 1), (26, 84, 142, 1), (27, 84, 115, 1)])
STAND = ('05 选用 - 14° 桌托', [(17, 128, 128, 1)])
GUIDE = ('06 后装 - 全窗导光件 透光 PETG', [(28,128,128,1)])
AMS_GUIDE = ('03 导光柱 28 - PETG Translucent', [(28, 128, 128, 5)])
SHELL = ('01 正式 - 壳体 + 29 OLED 加高托架', [(1, 128, 153, 1), (2, 128, 103, 1), (29,128,72,1)])
WHITE = ('01 正式 - 象牙白壳体 + 29 OLED 加高托架', [(num,x,y,3) for num,x,y,_ in SHELL[1]])
AMS = ('02 正式 - 四色面板 + 红色小件', [
    (3, 117, 128, 1), (4, 184, 141, 4), (12, 184, 113, 4), (23, 184, 90, 3)])
RISER = ('补打 - 29 OLED 加高托架', [(29, 128, 128, 1)])
JOBS = {'AB04-P2S': [FIT, USB, MONO, TOOLS, STAND, GUIDE], 'AB04-P2S-AMS': [SHELL, AMS, AMS_GUIDE],
        'AB04-P2S-AMS-White': [WHITE, AMS, AMS_GUIDE], 'AB04-OLED-29': [RISER]}
LABEL = {29: 'OLED 加高托架 2.40 mm', 28: '全窗导光件 13.4 mm', 0: '通孔试片', 1: 'C 槽上壳', 2: '补口底盖', 3: '装饰面板', 4: 'SMA 双柱压片',
         26: '主键帽侧隙 0.3 mm', 27: '复位帽侧隙 0.3 mm',
         23: '复位帽 0.2 mm', 24: '复位帽 0.4 mm', 25: '复位帽 0.0 mm',
         12: '主键帽 0.2 mm', 13: '键帽 0.4 mm', 14: '键帽 0.0 mm',
         15: '卡槽试片', 16: '卡扣试片', 17: '14° 桌托', 18: '6 mm 量块',
         19: 'SMA 下开 C 槽', 20: 'SMA 底盖补口', 21: 'USB-C 收口上壳', 22: 'USB-C 收口底盖'}
CORE = 'http://schemas.microsoft.com/3dmanufacturing/core/2015/02'
MAT = '1 0 0 0 1 0 0 0 1 '


def stl(part, project=None):
    if part == 1 and project == 'AB04-P2S-AMS':
        return PARTS / 'options/classic' / '01-shell.stl'
    path, = part_dir(part).glob(f"{part:02}-*.stl")
    return path


def triangles(path):
    data = path.read_bytes()
    v = np.frombuffer(data, dtype='3f4,(3,3)f4,u2', offset=84)['f1'].reshape(-1, 3)
    assert np.isfinite(v).all() and len(v) == 3 * int.from_bytes(data[80:84], 'little')
    return v


def mesh(resources, file, index):
    xyz = triangles(file)
    v, ix = np.unique(xyz, axis=0, return_inverse=True)
    obj = ET.SubElement(resources, 'object', id=str(index), type='model')
    geo = ET.SubElement(obj, 'mesh')
    points = ET.SubElement(geo, 'vertices')
    for x, y, z in v:
        ET.SubElement(points, 'vertex', x=str(x), y=str(y), z=str(z))
    faces = ET.SubElement(geo, 'triangles')
    for i, j, k in ix.reshape(-1, 3):
        ET.SubElement(faces, 'triangle', v1=str(i), v2=str(j), v3=str(k))


def metadata(element, **fields):
    for k, val in fields.items():
        if k in ('name', 'plater_name'):
            check_name(val)
        ET.SubElement(element, 'metadata', key=k, value=str(val))


def origin(j, count):
    cols = int(np.ceil(np.sqrt(count)))
    return np.array([j % cols, -(j // cols), 0]) * (256 * 1.2)


def project_colors(name):
    if name == 'AB04-OLED-29':
        return [COLORS[2]]
    return COLORS + [GUIDE_COLOR] if 'AMS' in name else COLORS[:1]


def project(name, plates, config):
    check_name(name)
    n = len(config['filament_colour'])
    config.update(curr_bed_type='Textured PEI Plate', wall_loops='3', wall_generator='arachne',
                  wipe_tower_x=['24'] * len(plates), wipe_tower_y=['184'] * len(plates),
                  filament_map=['1'] * n, filament_map_2=['1'] * n, filament_nozzle_map=['1'] * n,
                  filament_volume_map=['0'] * n)
    config['different_settings_to_system'][0] = 'wall_loops;wall_generator'
    model = ET.Element('model', unit='millimeter', xmlns=CORE, **{'xml:lang':'en-US',
                       'xmlns:BambuStudio':'http://schemas.bambulab.com/package/2021'})
    ET.SubElement(model, 'metadata', name='Application').text = 'BambuStudio-' + config['version']
    ET.SubElement(model, 'metadata', name='BambuStudio:3mfVersion').text = '1'
    ET.SubElement(model, 'metadata', name='Title').text = name
    resources = ET.SubElement(model, 'resources')
    build = ET.SubElement(model, 'build')
    objects = ET.Element('config')
    beds = []
    idx = 0
    for j, (title, layout) in enumerate(plates):
        bed = ET.Element('plate')
        beds.append(bed)
        metadata(bed, plater_id=j+1, plater_name=title, locked='false')
        for num, x, y, filament in layout:
            full = stl(num, name)
            xyz = triangles(full)
            offset = np.array([x, y, 0]) - (xyz.min(0) + xyz.max(0)) / 2
            offset[2] = -xyz[:, 2].min()
            loc = offset + origin(j, len(plates))
            regions = [full]
            if num == 3 and 'AMS' in name:
                regions = [PARTS / 'plate-regions' / (color+'.stl') for color in NAMES]
            oid = idx + len(regions) + 1
            meta = ET.SubElement(objects, 'object', id=str(oid))
            metadata(meta, name=f'{num:02} {LABEL[num]}', extruder=filament)
            if num == 17:
                metadata(meta, enable_support=1)
            for k, region in enumerate(regions):
                idx += 1
                mesh(resources, region, idx)
                part = ET.SubElement(meta, 'part', id=str(idx), subtype='normal_part')
                metadata(part, name=region.name)
                if len(regions) > 1:
                    metadata(part, extruder=k+1)
            components = ET.SubElement(ET.SubElement(resources, 'object', id=str(oid), type='model'),
                                       'components')
            for part in meta.findall('part'):
                ET.SubElement(components, 'component', objectid=part.get('id'))
            ET.SubElement(build, 'item', objectid=str(oid), transform=MAT + ' '.join(map(str, loc)),
                          printable='1')
            metadata(ET.SubElement(bed, 'model_instance'), object_id=oid, instance_id=0,
                     identify_id=oid+100)
            idx = oid
    objects.extend(beds)
    src = TMP / (name + '.3mf')
    with ZipFile(src, 'w', ZIP_DEFLATED) as z, ZipFile(PARTS / '03-faceplate-4C.3mf') as base:
        for path in ['[Content_Types].xml', '_rels/.rels']:
            z.writestr(path, base.read(path))
        z.writestr('3D/3dmodel.model', ET.tostring(model, encoding='utf-8', xml_declaration=True))
        z.writestr('Metadata/model_settings.config', ET.tostring(objects, encoding='utf-8', xml_declaration=True))
        z.writestr('Metadata/project_settings.config', json.dumps(config, indent=2))
    folder = studio(name, '--export-3mf', name+'.3mf', src)
    return folder / (name + '.3mf')


def coords(node):
    a = np.fromstring(node.attrib['transform'], sep=' ').reshape(4, 3)
    assert np.allclose(a[:3], np.eye(3))
    return a[3]


def field(node, key):
    return node.find(f"metadata[@key='{key}']").get('value')


def finish(raw, plates):
    # This version of Studio's CLI drops plate titles during export.
    dest = print_project(raw.stem)
    dest.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(raw) as data, ZipFile(dest, 'w', ZIP_DEFLATED) as out:
        for path in data.namelist():
            body = data.read(path)
            if path == 'Metadata/model_settings.config':
                tree = ET.fromstring(body)
                for bed, (name, _) in zip(tree.findall('plate'), plates, strict=True):
                    check_name(name)
                    bed.find("metadata[@key='plater_name']").set('value', name)
                body = ET.tostring(tree, encoding='utf-8', xml_declaration=True)
            out.writestr(path, body)
    return dest


def verify(dest, plates):
    with ZipFile(dest) as z:
        assert z.testzip() is None and not any('gcode' in f for f in z.namelist())
        cfg = json.loads(z.read('Metadata/project_settings.config'))
        n = len(project_filaments(dest.stem))
        assert cfg['filament_colour'] == project_colors(dest.stem) and cfg['filament_type'] == ['PETG'] * n
        assert cfg['filament_settings_id'] == project_filaments(dest.stem)
        if 'AMS' in dest.stem:
            assert plates[2] == AMS_GUIDE
            assert cfg['filament_ids'][4] == preset('filament', TRANSLUCENT)['filament_id']
        assert cfg['printer_settings_id'] == MACHINE and cfg['print_settings_id'] == PROCESS
        assert cfg['curr_bed_type'] == 'Textured PEI Plate' and cfg['wall_loops'] == '3'
        assert cfg['layer_height'] == '0.2' and cfg['nozzle_diameter'] == ['0.4']
        assert cfg['printable_area'] == ['0x0', '256x0', '256x256', '0x256']
        machine = preset('machine', MACHINE)
        for k in ('machine_start_gcode', 'machine_end_gcode', 'change_filament_gcode'):
            assert cfg[k].strip() == machine[k].strip()
        model = ET.fromstring(z.read('3D/3dmodel.model'))
        assert model.get('unit') == 'millimeter'
        meta = ET.fromstring(z.read('Metadata/model_settings.config'))
        check_name(model.findtext("{*}metadata[@name='Title']", ''))
        for entry in meta.iter('metadata'):
            if entry.get('key') in ('name', 'plater_name'):
                check_name(entry.get('value', ''))
        assert len(model.findall('.//{*}item')) == sum(len(layout) for title, layout in plates)
        for j, (bed, (name, layout)) in enumerate(zip(meta.findall('plate'), plates, strict=True)):
            assert field(bed, 'plater_name') == name and z.read(f'Metadata/plate_{j+1}.png')
            boxes = []
            for instance, (num, x, y, filament) in zip(bed.findall('model_instance'), layout, strict=True):
                oid = field(instance, 'object_id')
                obj = meta.find(f"object[@id='{oid}']")
                assert field(obj, 'name') == f'{num:02} {LABEL[num]}'
                assert int(field(obj, 'extruder')) == filament
                if num == 17:
                    assert field(obj, 'enable_support') == '1'
                item = model.find(f".//{{*}}item[@objectid='{oid}']")
                offset = coords(item) - origin(j, len(plates))
                parts = model.findall(f".//{{*}}object[@id='{oid}']/{{*}}components/{{*}}component")
                source_stl = stl(num, dest.stem)
                full = triangles(source_stl)
                shift = np.array([x, y, 0.]) - (full.min(0) + full.max(0)) / 2
                shift[2] = 0
                sources = [source_stl]
                if num == 3 and 'AMS' in dest.stem:
                    sources = [PARTS / 'plate-regions' / (color+'.stl') for color in NAMES]
                    assert [field(p, 'extruder') for p in obj.findall('part')] == ['1','2','3','4']
                for part, source in zip(parts, sources, strict=True):
                    path = next(v for k,v in part.attrib.items() if k.endswith('}path'))
                    doc = ET.fromstring(z.read(path.lstrip('/')))
                    mesh = doc.find(".//{*}object[@id='%s']/{*}mesh" % part.get('objectid'))
                    v = np.array([[float(p.get(k)) for k in 'xyz'] for p in mesh.findall('.//{*}vertex')])
                    t = np.array([[int(p.get(k)) for k in ('v1','v2','v3')] for p in mesh.findall('.//{*}triangle')])
                    observed = v[t].reshape(-1, 3) + offset + coords(part)
                    expected = triangles(source) + shift
                    assert len(observed) == len(expected)
                    assert np.allclose(np.sort(observed, 0), np.sort(expected, 0), atol=.0001, rtol=0)
                lo, hi = full.min(0) + shift, full.max(0) + shift
                assert lo[2] == 0 and min(lo[:2]) > 10 and max(hi) < 246
                for a, b in boxes:
                    assert np.any(lo[:2] - b[:2] >= 6) or np.any(a[:2] - hi[:2] >= 6)
                boxes.append((lo, hi))
            print(dest.name, name, len(boxes), 'objects OK', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--verify-only', action='store_true')
    parser.add_argument('--slice', action='store_true', help='Check toolpaths offline in .work only')
    args = parser.parse_args()
    estimates = []
    for name, plates in JOBS.items():
        if not args.verify_only:
            finish(project(name, plates, settings(name)), plates)
        dest = print_project(name)
        verify(dest, plates)
        if args.slice:
            out = studio(name + '-slice', '--slice', '0', '--export-3mf', 'check.3mf', dest)
            report = json.loads((out / 'result.json').read_text())
            assert report['return_code'] == 0
            for plate, (_, layout) in zip(report['sliced_plates'], plates, strict=True):
                assert not plate['warning_message'], plate['warning_message']
                assert len(plate['objects']) == len(layout)
                assert len(plate['filaments']) == (4 if layout == AMS[1] else 1)
                if layout == AMS_GUIDE[1]:
                    filament, = plate['filaments']
                    assert filament['id'] == 5 and filament['filament_id'] == preset('filament', TRANSLUCENT)['filament_id']
                    assert plate['filament_change_times'] == 0
                estimates.append(dict(project=name, plate=plate['id'],
                    minutes=round(plate['total_predication']/60),
                    grams=round(sum(f['total_used_g'] for f in plate['filaments']),2),
                    changes=plate['filament_change_times'], support=layout==STAND[1]))
            with ZipFile(out / 'check.3mf') as check:
                assert check.testzip() is None
                info = ET.fromstring(check.read('Metadata/slice_info.config'))
                for bed, (title, _) in zip(info.findall('plate'), plates, strict=True):
                    assert field(bed, 'outside') == 'false'
                    assert field(bed, 'support_used') == ('true' if title == STAND[0] else 'false')
                    assert all(o.get('skipped') == 'false' for o in bed.findall('object'))
                for i in range(1, len(plates)+1):
                    code = check.read(f'Metadata/plate_{i}.gcode')
                    assert b'G1 X' in code and b' E' in code
                    print(name, i, 'sliced', len(code), 'bytes', flush=True)
    if args.slice:
        (HERE / 'estimates.json').write_text(json.dumps(estimates,indent=2)+'\n')
