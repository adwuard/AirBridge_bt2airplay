"""AB-04 nominal gaps and discrete simultaneous translations, dimensions in mm."""
from itertools import product
import csv
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "case"))
import model as m


def assess():
    p = m.parts()
    lid, tray = m.top(), m.base()
    enclosure = lid + tray
    fillets = sum((m.disc(x, y, 8.90, 2.4, 2.30) for x, y in m.switch_pins()), m.M())
    tips = sum((m.disc(x, y, 12.8, 1.90, .70) for x, y in m.pinxy()), m.M())
    # External rubber swept along X up to its seated position. Metal mating
    # contacts inside the connector and off-axis insertion are not modeled.
    plug_path = m.usb(-66., m.USB_Z, m.PLUG_W, m.PLUG_H, 66+m.USB_FACE-.05, m.PLUG_R)
    aa = m.rect(m.DISPLAY_X, m.DISPLAY_Y, m.AA_W, m.AA_D, m.GLASS_TOP, 6.)
    face = m.faceplate()
    pairs = {
        'usb': (p['typec'], enclosure),
        'plug': (p['usb_plug'], enclosure),
        'plugPath': (plug_path, enclosure),
        'screen': (m.oled_glass(), lid),
        'aa': (aa, lid + face),
        'sw1': (p['switch'], m.cap()),
        'sw2': (p['reset'], m.reset_cap()),
        'sw1Spare': (p['switch'], m.cap(.4)),
        'sw2Spare': (p['reset'], m.reset_cap(.4)),
        'joints': (fillets, tray),
        'led': (p['rgb'], m.diffuser()),
        'hold': (p['upper'], m.hold_downs()),
        'rails': (p['rails'], enclosure),
        'tips': (tips, enclosure),
        'saddleLid': (m.oled_saddle(), lid),
    }
    shifts = [(0., 0., 0.), *product((-m.STOP_X, m.STOP_X),
                                     (-m.STOP_Y, m.STOP_Y), (0., m.STOP_Z))]
    def measure(a, b):
        # Zero-area face contact is allowed. Test positive volume separately.
        d = a.min_gap(b, 5)
        if d < 1e-6 and (a ^ b).volume() > 1e-6:
            raise ValueError('Unexpected interference between test solids')
        assert d < 5, 'Increase the search distance'
        return round(d, 5)
    samples = []
    for v in shifts:
        gaps = {k: measure(a.translate(v), b) for k, (a,b) in pairs.items()}
        for key in ('pcb','typec','upper','rails','oled','display back','J2 pins',
                    'module','battery','ufl','switch','reset','rgb','boot','en'):
            moved = p[key].translate(v)
            for surface in (lid, tray):
                if (surface ^ moved).volume() > 1e-6:
                    raise ValueError((key, v, 'positive intersection'))
        samples.append(dict(offset=v, gaps=gaps))
    # Check free movement through the shell independently from the switch.
    # Positions after contact are only a test of the apertures.
    assert min(row['gaps']['aa'] for row in samples) > .44
    for cap in (m.cap(), m.reset_cap(), m.cap(.4), m.reset_cap(.4)):
        for x,y in ((0,0),(.198,0),(-.198,0),(0,.198),(0,-.198)):
            for stroke in (0.,.2,.45,.55,.65):
                moved = cap.translate((x,y,-stroke))
                for part in (lid,face):
                    if (moved ^ part).volume()>1e-6:
                        raise ValueError(('Keycap', x, y, stroke))
    fixed = {
        'saddle': (m.oled_saddle(), m.oled_pcb()),
        'tips': (m.oled_saddle(), tips),
        'wireBase': (m.cable(), tray),
        'wireSolder': (m.cable(), fillets),
        'ipex': (p['ufl'], p['upper']),
        'plugGap': (m.ipex_plug(), p['upper']),
        'hex': (m.short_antenna()[0][-1], enclosure)
    }
    eva=dict(x=m.EVA_X,y=m.EVA_Y,top=m.CARD_Z,free=m.EVA_FREE,tape=m.EVA_TAPE,
             side=m.EVA_SIDE,squeeze=round(m.EVA_SQUEEZE,4))
    return dict(eva=eva,samples=samples, minimum={k:min(row['gaps'][k] for row in samples)
                                          for k in pairs},
                fixed={k:measure(a,b) for k,(a,b) in fixed.items()})


def save_csv(checks, path):
    columns = dict(usb='USB-C 母座到壳', plug='线头包胶到壳', plugPath='直插扫掠到壳',
                   screen='玻璃到屏框', aa='AA 正投影到窗口', sw1='红帽 12', sw2='白帽 23',
                   sw1Spare='红帽 13', sw2Spare='白帽 24', joints='开关焊点到底盖',
                   led='灯珠到导光件', hold='上板到限位柱', rails='P1/P2 到壳',
                   tips='排针焊点到壳', saddleLid='屏托到上壳')
    assert columns.keys() == checks['minimum'].keys()
    with path.open('w', newline='', encoding='utf-8-sig') as f:
        rows = csv.writer(f)
        rows.writerow(['位置', 'ΔX (mm)', 'ΔY (mm)', 'ΔZ (mm)',
                       *(name+' (mm)' for name in columns.values())])
        for idx, sample in enumerate(checks['samples']):
            rows.writerow([f'偏移 {idx}' if idx else '标称', *sample['offset'],
                           *(sample['gaps'][k] for k in columns)])


if __name__ == '__main__':
    print(json.dumps(assess(), indent=2))
