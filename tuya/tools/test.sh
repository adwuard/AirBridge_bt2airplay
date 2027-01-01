#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
mkdir -p .work/tuya
api=.work/tuya/tuyaopen-core/third_party/cJSON
cc -std=gnu11 -Wall -Wextra -Werror -Istandalone/main -Istandalone/tests -Ituya/firmware/main -I"$api" \
  tuya/firmware/main/dp.c standalone/main/analytics.c tuya/tests/host.c "$api/cJSON.c" -o .work/tuya/dispatch
cc -std=c11 -Wall -Wextra -Werror -DAIRBRIDGE_TUYA -DAB_BT_TEST -Istandalone/main -Istandalone/tests \
  standalone/main/bt_devices.c standalone/tests/bt_devices_test.c -o .work/tuya/bt-test
.work/tuya/bt-test
cc -std=c11 -O2 -Wall -Wextra -Werror -Istandalone/main \
  standalone/main/buffer.c standalone/tests/buffer_test.c -o .work/tuya/test-buffer
.work/tuya/test-buffer
cc -std=c11 -O2 -Wall -Wextra -Werror -Istandalone/main \
  standalone/main/analytics.c standalone/tests/analytics_test.c -o .work/tuya/test-analytics
.work/tuya/test-analytics
node tuya/tests/integration.cjs .work/tuya/dispatch
cc -std=c11 -Wall -Wextra -Werror -DAIRBRIDGE_TUYA -Istandalone/main \
  standalone/main/controls.c standalone/tests/controls_test.c -o .work/tuya/test-oled
.work/tuya/test-oled >/dev/null
node tuya/tools/screens.cjs
