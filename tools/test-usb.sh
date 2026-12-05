#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tusb=managed_components/espressif__tinyusb/src
if [[ ! -d "$tusb" ]]; then
    echo '请先构建固件以下载锁定的 TinyUSB 依赖。' >&2
    exit 1
fi
mkdir -p build-host
flags=(-g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -ffunction-sections -fdata-sections)
"${CC:-cc}" -std=c11 "${flags[@]}" -Itests/stubs -I"$tusb" \
    -c tests/usb_driver.c -o build-host/usb_driver.o
"${CC:-cc}" -std=c11 "${flags[@]}" -Itests/stubs -I"$tusb" \
    -c main/usb_descriptors.c -o build-host/usb_descriptors.o
if [[ $(uname) == Darwin ]]; then
    gc=(-Wl,-dead_strip)
else
    gc=(-Wl,--gc-sections)
fi
"${CXX:-c++}" -std=c++17 "${flags[@]}" "${gc[@]}" tests/usb_test.cpp \
    build-host/{usb_driver,usb_descriptors}.o -o build-host/usb_test
build-host/usb_test
