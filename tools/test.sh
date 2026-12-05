#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build-host
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -g \
    -fsanitize=address,undefined -fno-omit-frame-pointer \
    -Icomponents/usbptt_core/include tests/core_test.cpp \
    components/usbptt_core/{control,audio,meter,voice}.cpp -o build-host/core_test
build-host/core_test build-host
