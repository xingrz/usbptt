#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if ! command -v idf.py >/dev/null; then
    echo '请先加载 ESP-IDF 6.1.1 环境：source <esp-idf>/export.sh' >&2
    exit 1
fi
idf.py merge-bin -o usbptt-firmware.bin "$@"
