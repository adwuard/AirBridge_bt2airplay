#!/bin/bash
# Build only. This script never runs esptool, opens serial or requests a license.
set -euo pipefail
cd "$(dirname "$0")/../.."
root="$PWD"
sdk="$HOME/Documents/Tuya/TuyaOpen/platform/ESP32"
if [[ -z "${IDF_PATH:-}" && -d "$sdk/esp-idf" ]]; then
    export IDF_PATH="$sdk/esp-idf" IDF_TOOLS_PATH="$sdk/.espressif"
    export IDF_PYTHON_ENV_PATH="$IDF_TOOLS_PATH/python_env/idf5.4_py3.12_env"
    export PATH="$IDF_PYTHON_ENV_PATH/bin:$IDF_TOOLS_PATH/tools/xtensa-esp-elf/esp-14.2.0_20241119/xtensa-esp-elf/bin:$PATH"
    export ESP_ROM_ELF_DIR="$IDF_TOOLS_PATH/tools/esp-rom-elfs/20241011"
    export ESP_IDF_VERSION=5.4
    # This installation is shared with another product. Use clean v5.4
    # component sources from Git, without changing any of its working files.
    tls="$root/.work/tuya/mbedtls"
    if [[ ! -e "$tls/mbedtls/library/ssl_tls.c" ]]; then
        mkdir -p "$root/.work/tuya"
        tmp=$(mktemp -d "$root/.work/tuya/tls.XXXXXX")
        git -C "$IDF_PATH" archive v5.4:components/mbedtls | tar -xf - -C "$tmp"
        commit=$(git -C "$IDF_PATH" rev-parse v5.4:components/mbedtls/mbedtls)
        git -C "$IDF_PATH/components/mbedtls/mbedtls" archive "$commit" | tar -xf - -C "$tmp/mbedtls"
        mv "$tmp" "$tls"
    fi
    export AB_IDF_MBEDTLS="$tls"
fi
: "${IDF_PATH:?Activate ESP-IDF v5.4 first}"
if ! grep -q 'set(IDF_VERSION_MAJOR 5)' "$IDF_PATH/tools/cmake/version.cmake" ||
   ! grep -q 'set(IDF_VERSION_MINOR 4)' "$IDF_PATH/tools/cmake/version.cmake"; then
    echo 'Select the ESP-IDF 5.4 toolchain for the Tuya target' >&2
    exit 1
fi
if [[ -e standalone/managed_components/espressif__mdns/CMakeLists.txt ]]; then
    export IDF_COMPONENT_MANAGER=0
fi
export IDF_TARGET=esp32 PYTHONDONTWRITEBYTECODE=1 CCACHE_DISABLE=1
cd tuya/firmware
# A prior diagnostic session can leave its switch cached in this build tree.
python "$IDF_PATH/tools/idf.py" -DAB_SETUP_DIAG=OFF build
