"""Provision AirBridge on a local USB port. No key files, CLI secrets or network."""
import argparse
from contextlib import redirect_stdout, redirect_stderr
import getpass
import hmac
import io
import re
import sys
import time
import warnings

import esptool
from esp_idf_nvs_partition_gen import nvs_partition_gen as nvs
import serial

KEYS, SIZE = 0x310000, 0x6000
CLOUD, CLOUD_SIZE = 0x316000, 0x20000
# Exact AirBridge layout including NVS, PHY, factory, ab_keys and ab_cloud.
TABLE_SHA256 = "36bf19045de06a99f163a668c370899deb4d0438b0404048eb71fc834cc1f003"


class Refused(Exception):
    pass


def image(pid, uuid, key):
    for value, pattern, label in [(pid, r"[A-Za-z0-9]{16}", "PID"),
                                  (uuid, r"[A-Za-z0-9]{16}(?:[A-Za-z0-9]{4})?", "UUID"),
                                  (key, r"[A-Za-z0-9]{32}", "AuthKey")]:
        if not re.fullmatch(pattern, value):
            raise Refused(label + " 格式不符。")
    buf = io.BytesIO()
    # The IDF generator reserves one 4 KiB page on close.
    with nvs.nvs_open(buf, SIZE - 4096, nvs.Page.VERSION2) as partition:
        nvs.write_entry(partition, "tuya", "namespace", "", "")
        for name, value in (("pid", pid), ("uuid", uuid), ("authkey", key)):
            nvs.write_entry(partition, name, "data", "string", value)
    data = buf.getvalue()
    if len(data) != SIZE:
        raise Refused("授权分区大小不匹配。")
    return data


def read_data(chip, addr, size):
    data = esptool.read_flash(chip, addr, size, no_progress=True)
    if not data or len(data) != size:
        raise Refused("未读到完整分区。")
    return data


def check_board(chip):
    from hashlib import sha256
    if sha256(read_data(chip, 0x8000, 0xc00)).hexdigest() != TABLE_SHA256:
        raise Refused("分区表不匹配，请先刷入 AirBridge 涂鸦版。")
    header = read_data(chip, 0x10000, 112)
    if (header[0] != 0xe9 or header[32:36] != bytes.fromhex("3254cdab") or
            header[80:112].split(b"\0")[0] != b"airbridge_tuya"):
        raise Refused("当前应用不是 AirBridge 涂鸦版。")


def unused(data):
    # ESP-IDF can initialize page 0 even before the first key is written.
    return data == b"\xff" * SIZE or (data[:4] == b"\xfe\xff\xff\xff" and
                                     data[32:] == b"\xff" * (SIZE - 32))


def provision(chip, payload, replace=False):
    if len(payload) != SIZE:
        raise Refused("分区大小不匹配。")
    current = read_data(chip, KEYS, SIZE)
    if hmac.compare_digest(payload, current):
        return False
    if not unused(current) and not replace:
        raise Refused("已有其他授权，未覆盖。")
    # A different identity must never inherit a previous device's cloud state.
    if read_data(chip, CLOUD, CLOUD_SIZE) != b"\xff" * CLOUD_SIZE:
        raise Refused("涂鸦数据区已有数据。请先确认旧设备已解绑并单独清理 ab_cloud。")
    with redirect_stdout(io.StringIO()), redirect_stderr(io.StringIO()):
        esptool.write_flash(chip, [(KEYS, payload)], compress=True, no_progress=True)
    if not hmac.compare_digest(read_data(chip, KEYS, SIZE), payload):
        raise Refused("授权写入后回读校验失败。")
    return True


def observe(port, duration=18):
    # Never mirror raw UART traffic to the screen or a logfile.
    known = (b"AirBridge boot:", b"AirBridge Tuya: missing", b"Ready: internal heap",
             b"Tuya BLE netcfg ready", b"AirBridge: BLE advertising started",
             b"Tuya startup failed", b"Tuya BLE netcfg failed", b"Wi-Fi link ready",
             b"Restoring Tuya station", b"Guru Meditation", b"assert failed",
             b"Rebooting...", b"ESP_ERROR_CHECK failed", b"abort()")
    seen = []
    end = time.monotonic() + duration
    while time.monotonic() < end:
        line = port.readline()
        for flag in known:
            if flag in line:
                print(flag.decode(), flush=True)
                seen.append(flag)
    if (seen.count(known[0]) != 1 or any(x not in seen for x in known[2:5]) or
            any(x in seen for x in known[5:]) or known[1] in seen):
        raise Refused("未确认稳定待配网。不要重复写入，请先检查启动状态。")
    print("已确认设备在广播并等待 BLE 配网。")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="USB serial port")
    parser.add_argument("--mac", required=True, help="expected base MAC, 12 hexadecimal digits")
    parser.add_argument("--replace", action="store_true", help="allow replacement only with empty ab_cloud")
    parser.add_argument("--check-setup", action="store_true", help="verify BLE setup after restart")
    args = parser.parse_args()
    if not re.fullmatch(r"[a-fA-F0-9]{12}", args.mac) or not args.port.startswith("/dev/"):
        parser.error("请指定本地 /dev/ 串口和 12 位板载 MAC。")
    if not sys.stdin.isatty() or not esptool.__version__.startswith("5."):
        raise Refused("请在本地交互终端运行，使用 esptool 5.x。")
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        pid = getpass.getpass("PID (hidden): ")
        uuid = getpass.getpass("UUID (hidden): ")
        key = getpass.getpass("AuthKey (hidden): ")
    payload = image(pid, uuid, key)
    del pid, uuid, key
    port = serial.Serial(port=None, baudrate=115200, timeout=0.25, exclusive=True)
    port.dtr = port.rts = False
    port.port = args.port
    with port:
        rom = esptool.ESP32ROM(port)
        rom.connect()
        try:
            if bytes(rom.read_mac()) != bytes.fromhex(args.mac):
                raise Refused("开发板 MAC 不匹配。")
            if rom.get_secure_boot_enabled() or rom.get_flash_encryption_enabled():
                raise Refused("本工具只用于未启用安全启动或 Flash 加密的开发板。")
            chip = esptool.run_stub(rom)
            chip.change_baud(230400)
            esptool.attach_flash(chip)
            check_board(chip)
            changed = provision(chip, payload, args.replace)
            print("授权已写入，回读一致。" if changed else "授权相同，跳过写入。", flush=True)
        finally:
            port.baudrate = 115200
            port.timeout = 0.25
            port.dtr = False
            port.rts = True
            time.sleep(0.15)
            port.reset_input_buffer()
            port.rts = False
        if args.check_setup:
            observe(port)


if __name__ == "__main__":
    try:
        main()
    except Refused as exc:
        sys.exit(str(exc))
    except (KeyboardInterrupt, EOFError, getpass.GetPassWarning):
        sys.exit("操作中断。")
    except Exception as exc:
        sys.exit("串口或工具异常（" + type(exc).__name__ + "）。请检查连接及依赖后核对状态。")
