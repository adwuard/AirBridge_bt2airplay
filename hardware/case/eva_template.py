"""Print at 100% on A4. The board is flipped about X, leaving USB on the left."""
from ab04_paths import ASSEMBLY
from model import (PCB_X, DISPLAY_X, DISPLAY_Y, EVA_X, EVA_Y, EVA_SIDE,
                   EVA_FREE, EVA_GAP, EVA_SQUEEZE, IPEX_X, IPEX_D, outline_points,
                   pinxy, switch_pins)


def sheet():
    # The PCB lower-left datum becomes upper-left on the reverse side (SVG y down).
    x, y, a = EVA_X - PCB_X, EVA_Y + 15, EVA_SIDE / 2
    outline = outline_points()
    right = max(p[0] for p in outline)
    cx, cy, edge = 33 + 2*x, 160 + 2*y, 33 + 2*right
    path = ' '.join(f'{u:.3f},{v:.3f}' for u, v in outline)
    pins = pinxy() + switch_pins() + [(DISPLAY_X - 3.81 + i*2.54, DISPLAY_Y + 12) for i in range(4)]
    holes = ''.join(f'<circle cx="{u-PCB_X:.3f}" cy="{v+15:.3f}" r=".50"/>' for u, v in pins)
    return f"""<svg xmlns="http://www.w3.org/2000/svg" width="210mm" height="297mm" viewBox="0 0 210 297">
<title>AB-04 | HMI-04D 背面 · IPEX 防脱泡棉定位纸样</title>
<style>
text{{font-family:"PingFang SC","Noto Sans CJK SC",sans-serif;font-size:3.8px;fill:#20314b}}
.head{{font-size:6px;font-weight:650}} .label{{font-weight:600;fill:#086562}}
.sm{{font-size:3.35px;fill:#47617a}} .dim{{stroke:#076762;fill:none;stroke-width:.32}}
@media print{{@page{{size:A4;margin:0}}}}
</style>
<rect width="210" height="297" fill="white"/>
<defs><g id="board">
<polygon points="{path}" stroke="#213551" stroke-width=".18" fill="none"/>
<g stroke="#597087" stroke-width=".14" fill="none">{holes}</g>
<rect x="{x-a:.2f}" y="{y-a:.2f}" width="{EVA_SIDE}" height="{EVA_SIDE}" fill="#caeee7" stroke="#076762" stroke-width=".14"/>
</g></defs>
<text x="18" y="20" class="label">AB-04　 /　 HMI-04D　　　　　　　　　　　　　　A4　 ·　 mm</text>
<text x="18" y="32" class="head">IPEX 防脱泡棉　上板背面定位纸样</text>
<path d="M18 39H192" stroke="#a4b2c3" stroke-width=".3"/>
<text x="18" y="50" class="label">01　实际尺寸　1 ∶ 1</text>
<text x="18" y="59">打印选 100%，关闭「适应纸张」。先用直尺核对右侧标尺，再裁切左侧纸样。</text>
<g transform="translate(28 75)"><use href="#board"/></g>
<text x="60" y="72" text-anchor="middle" class="sm">P2</text>
<text x="33" y="91" class="sm">USB-C</text>
<text x="60" y="111" text-anchor="middle" class="sm">P1</text>
<path class="dim" d="M123 88h50m-50 -3v6m50 -6v6m-25 -5v4"/>
<text x="148" y="82" text-anchor="middle" class="label">50.00 mm</text>
<text x="148" y="99" text-anchor="middle">绿色方框沿边线中心挖空</text>
<text x="148" y="106" text-anchor="middle">{EVA_SIDE:g} × {EVA_SIDE:g} mm　单面背胶</text>
<path d="M18 121H192" stroke="#a4b2c3" stroke-width=".3"/>
<text x="18" y="132" class="label">02　背面朝上　2 ∶ 1　仅供对位</text>
<text x="18" y="141">USB-C 在左，P2 在上。按板边及排针对齐，胶面贴上板，泡棉面朝下板扣头。</text>
<g transform="translate(33 160) scale(2)">
<use href="#board"/>
<circle cx="{IPEX_X-PCB_X:.2f}" cy="{y:.2f}" r="{IPEX_D/2}" fill="none" stroke="#885b00" stroke-dasharray=".45 .3" stroke-width=".18"/>
<path d="M{x-1:.2f} {y:.2f}h2m-1 -1v2" stroke="#076762" stroke-width=".15"/>
</g>
<path class="dim" d="M{cx:g} {cy-EVA_SIDE-1:g}V151M{edge:g} 158V151M{cx:g} 154H{edge:g}M{edge+2:g} 160H179M{cx+EVA_SIDE+1.4:g} {cy:g}H179M176 160V{cy:g}"/>
<text x="{(edge+cx)/2:g}" y="152" class="label" text-anchor="middle">{right-x:.2f}</text>
<text x="179" y="{(160+cy)/2+1:g}" class="label">{y:.2f}</text>
<text x="43" y="192" class="sm">USB-C</text>
<text x="18" y="232">十字为泡棉中心，距右边 {right-x:.2f} mm、P2 侧长边 {y:.2f} mm。虚线圆为扣头投影。</text>
<text x="18" y="241">泡棉中心比扣头中心向左偏 {IPEX_X-EVA_X:.2f} mm，避开右侧压线套。贴好取下纸样。</text>
<rect x="18" y="251" width="174" height="29" rx="2" fill="#edf6f6"/>
<text x="23" y="261" class="label">先量净隙，再选厚度</text>
<text x="23" y="269">模型净隙 {EVA_GAP:.2f} mm，含胶厚 {EVA_FREE:.2f} mm，压缩 {EVA_SQUEEZE:.2f} mm。实物扣头可能不同。</text>
<text x="23" y="276">先试合再焊接。若上板翘起、扣头歪斜或压到线缆，请改用更薄的泡棉。</text>
</svg>
"""


if __name__ == '__main__':
    (ASSEMBLY / 'EVA-fit.svg').write_text(sheet(), encoding='utf-8')
