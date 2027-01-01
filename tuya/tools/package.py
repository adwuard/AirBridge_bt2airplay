"""Create a development archive from explicit sources, never from a flash dump."""
from hashlib import sha256
from pathlib import Path
import json
import os
import re
import stat
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

root = Path(__file__).resolve().parents[2]
panel = root / "tuya/panel"
version = json.loads((panel / "package.json").read_text())["version"]
if not re.fullmatch(r"[0-9]+[.][0-9]+[.][0-9]+", version) or version != json.loads((panel / "project.tuya.json").read_text())["appVersion"]:
    raise ValueError("Check panel version and project.tuya.json appVersion")
out = root / "outputs" / f"AirBridge-Tuya-{version}.zip"
out.parent.mkdir(exist_ok=True)
entries = {}


def include(directory, names, destination=None):
    for name in names.split():
        path = root / directory / name
        target = str(Path(destination or directory) / name)
        if not path.is_file() or path.is_symlink() or target in entries:
            raise ValueError(path)
        entries[target] = path


include("tuya", "README.md IDE.md GUIDE.md PROTOCOL.md dps.json .tuyaopen/project.json .tuyaopen/architecture.json "
        ".vscode/settings.json .vscode/tasks.json")
include("tuya/tools", "bootstrap.sh build.sh test.sh ide-preview.cjs package.py screens.cjs guide.py provision.py")
include("tuya/tests", "host.c integration.cjs screens.c test_provision.py")
include("tuya/firmware", "CMakeLists.txt sdkconfig.defaults partitions.csv compat.cmake")
include("tuya/firmware/main", "CMakeLists.txt idf_component.yml binding.h bridge.h cloud.c dp.c setup_diag.h")
include("tuya/firmware/port", "CMakeLists.txt ab_ble.c")
include("tuya/firmware/build", "airbridge_tuya.bin bootloader/bootloader.bin "
        "partition_table/partition-table.bin flash_args", "tuya/images")
include("standalone", "NOTICE OFL-1.1.txt")
include("standalone/ui-tools", "console.py")
include("standalone/main", "main.c settings.c controls.c oled.c status_led.c buffer.c source.c "
        "raop.c panel.c bt_devices.c bt_devices.h settings.h controls.h status_led.h "
        "buffer.h sbc_format.h pair_alac.h qos.h analytics.c analytics.h raop.h direct.h face.h channels.raw")
include("standalone/tests", "bt_devices_test.c bt_fake.h nvs.h controls_test.c buffer_test.c analytics_test.c")
include("tuya/panel", ".gitignore .npmrc README.md package.json package-lock.json project.tuya.json "
        "ray.config.ts tsconfig.json preview.html")
include("tuya/panel/src", "app.tsx app.config.ts app.less global.config.ts routes.config.ts "
        "devices/bridge.ts devices/schema.ts pages/home/index.tsx pages/home/index.config.ts "
        "i18n.ts guide.ts pages/home/controls.tsx pages/home/charts.tsx pages/home/quality.tsx "
        "pages/home/manual.tsx art/index.ts art/image.d.ts")
include("tuya/panel/tests", "bridge.test.cjs page.test.cjs")
include("tuya/panel/tools", "mock.cjs preview.cjs compile.cjs check-build.cjs bundle.cjs")
dist = "tuya/panel/dist/tuya"
include(dist, "app.json app.css app.js pages/home/index.js pages/home/index.json pages/home/index.css art/index.js")
art = "tuya/panel/src/art"
for stem in ("device front rear grid speaker air back book box bt check chev close next pause phone play plus "
             "prev radio redo ring sliders stop swap wifi oled_setup oled_online oled_rejoin oled_license "
             "oled_ready oled_pairing oled_connected oled_streaming oled_qos oled_session oled_delay").split():
    include(art, stem + ".png")
    assets = list((root / dist / "_assets").glob(stem + "-*.png"))
    if len(assets) != 1 or assets[0].read_bytes() != entries[art + "/" + stem + ".png"].read_bytes():
        raise ValueError(f"Rebuild panel to include current illustration {stem}")
    include(dist + "/_assets", assets[0].name)
for chunk in sorted((root / dist).glob("chunk-*.js")):
    include(dist, chunk.name)
