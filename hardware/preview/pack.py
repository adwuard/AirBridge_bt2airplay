"""Pack the same AB-04 assembly and print positions in a self-contained browser viewer."""
import base64
import gzip
import json
from pathlib import Path
import struct
import sys

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent/'case'))
sys.path.insert(0, str(HERE.parent/'bambu'))
from ab04_paths import ASSEMBLY, MODELS, PARTS
from build import JOBS, LABEL, NAMES, COLORS, GUIDE_COLOR, project_colors, stl, triangles


def assembly(sma=False):
    blob = (MODELS / 'AB04.glb').read_bytes()
    magic, version, total, count, kind = struct.unpack_from('<4sIIII', blob)
    assert magic == b'glTF' and version == 2 and total == len(blob)
    scene = json.loads(blob[20:20+count])

    def get(index, dtype):
        a = scene['accessors'][index]
        v = scene['bufferViews'][a['bufferView']]
        return np.frombuffer(blob, dtype, a['count'], 28 + count + v['byteOffset'])

    def bundle(root):
        node = next(n for n in scene['nodes'] if n['name'] == root)
        return [root, *(scene['nodes'][i]['name'] for i in node['children'])]

    ids = {
        '03': [n['name'] for n in scene['nodes'] if n['name'][0].isdigit() and '-' in n['name']],
        '01': ['Shell'], '28': ['RGB window'], '02': ['Bottom'], '04': ['SMA key'], '12': ['Keycap'], '23': ['Reset cap'],
        '29': ['OLED Saddle'],
        'T': ['T18R cable tie'],
        'E': ['IPEX EVA', 'EVA adhesive'],
        'D': ['SSD1306', 'Demo screen']+[n['name'] for n in scene['nodes'] if n['name'].startswith('OLED ') and n['name']!='OLED Saddle'],
        'H': ['HMI-04', 'HMI legend', 'Annuli', 'Switch', 'Reset switch', 'Switch shields', 'Switch pads', 'Switch pins'], 'P': ['2x19 insulators', '38 pins'],
        'M': [n['name'] for n in scene['nodes'] if n['name'].startswith('WROVER-IE ')],
        'S': bundle('Coax'), 'A': bundle('Antenna grip')
    }
    keys = {n:key for key, names in ids.items() for n in names}
    assert len(keys) == len(scene['nodes'])
    for node in scene['nodes']:
        group = keys[node['name']]
        if sma and (group not in ('04', 'S', 'A') or node['name'] in ('Coax', 'IPEX plug', 'IPEX crimp')):
            continue
        prim, = scene['meshes'][node['mesh']]['primitives']
        color = scene['materials'][prim['material']]['name']
        pos = get(prim['attributes']['POSITION'], '(3,)<f4')
        # Invert export.py's glTF axes to get the original mm coordinates.
        xyz = pos[:, [0, 2, 1]].astype('d') * [1000, -1000, 1000]
        yield group, color, xyz, get(prim['indices'], '<u4')
    if sma:
        # Invert the print transforms of the actual right-end coupons.
        for num, key, color in [(19, '01', 'f2f2ea'), (20, '02', '2265cf')]:
            v, ix = np.unique(triangles(stl(num)), axis=0, return_inverse=True)
            if num == 19:
                v = v * [1, -1, -1] + [0, 0, 20.4]
            yield key, color, v + [35, 0, 0], ix


def usb_trial():
    """Mate the actual left-end coupons to a cropped devkit and example plug."""
    from electronics import devkit
    from model import USB_Z, USB_FACE, H, rect, usb, side, plug_body
    for num, key, color in [(21, '01', 'f2f2ea'), (22, '02', '2265cf')]:
        v, ix = np.unique(triangles(stl(num)), axis=0, return_inverse=True)
        if num == 21:
            v = v * [1, -1, -1] + [0, 0, H]
        yield key, color, v - [35, 0, 0], ix
    end = rect(-36, 0, 26, 50, -1, 30)
    for color, models in devkit().items():
        for part in models:
            if part.bounding_box()[0] >= -23:
                continue
            m = (part ^ end).to_mesh()
            if len(m.tri_verts):
                yield 'M', color, m.vert_properties[:, :3], m.tri_verts
    # Only the rubber envelope is the design gauge. The contact sleeve is illustrative.
    tip = usb(USB_FACE-.05, USB_Z, 8.24, 2.66, 5.4, 1.28)
    tip -= usb(USB_FACE-.15, USB_Z, 7.64, 2.06, 5.6, .98)
    for color, part in [('b8c1c6', tip), ('dedfdc', plug_body()),
                        ('a2a9b0', side(-59, USB_Z, 6.0, 3.0)),
                        ('e3e5ea', side(-65, USB_Z, 4.2, 6.0))]:
        m = part.to_mesh()
        yield 'C', color, m.vert_properties[:, :3], m.tri_verts


