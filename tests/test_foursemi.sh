#!/bin/bash
set -eu
pal=${1:?Pass a patched PAL checkout}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Keep the monitor logic intact, substituting test files and stub HAL headers.
sed -e '/^#include "/{ /FourSemiMonitor.h/!d; }' \
    -e '/^#include <cutils\//d' -e '/^#include <tinyalsa\//d' \
    -e 's|/sys/class/power_supply/battery/||g' \
    -e 's|/mnt/vendor/persist/audio/||g' \
    "$pal/device/src/FourSemiMonitor.cpp" > "$tmp/FourSemiMonitor.cpp"
printf '3900000\n' > "$tmp/voltage_now"
printf '270\n' > "$tmp/temp"
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pthread -I"$tmp" -I"$pal/device/inc" \
    "$(dirname "$0")/foursemi_host.cpp" -o "$tmp/monitor"
(cd "$tmp" && ./monitor)
