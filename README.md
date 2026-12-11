# a2-6502-tools

**PT** · [EN abaixo](#english)

Kit de ferramentas de linha de comando para desenvolver e analisar software de **Apple II / II+ / IIe** e micros parentes (TK2000, MPF-II), pensado para rodar **sem tela e sem interação**: tudo devolve texto, o que facilita automação, testes e uso com assistentes de IA (menos tokens, resultados reproduzíveis).

> **🔎 Procura-se a ROM ORIGINAL do MPF-II (Microprofessor II, Multitech).**
> Ela é a referência correta para analisar o TK2000, mas ainda não temos um dump confiável. Se você tem a ROM ou pode lê-la de uma máquina, envie para **alexandre.tabajara@gmail.com**.
> *Wanted: the ORIGINAL MPF-II (Microprofessor II) ROM dump. Please send it to alexandre.tabajara@gmail.com.*

> **Guia completo, com exemplos testados: [docs/GUIA_DE_USO.md](docs/GUIA_DE_USO.md)**

## O que tem

| Comando | Função |
|---|---|
| `setup.sh` | Baixa e compila em `./tools`: **cc65** (ca65, ld65, da65, cl65), **Bobbin** (emulador Apple II+/IIe via terminal), **Cadius** e **AppleCommander** (imagens ProDOS/DOS 3.3), **Merlin32** |
| `a2asm fonte.s [ORG]` | Monta um fonte ca65 em binário cru (`.bin`, `.lst`, `.map`) no endereço indicado |
| `a2run prog.bin ORG máquina "CALL 24576" seg [disco]` | Carrega no Bobbin, executa e imprime só o texto da tela |
| `rom_trace ROM BASE saida.s [--labels x.info] [--cpu 65C02]` | Desmontador por **fluxo de controle** (vetores, JSR/JMP/desvios, tabelas de endereços): separa código de dados, melhor que a varredura linear do `da65` em ROMs com tabelas. Cobertura típica: 80-85% |
| `rom_cmp ROM_A BASE_A ROM_B BASE_B [min]` | Acha trechos iguais entre duas ROMs, **mesmo realocados**; ótimo para comparar variantes e clones |
| `tk2000cli` (`tk2000emu/`) | Emulador **TK2000** sem tela (CPU, vídeo, Disk II, 128K experimental): `--type`, `--peek`, `--poke`, `--screen`, `--dump-ram`, `--disk-rom`, `--disk1`… |
| `docs/apple_monitor_symbols.info` | Rótulos do Monitor do Apple II para o `da65`/`rom_trace` |

## Uso

```sh
./setup.sh               # uma vez (Linux/macOS; precisa git, make, awk, curl e um compilador C)
source ./env.sh
a2asm examples/ola.s 6000
a2run examples/ola.bin 6000 enhanced "CALL 24576" 3     # imprime: OLA APPLE II
rom_trace minha.rom C000 minha.s --labels docs/apple_monitor_symbols.info
```

Máquinas do Bobbin: `plus`, `enhanced`, `twoey`, `original`. Disquetes de 140 KB entram com `--disk`; imagens de disco rígido (ex. 1 MB), com `--hdd`.

## Observações

- **ROMs:** as do Apple II/II+/IIe vêm do repositório do Bobbin (baixadas pelo `setup.sh`). As do **TK2000** e da interface Disk II estão em `roms/` (uso amador; ver `roms/README.md`).
- Se o sistema não tiver curses, o Bobbin é compilado só com a interface `simple` (suficiente para automação).
- `rom_trace` ainda não conhece os opcodes novos do 65C02 (BRA, PHX…): eles caem como dados.
- Desmontagem automática é ponto de partida, não verdade: confira rotinas que divergem do original antes de dar nome a elas.

## Créditos e licenças

Os scripts deste repositório: MIT (`tk2000emu/` é GPL, ver `LICENSE_NOTA.md`). As ferramentas baixadas pelo `setup.sh` mantêm as licenças originais: [cc65](https://github.com/cc65/cc65) (zlib), [Bobbin](https://github.com/micahcowan/bobbin) (MIT), [Cadius](https://github.com/mach-kernel/cadius), [Merlin32](https://github.com/lroathe/merlin32), [AppleCommander](https://github.com/AppleCommander/AppleCommander) (GPL). Emulador de TK2000 relacionado: [TabajaraLabs/tk2000](https://github.com/TabajaraLabs/tk2000), a partir do trabalho de Fábio Belavenuto (FBLabs).

---

## English

Command-line toolkit for developing and analysing **Apple II / II+ / IIe** software and related machines (TK2000, MPF-II), designed to run **headless**: everything returns plain text, which suits automation, regression tests and AI assistants (fewer tokens, reproducible results).

- `setup.sh` downloads and builds into `./tools`: cc65, the Bobbin terminal emulator, Cadius, AppleCommander and Merlin32.
- `a2asm` assembles a ca65 source to a raw binary at a given origin; `a2run` loads it into Bobbin, runs it and prints the screen text.
- `rom_trace` is a control-flow 6502 disassembler (vectors, JSR/JMP/branches, address tables) that separates code from data; typical coverage 80-85%.
- `rom_cmp` finds identical byte runs between two ROMs even when relocated.

`tk2000cli` is a headless TK2000 emulator (GPL, from Fábio Belavenuto's work). TK2000 and Disk II interface ROMs are in `roms/` for amateur/preservation use; Apple ROMs come from the Bobbin repository. Scripts are MIT; downloaded tools keep their own licences.
