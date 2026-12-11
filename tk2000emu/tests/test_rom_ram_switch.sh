#!/bin/bash
# Regression test: the TK-2000 II manual routine copies ROM ($C100-$FFFF) to RAM using $C05B/$C05A.
# Uso: tk2000emu/tests/test_rom_ram_switch.sh  (precisa de tk2000cli no PATH: source env.sh)
set -e
HERE="$(cd "$(dirname "$0")/.." && pwd)"
CLI="$(command -v tk2000cli || echo "$HERE/headless/tk2000cli")"
RAMF="$(mktemp)"
code="AD 00 C1 8E 5B C0 8D 00 C1 8E 5A C0 EE 01 62 EE 07 62 D0 EC EE 02 62 EE 08 62 D0 E4 60"
a=$((0x6200)); pokes=(); for b in $code; do pokes+=(--poke $(printf '%X' $a) $b); a=$((a+1)); done
$CLI --run-until ">" 3000 "${pokes[@]}" --type "CALL 25088\r" --run-ms 1500 --dump-ram "$RAMF" > /dev/null
python3 - "$HERE/src/Rom.cpp" "$RAMF" <<'P'
import re,sys
t=open(sys.argv[1],'rb').read().decode('latin1'); b=t[t.index('romImage[16384]'):]
rom=bytes(int(v,16) for v in re.findall(r'0x([0-9A-Fa-f]{2})',b)[:16384])
ram=open(sys.argv[2],'rb').read()
ok=ram[0xC100:0x10000]==rom[0x100:0x4000]
print('PASS' if ok else 'FAIL','- ROM->RAM copy through $C05B/$C05A')
sys.exit(0 if ok else 1)
P
