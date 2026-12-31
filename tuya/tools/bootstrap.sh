#!/bin/sh
# Fetch the IoT-only dependencies recorded by the upstream git tree.
set -eu
cd "$(dirname "$0")/../.."
core=.work/tuya/tuyaopen-core
rev=08669e39a318510fe83d7811adfab321a9f94362
if [ ! -d "$core/.git" ]; then
    mkdir -p "$core"
    git -C "$core" init
    git -C "$core" remote add origin https://github.com/tuya/TuyaOpen-Core.git
fi
if ! git -C "$core" rev-parse --verify HEAD >/dev/null 2>&1; then
    git -C "$core" fetch --depth=1 origin "$rev"
    git -C "$core" checkout --detach "$rev"
fi
if [ "$(git -C "$core" rev-parse HEAD)" != "$rev" ]; then
    echo "Expected TuyaOpen Core $rev. Existing checkout kept intact." >&2
    exit 1
fi
git -C "$core" submodule update --init --depth 1 --jobs 4 third_party/cJSON third_party/coreHTTP third_party/coreMQTT third_party/backoffAlgorithm
git -C "$core/third_party/coreHTTP" submodule update --init --depth 1 source/dependency/3rdparty/llhttp
echo "TuyaOpen Core $rev"
