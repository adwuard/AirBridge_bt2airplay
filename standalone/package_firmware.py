"""Build a portable firmware bundle and a matching source archive, without secrets."""
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parent
build = root / "build"
layout = ["0x1000 bootloader/bootloader.bin", "0x8000 partition_table/partition-table.bin",
          "0x10000 airbridge_direct.bin"]
assert (build / "flash_args").read_text().splitlines()[1:] == layout
config = (root / "sdkconfig").read_text().splitlines()
for flag in ['CONFIG_IDF_TARGET="esp32"', 'CONFIG_SPIRAM=y', 'CONFIG_BT_CLASSIC_ENABLED=y',
             'CONFIG_ESP_COEX_SW_COEXIST_ENABLE=y', 'CONFIG_ESP_WIFI_TASK_PINNED_TO_CORE_0=y',
             'CONFIG_BTDM_CTRL_PINNED_TO_CORE_1=y', 'CONFIG_BT_BLUEDROID_PINNED_TO_CORE_1=y',
               'CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP=y', 'CONFIG_ESP_WIFI_STATIC_TX_BUFFER=y',
               'CONFIG_ESP_WIFI_STATIC_TX_BUFFER_NUM=16', 'CONFIG_ESP_WIFI_CACHE_TX_BUFFER_NUM=24',
             'CONFIG_BT_A2DP_ENABLE=y', 'CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y']:
    if flag not in config:
        raise SystemExit("Missing firmware setting " + flag)
with ZipFile(root / "AirBridge-Direct-ESP32.zip", "w", ZIP_DEFLATED) as z:
    sums = []
    for name in ["flash_args"] + [line.split()[1] for line in layout]:
        data = (build / name).read_bytes()
        sums.append(sha256(data).hexdigest() + "  " + name + "\n")
        z.writestr(name, data)
    z.writestr("SHA256SUMS", "".join(sums))
    for name in ("NOTICE", "README.md", "OFL-1.1.txt"):
        z.write(root / name, name)
with ZipFile(root / "AirBridge-Source.zip", "w", ZIP_DEFLATED) as z:
    sources = ["CMakeLists.txt", "README.md", "NOTICE", "OFL-1.1.txt", "dependencies.lock",
               "partitions.csv", "sdkconfig.defaults", "package_firmware.py"]
    for folder in ("main", "tests", "ui-tools"):
        sources.extend(str(p.relative_to(root)) for p in sorted((root/folder).glob("*")) if p.is_file())
    for name in sources:
        z.write(root / name, "standalone/" + name)
    z.write(root.parent / "test_direct.py", "test_direct.py")
