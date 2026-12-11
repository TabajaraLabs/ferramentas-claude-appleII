#!/bin/bash
# Boot do CB2k.dsk pela Disk II emulada (ROM P5 341-0027, slot 1). Uso: test_disk_boot.sh <P5.bin> <CB2k.dsk>
TK="$(command -v tk2000cli || echo "$(cd "$(dirname "$0")/../headless" && pwd)/tk2000cli")"
OUT=$("$TK" --disk-rom "$1" --disk1 "$2" --run-ms 4000)
echo "$OUT" | grep -q "BOOT1" && echo PASS || { echo FAIL; echo "$OUT"; exit 1; }
