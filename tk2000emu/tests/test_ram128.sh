#!/bin/bash
# Teste da expansao 128K (experimental): escreve $4D em $E000 do bloco 0, le de volta nos blocos 1, 0 e com a ROM
TK="$(command -v tk2000cli || echo "$(cd "$(dirname "$0")/../headless" && pwd)/tk2000cli")"
code=(173 131 192 173 131 192 169 77 141 0 224 173 133 192 173 0 224 141 64 3 173 132 192 173 0 224 141 65 3 173 130 192 173 0 224 141 66 3 96)
pokes=(); i=768
for b in "${code[@]}"; do pokes+=(--poke $(printf %04X $i) $(printf %X $b)); i=$((i+1)); done
OUT=$("$TK" --run-until ">" 3000 --ram128 "${pokes[@]}" --type "CALL 768\r" --run-ms 3000 --peek 0340 3 | tail -2)
echo "$OUT"
echo "$OUT" | grep -q "0340: 00 4D" && echo PASS || { echo FAIL; exit 1; }
