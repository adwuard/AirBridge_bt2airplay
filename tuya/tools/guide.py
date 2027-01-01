"""Build the self-contained Chinese AB04 user guide with Pandoc."""
from pathlib import Path
import re
import subprocess

base = Path(__file__).resolve().parents[1]
source = (base / "GUIDE.md").read_text()
source = source[source.index("手机通过蓝牙把声音"):]

# Keep the guide portable outside the source tree.
source = re.sub(r"(?<!!)\[([^\]]+)\]\((?!#)[^)]*\)",r"\1",source)
source = source.replace("<details>", "<details open>")
source = source.replace("### 第一次用，先听左右声道","## 快速上手")
markup = subprocess.check_output(
    ["pandoc","-f","gfm","-t","html5","--wrap=none"], input=source, text=True, cwd=base)
from base64 import b64encode
def embed(match):
    path = base / match[1]
    return 'src="data:image/png;base64,' + b64encode(path.read_bytes()).decode() + '"'

markup = re.sub(r'src="(panel/src/art/[^"]+\.png)"', embed, markup)
chapters = re.findall(r'<h2 id="([^"]+)">([^<]+)</h2>',markup)
assert len(chapters)==8
nav = "".join(f'<a href="#{i}">{title}</a>' for i,title in chapters)
html = """<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>AirBridge AB04 使用指南</title>
<style>
*{box-sizing:border-box}body{margin:0;color:#1b2538;background:#f7f8fa;font:16px/1.8 -apple-system,"PingFang SC",sans-serif}
main{width:min(100%,860px);padding:28px clamp(16px,5vw,48px) 66px;margin:auto;background:white}
header{padding:24px 0;border-bottom:2px solid #25334e}header span,a{color:#3057bc}h1{font-size:clamp(25px,5vw,40px);margin:2px 0;letter-spacing:-.03em}
nav{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:7px;margin:20px 0}
nav a{background:#edf3ff;padding:7px 12px;border-radius:6px;text-decoration:none;font-size:14px}a:hover{text-decoration:underline}
h2{padding-top:22px;margin-top:34px;border-top:1px solid #cad2de}h3{margin:26px 0 8px}
table{font-size:14px;border-collapse:collapse;width:100%;table-layout:fixed}td,th{padding:10px 8px;border-bottom:1px solid #dae1ec;text-align:left;overflow-wrap:anywhere}
th{background:#edf2f9}img{display:block;max-width:min(100%,435px);height:auto;margin:auto}td img{width:100%;border-radius:5px}
blockquote,details{padding:8px 15px;margin:18px 0;background:#f2f6ff;border-left:3px solid #4c68c2}summary{cursor:pointer}
li{margin:8px 0}ol,ul{padding-left:1.6em}code{font: .93em monospace}footer{margin-top:32px}
@media(max-width:520px){td,th{font-size:13px;padding:7px 4px}body{font-size:15px}}
@media print{main{width:100%;padding:0}body{font-size:11pt;background:white}h2{break-before:page}h2,h3{break-after:avoid}img,tr,blockquote{break-inside:avoid}nav,footer{display:none}td,th{font-size:10pt}}
</style><main id="top"><header><span>AIRBRIDGE　/　AB04</span><h1>双声道音频桥使用指南</h1>涂鸦版 · 固件 0.4.0 · 面板 0.4.x</header>
<nav>""" + nav + "</nav>" + markup + '<footer><a href="#top">回到目录 ↑</a></footer></main></html>'
assert html.count('src="data:image/png;')>=13
assert not set(re.findall('href="#([^"]+)"',html))-set(re.findall('id="([^"]+)"',html))
out = base.parent / "outputs" / "AirBridge-AB04-Guide.html"
out.parent.mkdir(exist_ok=True)
out.write_text(html)
print(out)
