#!/usr/bin/env bash
# Teste automatico: monta soma.s, roda no Bobbin e confere o resultado pelo codigo de saida.
# Uso (na raiz do repositorio):  source ./env.sh && examples/teste_soma.sh
set -e
a2asm examples/soma.s 6000 >/dev/null
printf 'CALL 24576\n' | bobbin -m enhanced --simple --turbo -q \
  --load examples/soma.bin --load-at 0x6000 \
  --trap-success 0x600F --trap-failure 0x600C --max-runtime 5 >/dev/null
echo "PASSOU: soma.s calcula \$12 + \$30 = \$42"