for name,path in entries.items():
    if name.startswith(dist + "/") and name.endswith(".js") and b"sourceMappingURL=data:" in path.read_bytes():
        raise ValueError(f"IDE debug output found in {name}. Use the production Ray build.")

vendor = ".work/tuya/tuyaopen-core/third_party/"
for lib in ("cJSON", "coreHTTP", "coreMQTT", "backoffAlgorithm"):
    include(vendor + lib, "LICENSE", "notices/" + lib)
include(vendor + "coreHTTP/source/dependency/3rdparty/llhttp", "LICENSE LICENSE-MIT", "notices/llhttp")
for lib in ("react", "react-dom", "scheduler"):
    include("tuya/panel/node_modules/" + lib, "LICENSE", "notices/" + lib)
idf = os.environ.get("IDF_PATH") or Path.home() / "Documents/Tuya/TuyaOpen/platform/ESP32/esp-idf"
include(idf, "LICENSE", "notices/esp-idf")

# Keep the IDE's PID and miniapp binding on the developer's machine. Only
# export panel build metadata, even if the IDE adds private settings later.
manifest = "tuya/panel/project.tuya.json"
project = json.loads(entries[manifest].read_text(encoding="utf-8"))
bindings = [project[k].encode() for k in ("appid", "projectId") if project.get(k)]
public = {key: project[key] for key in (
    "name", "projectname", "description", "type", "appVersion", "devMode",
    "compileType", "baseversion", "publicRoot", "miniprogramRoot", "i18n", "dependencies"
)}
public.update(appid="", projectId="")
manifest_bytes = (json.dumps(public, ensure_ascii=False, indent=2) + "\n").encode()
if len(json.loads(entries["tuya/dps.json"].read_text())) != 14:
    raise ValueError("Missing DP definitions")
if entries["tuya/images/airbridge_tuya.bin"].stat().st_size > 0x300000:
    raise ValueError("Application does not fit")
if b"ABdiag phase=" in entries["tuya/images/airbridge_tuya.bin"].read_bytes():
    raise ValueError("Do not package the UART diagnostic image. Rebuild with -DAB_SETUP_DIAG=OFF.")
sums = []
temporary = out.with_suffix(".zip.part")
with ZipFile(temporary, "w", compression=ZIP_DEFLATED) as z:
    for name, path in sorted(entries.items()):
        data = manifest_bytes if name == manifest else path.read_bytes()
        # Reject stale/bound Ray output rather than editing compiled JavaScript.
        if any(value in data or value in name.encode() for value in bindings):
            raise ValueError(f"Workspace binding found in {name}. Rebuild without embedded IDs.")
        # TLS libraries contain standalone PEM parser labels, without payloads.
        if (re.search(rb"-----BEGIN [A-Z ]*PRIVATE KEY-----\s+[A-Za-z0-9+/]{16}", data)
                or re.search(rb"_authToken=[a-zA-Z0-9_-]{6}", data)
                or re.search(rb"\buuid[A-Za-z0-9]{16}\b", data)
                or re.search(rb"""(?i)\b(?:authKey|appSecret|accessToken|privateKey|serviceKey)["']?\s*[:=]\s*["'][^"']{8,}["']""", data)
                or (str(Path.home()) + "/").encode() in data):
            raise ValueError(f"Review private data or local paths in {name}")
        sums.append(f"{sha256(data).hexdigest()}  {name}\n")
        # Archive the exact bytes checked and hashed above, preserving mode bits.
        z.writestr(ZipInfo.from_file(path, name), data, compress_type=ZIP_DEFLATED)
    z.writestr("tuya/panel/cdn/", b"")
    link = ZipInfo("tuya/source/miniapp")
    link.create_system = 3
    link.external_attr = (stat.S_IFLNK | 0o777) << 16
    z.writestr(link, "../panel")
    z.writestr("SHA256SUMS", "".join(sums))
with ZipFile(temporary) as z:
    assert not z.testzip()
    for line in z.read("SHA256SUMS").decode().splitlines():
        digest, name = line.split("  ", 1)
        assert digest == sha256(z.read(name)).hexdigest()
temporary.replace(out)
print(out, out.stat().st_size, "bytes", len(sums), "files verified")
