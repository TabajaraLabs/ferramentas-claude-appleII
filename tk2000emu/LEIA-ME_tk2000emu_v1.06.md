# tk2000emu – LEIA-ME v1.06

Emulador de TK2000 (base: FBLabs 2024, Fábio Belavenuto, GPL) com Disk II, 128K experimental e versão headless (`tk2000cli`) para testes automatizados. Créditos ao Fábio.

## Novidades na v1.06 (opções do tk2000cli)

- `--watch ADDR`: imprime cada mudança do byte de RAM e o PC que o alterou.
- `--cout-s`: imprime `[chr@PC S=xx]` por caractere enviado ao COUT (e `[CTL ..]` para controles).
- `--log-at ADDR` (repetível): imprime A/X/Y/S e o topo da pilha a cada passagem.
- `--zp-diff`: diferenças da página zero ao redor de cada chamada MLI do ProDOS.
- `--mli-log`: log das chamadas MLI (agora com `z48=`).
- `--mli-ring`: despeja o histórico de PCs no primeiro retorno do MLI.
- `--ring`/`--ring-at`: buffer de 262144 PCs, ROM resumida como `[ROM a..b]`.
- Escritas em `$C080–$C08F` são ignoradas (não há cartão de linguagem no TK2000).

- `--rec-cmd HEX`: após uma chamada MLI com esse comando, registra os PCs (primeira ocorrência de cada) e as transições ROM/RAM.
- `--watch` agora lê a RAM direta (não depende do modo ROM/RAM).

- `--type` agora digita símbolos com SHIFT: `! " # $ % & ' ( ) * + - = ; ^ @ /`.

## Correções no emulador (v1.06)

- CPU: `ROL abs` calculava o carry de saída errado (sempre 0).
- Disk II: gravação contínua posiciona os nibbles em sequência (antes, o jitter de ciclos corrompia os setores gravados por ProDOS).

## Opções existentes

`--run-ms`, `--run-until` (pouco confiável), `--type`, `--peek`, `--poke`, `--regs`, `--screen`, `--dump-ram`, `--reset`, `--disk-rom`, `--disk1/--disk2`, `--ram128`, `--trace`.

## Uso típico (ProDOS)

`tk2000cli --mli-log --disk-rom P5.bin --disk1 imagem.po --run-ms 75000 --type "CAT\r" --run-ms 50000`

O boot leva ~50 s de tempo emulado; digite só depois de ~70 s.

## Observações

- A ROM do TK2000 e a ROM P5 da interface não são distribuídas com o projeto.
- Gravação em disco via DOS real e modelo 128K ainda sem teste em hardware.
