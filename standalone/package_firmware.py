"""Build a portable firmware bundle and a matching source archive, without secrets."""
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parent
build = root / "build"
out = root.parent / "outputs"
out.mkdir(exist_ok=True)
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
with ZipFile(out / "AirBridge-Direct-ESP32.zip", "w", ZIP_DEFLATED) as z:
    sums = []
    for name in ["flash_args"] + [line.split()[1] for line in layout]:
        data = (build / name).read_bytes()
        sums.append(sha256(data).hexdigest() + "  " + name + "\n")
        z.writestr(name, data)
    z.writestr("SHA256SUMS", "".join(sums))
    for name in ("NOTICE", "README.md", "OFL-1.1.txt"):
        z.write(root / name, name)
with ZipFile(out / "AirBridge-Source.zip", "w", ZIP_DEFLATED) as z:
    sources = ["CMakeLists.txt", "README.md", "NOTICE", "OFL-1.1.txt", "dependencies.lock",
               "partitions.csv", "sdkconfig.defaults", "package_firmware.py"]
    folders = {
        "main": """CMakeLists.txt idf_component.yml main.c direct.h settings.c settings.h
            index.html panel.c buffer.c buffer.h source.c sbc_format.h pair_alac.h raop.c raop.h
            analytics.c analytics.h qos.h bt_devices.c bt_devices.h face.h controls.c controls.h
            oled.c status_led.c status_led.h channels.raw tone.raw""",
        "tests": """analytics_test.c bt_devices_test.c bt_fake.h buffer_test.c controls_test.c
            esp_random.h host.c nvs.h panel.js settings_test.c test_direct.py udp_test.h""",
        "ui-tools": "console.py face.py tone.py",
    }
    for folder, names in folders.items():
        sources.extend(f"{folder}/{name}" for name in names.split())
    for name in sources:
        if (root / name).is_symlink() or not (root / name).is_file():
            raise ValueError(name)
        z.write(root / name, "standalone/" + name)