def encode(parts):
    # Delta coding by axis, 1 µm display precision. Full precision meshes stay in the 3MFs.
    raw = bytearray()
    lookup = []
    for key, color, xyz, ix in parts:
        assert ix.max() < len(xyz) < 32767
        coords = np.rint(xyz.T * 1000).astype('<i4')
        delta = np.diff(coords, axis=1, prepend=0).astype('<i4')
        raw.extend(delta.tobytes())
        raw.extend(np.diff(ix.ravel().astype('<i4'), prepend=0).astype('<i2').tobytes())
        assert len(raw) % 4 == 0
        lookup.append([key, color, len(xyz), ix.size])
    return dict(meshes=lookup, blob=base64.b64encode(gzip.compress(raw, mtime=0)).decode('ascii'))


def plate_data():
    result = []
    estimates = json.loads((HERE.parent / 'bambu/estimates.json').read_text())
    for name, plates in JOBS.items():
        for index, (title, layout) in enumerate(plates, 1):
            info = estimates[len(result)]
            assert info['project'] == name and info['plate'] == index
            parts = []
            groups = []
            for i, (num, x, y, extruder) in enumerate(layout):
                src = stl(num, name)
                full = triangles(src)
                center = (full.min(0)+full.max(0))/2
                delta = np.array([x-128-center[0], y-128-center[1], 0])
                groups.append([f'{num:02}', LABEL[num], src.name])
                regions = [(src, GUIDE_COLOR if num == 28 and 'AMS' not in name else project_colors(name)[extruder-1])]
                if num == 3 and 'AMS' in name:
                    regions = [(PARTS/'plate-regions'/(n+'.stl'), c) for n,c in zip(NAMES, COLORS)]
                for path, c in regions:
                    v, ix = np.unique(triangles(path), axis=0, return_inverse=True)
                    parts.append((str(i), c[1:], v + delta, ix))
            result.append(dict(title=title, groups=groups, **info, **encode(parts)))
    return result


def render(template, target, data):
    page = (HERE / template).read_text()
    if '/*CUT_JS*/' in page:
        page = page.replace('/*CUT_JS*/', (HERE/'section.js').read_text())
        page = page.replace('<!--CUT_PANEL-->', (HERE/'section.html.in').read_text())
        page = page.replace('/*CUT_CSS*/', (HERE/'section.css').read_text())
    for keyword, value in [('/*ENGINE*/', (HERE / 'render.js').read_text()),
                           ('/*GEOMETRY*/', json.dumps(data, separators=(',', ':'), ensure_ascii=False))]:
        assert page.count(keyword) == 1
        page = page.replace(keyword, value)
    target.write_text(page)
    print(target, target.stat().st_size)


if __name__ == '__main__':
    from clearance import assess, save_csv
    data = encode(assembly())
    blob = (MODELS / 'AB04.glb').read_bytes()
    json_length = struct.unpack_from('<I', blob, 12)[0]
    data['names'] = [n['name'] for n in json.loads(blob[20:20+json_length])['nodes']]
    assert len(data['names']) == len(data['meshes'])
    # Invert the bed transform of the original graphite shell. Other
    # assembly groups are shared and keep their original picking IDs.
    v, ix = np.unique(triangles(stl(1, 'AB04-P2S-AMS')), axis=0, return_inverse=True)
    data['classic'] = encode([('01', '252d3a', v * [1, -1, -1] + [0, 0, 20.4], ix)])
    data['checks'] = assess()
    save_csv(data['checks'], HERE / 'AB04-gaps.csv')
    data['sma'] = encode(assembly(sma=True))
    data['usb'] = encode(usb_trial())
    data['beds'] = plate_data()
    render('viewer.html.in', ASSEMBLY / 'AB04-3D.html', data)
