# Guia de uso – a2-6502-tools

Este guia explica, passo a passo, como usar cada ferramenta do kit. Todos os exemplos foram executados e conferidos antes de entrar aqui.

**Ideia central:** tudo roda no terminal, sem janela e sem teclado. Você monta um programa, o emulador executa e o resultado volta como texto (ou como código de saída). Isso permite automatizar testes e trabalhar com assistentes de IA gastando poucos tokens.

---

## 1. Instalação

Requisitos (Linux ou macOS): `git`, `make`, `awk`, `curl` e um compilador C (`cc` ou `gcc`).

```sh
git clone https://github.com/TabajaraLabs/ferramentas-claude-appleII
cd ferramentas-claude-appleII
./setup.sh            # leva alguns minutos (compila o cc65)
source ./env.sh       # faça isso em cada novo terminal
```

O `setup.sh` cria a pasta `tools/` (ignorada pelo git) com:

| Pasta/arquivo | Conteúdo |
|---|---|
| `tools/cc65/` | compilador e montador cc65 (`cl65`, `ca65`, `ld65`, `da65`, `sim65`…) e bibliotecas |
| `tools/bin/bobbin` | emulador Apple II/II+/IIe |
| `tools/bobbin/roms/` | ROMs que acompanham o código do Bobbin (Apple II, II+, IIe, IIe Enhanced, Disk II) |
| `tools/bin/ac` | AppleCommander (imagens de disco) |
| `tools/bin/cadius` | Cadius (imagens ProDOS) |
| `tools/bin/tk2000cli` | emulador TK2000 sem tela (fonte em `tk2000emu/`) |
| `tools/bin/merlin32`, `tools/merlin32_Library/` | montador Merlin32 e suas macros |

O `env.sh` coloca tudo no `PATH` e define `CC65_HOME` e `MERLIN_LIB`. Se um comando "não for encontrado", quase sempre faltou o `source ./env.sh`.

Se algum item opcional falhar na compilação (Cadius, Merlin32 ou AppleCommander), o `setup.sh` avisa e continua. O restante funciona sem ele.

---

## 2. Conceitos que você precisa saber

- **Endereços em hexadecimal**: os scripts do kit recebem o endereço sem `$` nem `0x` (ex.: `6000`). O BASIC usa decimal: `$6000` = `24576`.
- **Máquinas do Bobbin**: `original` (Apple II com Integer BASIC), `plus` (Apple II+), `twoey` (IIe sem Enhanced) e `enhanced` (IIe Enhanced). Se esquecer de indicar, o padrão é o IIe.
- **Tempo emulado**: `--max-runtime N` conta segundos **do Apple**, não do relógio real. Com `--turbo` o emulador roda o mais rápido possível, então 20 segundos emulados passam em bem menos tempo real.
- **Sem curses**: se o seu sistema não tiver `curses.h`, o Bobbin é compilado só com a interface `simple` (texto por entrada/saída padrão), que é a que serve para automação.
- **Entrada**: o que você escreve na entrada padrão do Bobbin é "digitado" no Apple. Cada linha termina com Enter.

---

## 3. a2asm – montar um programa

```
a2asm fonte.s [ORG]
```

Monta um fonte **ca65** e gera, ao lado dele, `fonte.bin` (binário puro, sem cabeçalho), `fonte.lst` (listagem) e `fonte.map` (mapa). `ORG` é o endereço de carga em hexadecimal; se omitido, usa `6000`.

Exemplo (`examples/ola.s`):

```asm
.org $6000
COUT = $FDED
start:  ldx #0
loop:   lda msg,x
        beq done
        jsr COUT
        inx
        bne loop
done:   rts
msg:    .byte "OLA APPLE II",13,0
```

```sh
a2asm examples/ola.s 6000
# OK examples/ola.bin @$6000 (28 bytes)
```

Regras:
- Use os segmentos `CODE` e `DATA` (o `CODE` é o padrão do ca65). Segmentos como `BSS` ou `RODATA` não estão no arquivo de configuração do `a2asm`.
- Pode usar `.org` no fonte (como no exemplo) ou deixar o `ORG` do comando posicionar o código. Se usar os dois, use o **mesmo** endereço.
- Nos programas sem `.org`, os endereços dos rótulos aparecem na listagem como deslocamentos (`00000Fr`), somados ao `ORG`. Exemplo: rótulo em `00000F` com `ORG 6000` está em `$600F`.

---

## 4. a2run – executar e ver o resultado

```
a2run programa.bin ORG máquina "COMANDOS" [segundos] [disco]
```

| Parâmetro | Significado |
|---|---|
| `programa.bin` | binário puro (o que o `a2asm` gera) |
| `ORG` | endereço onde carregar, em hexadecimal |
| `máquina` | `plus`, `enhanced`, `twoey` ou `original` (padrão: `enhanced`) |
| `COMANDOS` | texto "digitado" no Apple, com `\n` para Enter (ex.: `CALL 24576`) |
| `segundos` | tempo emulado máximo (padrão 5) |
| `disco` | imagem de disquete opcional para boot (`--disk`) |

```sh
a2run examples/ola.bin 6000 enhanced "CALL 24576" 3     # imprime: OLA APPLE II
a2run examples/ola.bin 6000 plus     "CALL 24576" 3     # no Apple II+
```

A saída é só o texto que o Apple escreveu na tela. Quando o tempo acaba, o Bobbin avisa e termina com código 3; para programas curtos isso não importa.

---

## 5. Bobbin – o emulador, direto

Use o `bobbin` diretamente quando precisar de mais controle que o `a2run`. A forma geral:

```
bobbin -m MÁQUINA --simple --turbo [opções] < comandos
```

### 5.1 Rodar BASIC

```sh
printf '10 PRINT 2+2\nRUN\n' | bobbin -m plus --simple --turbo --max-runtime 3
# 4
```

### 5.2 Carregar um binário e chamá-lo

```sh
printf 'CALL 24576\n' | bobbin -m enhanced --simple --turbo \
   --load ola.bin --load-at 0x6000 --max-runtime 3
```

`--load` carrega o arquivo na RAM, `--load-at` diz onde. `--jump-to 0x6000` faz o processador pular direto para lá. Com `--delay-until-pc ENDEREÇO` o carregamento só acontece depois que o programa chegar nesse ponto (útil para esperar o boot).

### 5.3 Discos

| Opção | Uso |
|---|---|
| `--disk imagem` | disquete no drive 1 (`.po`, `.dsk`, `.do`, `.nib`, 140 KB) |
| `--disk2 imagem` | disquete no drive 2 |
| `--hdd imagem` | disco rígido SmartPort (imagens grandes, ex. 1 MB) |

Sem `--disk` o Apple não tem controladora de disco e vai direto para o BASIC. Com disco, ele dá boot e você digita comandos do ProDOS:

```sh
printf 'CATALOG\n' | bobbin -m enhanced --simple --turbo --disk meudisco.dsk --max-runtime 30 -q
```

`-q` esconde avisos; `-v` mostra detalhes (qual ROM foi usada, qual disco foi aberto).

### 5.4 Testes automáticos (traps)

Esta é a parte mais útil para testar código sem olhar a tela:

| Opção | Efeito |
|---|---|
| `--trap-success ENDEREÇO` | termina com **código 0** e a mensagem "REPORT SUCCESS" ao chegar nesse endereço |
| `--trap-failure ENDEREÇO` | termina com **código 3** e mostra registradores e pilha ao chegar nesse endereço |
| `--max-runtime N` | termina com código 3 se passar de N segundos emulados |
| `--trace-to M[:N]` | grava as N instruções que antecederam o endereço M em `trace.log` |
| `--breakpoint ENDEREÇO` | ponto de parada do depurador (interface `simple`) |
| `--die-on-brk` | sai com erro se achar `BRK` ou opcode ilegal |
| `--trap-print ENDEREÇO` | ao chegar lá, imprime o caractere do acumulador e retorna |

Exemplo completo: programa que soma `$12 + $30` e confere `$42`.

```asm
        .segment "CODE"
start:  clc
        lda #$12
        adc #$30
        sta $0300
        cmp #$42
        beq ok
fail:   jmp fail     ; $600C
ok:     jmp ok       ; $600F
```

```sh
a2asm soma.s 6000
printf 'CALL 24576\n' | bobbin -m enhanced --simple --turbo \
   --load soma.bin --load-at 0x6000 \
   --trap-success 0x600F --trap-failure 0x600C --max-runtime 5 -q
echo $?      # 0 = passou; 3 = falhou
```

Para tornar isso um teste de regressão, ponha cada caso num script e verifique o `$?`. As mensagens de falha já trazem A, X, Y, SP, a pilha e as instruções ao redor.

### 5.5 Outras opções úteis

`--ram KB` (quantidade de RAM), `--no-lang-card`, `--rom-file arquivo` (usar outra ROM, com o tamanho exato: 12 KB para `original`/`plus`, 16 KB para `twoey`/`enhanced`), `--tokenize` e `--detokenize` (converter listagens Applesoft), `--watch` (reiniciar quando o arquivo carregado mudar). A lista completa está em `tools/bobbin/README.md`.

---

## 6. cc65 – programar em C ou assembly

### 6.1 Montar e ligar manualmente

```sh
ca65 prog.s -o prog.o
ld65 -C meu.cfg prog.o -o prog.bin -m prog.map
```

(O `a2asm` faz isso com um arquivo de configuração simples.)

### 6.2 Programa em C que roda no ProDOS

```c
#include <stdio.h>
int main(void) { printf("OLA DE C\n"); return 0; }
```

```sh
cl65 -t apple2 c.c -o c.bin
```

Atenção: o `c.bin` gerado por `-t apple2` é um arquivo **AppleSingle** (não carrega "cru" em um endereço). O jeito certo é gravá-lo num disco com o AppleCommander e executá-lo pelo ProDOS:

```sh
ac -as meudisco.dsk HELLO < c.bin
printf 'BRUN HELLO\n' | bobbin -m enhanced --simple --turbo --disk meudisco.dsk --max-runtime 40 -q
# OLA DE C
```

O disco precisa ser um disquete ProDOS **bootável** (com PRODOS e um bootblock), por exemplo um que você já tenha.

### 6.3 Desmontar

```sh
da65 --cpu 6502 -S 0xD000 rom.bin -o rom.s
```

O `da65` varre o arquivo linearmente e se confunde com tabelas de dados. Para ROMs, prefira o `rom_trace` (seção 10).

---

## 7. Merlin32 – fontes no formato Merlin

```sh
merlin32 -V tools/merlin32_Library fonte.s
```

O primeiro argumento é a pasta de macros; `-V` é o modo verboso. Exemplo:

```asm
        ORG $6000
COUT    EQU $FDED
        LDX #0
LOOP    LDA MSG,X
        BEQ DONE
        JSR COUT
        INX
        BNE LOOP
DONE    RTS
MSG     ASC "OLA MERLIN"
        HEX 8D00
        SAV M.BIN
```

A linha `SAV M.BIN` define o nome do arquivo de saída. O Merlin32 também cria `M.BIN_Output.txt` e `_FileInformation.txt` (relatórios). O binário sai cru, então roda assim:

```sh
a2run M.BIN 6000 plus "CALL 24576" 3     # OLA MERLIN
```

---

## 8. AppleCommander (`ac`) – imagens de disco

Criar e listar:

```sh
ac -pro140 novo.po MEUDISCO      # disquete ProDOS de 140 KB (sem bootblock!)
ac -dos140 novo.dsk              # disquete DOS 3.3 vazio
ac -ls disco.po                  # lista curta
ac -ll disco.po                  # lista detalhada
ac -i  disco.po                  # informações do disco
```

Extrair e gravar:

```sh
ac -g disco.po PRODOS arquivo.bin               # arquivo cru para fora
ac -e disco.po LEIAME arquivo.txt               # exporta o arquivo (converte conforme o tipo)
ac -x disco.po pasta/                           # extrai tudo
ac -p disco.po PROG BIN 0x6000 < prog.bin       # grava binário com tipo e endereço
ac -pt disco.po LEIAME.TXT < texto.txt          # grava texto
ac -as disco.po PROG < programa_applesingle     # grava arquivo AppleSingle (cc65)
ac -d disco.po PROG                             # apaga
ac -k / -u disco.po PROG                        # trava / destrava
```

Cuidados:
- O AppleCommander decide o formato pela **extensão** do arquivo. Uma imagem ProDOS gravada em ordem DOS precisa ter extensão `.dsk`; se estiver `.po` e for outra ordem, aparece o erro "formattedDisks is null". Se uma imagem não abrir, teste renomeá-la.
- O disco criado por `-pro140` tem um bootblock que só mostra uma mensagem ("INSERT ANOTHER DISK"). Para boot ProDOS, grave os arquivos num disco bootável pronto ou instale um bootblock ProDOS (por exemplo com um utilitário como o INSTBOOT).
- Em arquivos do tipo `SYS` use o endereço padrão `0x2000`.

---

## 9. Cadius – ProDOS por pastas

```sh
cadius CATALOG disco.po
cadius ADDFILE disco.po /MEUDISCO programa
cadius EXTRACTFILE disco.po /MEUDISCO/PROGRAMA saida/
cadius EXTRACTVOLUME disco.po saida/
cadius CHECKVOLUME disco.po
```

Aceita imagens `.po`, `.2mg` e `.hdv`. É a melhor opção para discos grandes ou com muitas pastas. Mais comandos (`RENAMEFILE`, `MOVEFILE`, `DELETEFILE`, `CREATEFOLDER`…) aparecem ao rodar `cadius` sem argumentos.

---

## 10. rom_trace – desmontar ROMs separando código e dados

```
rom_trace ROM ENDEREÇO_BASE saida.s [--labels rotulos.info] [--cpu 6502|65C02] [--seed ENDEREÇO ...]
```

Diferente da varredura linear do `da65`, o `rom_trace` **segue o fluxo do programa**: parte dos vetores NMI/RESET/IRQ (no fim da ROM), segue `JSR`, `JMP` e desvios, e ainda tenta achar tabelas de endereços (estilo "RTS dispatch") e blocos que decodificam de forma plausível. O que não for alcançado vira dados.

```sh
rom_trace tools/bobbin/roms/apple2plus.rom D000 apple2plus.s --labels docs/apple_monitor_symbols.info
# codigo: 10292 bytes (84%), dados/nao alcancado: 1996 bytes, instrucoes: 5279
```

- `ENDEREÇO_BASE`: onde a ROM fica no mapa (ex.: `D000` para uma ROM de 12 KB que termina em `$FFFF`, `C000` para uma de 16 KB).
- `--labels`: arquivo `.info` do `da65` com linhas como `LABEL { ADDR $FDED; NAME "COUT"; };`. Só são aplicados os rótulos que caem no início de uma instrução alcançada.
- `--seed`: força pontos de entrada que o programa não descobre sozinho (por exemplo rotinas chamadas por `JMP (ind)`).
- A cobertura típica é de 80 a 85%. O resto costuma ser tabelas, textos e código só chamado indiretamente.

Limites: ainda não conhece os opcodes novos do 65C02 (`BRA`, `PHX`…), que entram como dados.

---

## 11. rom_cmp – comparar duas ROMs

```
rom_cmp ROM_A BASE_A ROM_B BASE_B [mínimo=24]
```

Procura os trechos de A que também existem em B, **em qualquer endereço**, ou seja, mesmo que B tenha sido realocada.

```sh
rom_cmp tools/bobbin/roms/apple2plus.rom D000 tools/bobbin/roms/apple2.rom D000 | head
# cobertura de A em B: 3868/12288 (31%)
# A D800-DFFF -> B D800 (2048 B) =
```

Cada linha diz: o trecho `D800–DFFF` de A aparece em B no endereço `D800`; o sinal `=` indica que é o mesmo endereço. Se o destino for outro endereço, o trecho foi realocado (a diferença é o deslocamento). O terceiro argumento controla o tamanho mínimo, em bytes, de um trecho para ser listado.

Como usar com variantes e clones: compare a ROM original (A) com a variante (B); a cobertura mostra o grau de parentesco, os trechos com `=` mostram o que não mudou, e o que sobrar em A sem par são as rotinas que foram reescritas.

---

## 12. Fluxos de trabalho completos

**A. Escrever e testar uma rotina**
1. Escreva `rotina.s` (ca65) com um final `jmp ok` e um `jmp fail`.
2. `a2asm rotina.s 6000`
3. Veja os endereços de `ok` e `fail` em `rotina.lst` (somados ao `ORG`).
4. Rode com `--trap-success` e `--trap-failure` e confira o código de saída.

**B. Testar um programa em disco**
1. Faça uma cópia do disco bootável.
2. `ac -p copia.dsk PROG BIN 0x6000 < prog.bin` (ou `ac -as` para saída do cc65).
3. `printf 'BRUN PROG\n' | bobbin -m enhanced --simple --turbo --disk copia.dsk --max-runtime 30 -q`

**C. Analisar uma ROM desconhecida**
1. `rom_cmp ROM_CONHECIDA BASE ROM_NOVA BASE` para ver o que é herdado.
2. `rom_trace ROM_NOVA BASE saida.s` para ter código separado de dados.
3. Rotule só o que for **idêntico** à conhecida (compare os primeiros bytes de cada rotina). Rotinas parecidas mas diferentes não devem receber o mesmo nome, porque confundem a leitura.

**D. Procurar o que uma ROM acessa no hardware**
Depois do `rom_trace`, procure no `.s` por `$C0xx` (chaves de vídeo, teclado, alto-falante, slots). Compare com os endereços do equipamento de referência.

---

## 13. Problemas comuns

| Sintoma | Causa e solução |
|---|---|
| `command not found: a2asm` | falta `source ./env.sh` |
| `ld65: Cannot find config file` | para `cl65 -t apple2`, a variável `CC65_HOME` precisa apontar para `tools/cc65/share/cc65` (o `env.sh` faz isso) |
| `bobbin: Unrecognized machine name` | use `plus`, `enhanced`, `twoey` ou `original` (não `apple2plus`) |
| `bobbin: Unrecognized disk format` | a imagem tem 1 MB ou mais; use `--hdd` no lugar de `--disk` |
| Nenhuma saída | o programa não escreveu na tela, ou o tempo acabou antes; aumente `--max-runtime` |
| Disco abre mas não dá boot | o disco não é bootável (ver seção 8) |
| `formattedDisks is null` | o AppleCommander não reconheceu o formato; confira a extensão (`.po` ou `.dsk`) |
| `rom_trace` com pouca cobertura | a ROM tem muito despacho indireto; use `--seed` com as entradas conhecidas |

---

## 14. Licenças e créditos

Os scripts do kit são MIT. As ferramentas baixadas mantêm as licenças originais: cc65 (zlib), Bobbin (MIT), Cadius, Merlin32 e AppleCommander (GPL). As ROMs do Apple vêm do repositório do Bobbin; as do TK2000 e da interface Disk II estão em `roms/` (ver `roms/README.md`).

---

## 15. tk2000cli – emulador do TK2000 sem tela

O TK2000 (Microdigital) é praticamente um clone do MPF-II (Microprofessor II). O `tk2000cli` emula a máquina completa (CPU 6502, vídeo, teclado, Disk II e uma expansão de 128K experimental) e devolve o texto por saída padrão. A ROM do TK2000 já vem embutida no fonte (`tk2000emu/src/Rom.cpp`) e uma cópia avulsa está em `roms/tk2000/TK2000-I-II.rom`.

### 15.1 Uso básico

```sh
tk2000cli --run-until ">" 3000 --type "PRINT 2+2\r" --run-ms 800
# >PRINT 2+2
# 4
# >
```

- `--run-ms N`: executa N milissegundos emulados. O boot leva cerca de 3 s emulados até o prompt `>`.
- `--run-until TEXTO MS`: executa até o texto aparecer na saída (no máximo MS ms). Pouco confiável para textos curtos; use `--run-ms` quando houver dúvida.
- `--type "TEXTO\r"`: digita no teclado (`\r` é Enter; os símbolos com SHIFT são tratados).
- Os argumentos são processados **em ordem**: você monta uma sequência de passos.

### 15.2 Memória e registradores

```sh
tk2000cli --run-until ">" 3000 \
   --poke 0300 A9 --poke 0301 41 --poke 0302 20 --poke 0303 ED --poke 0304 FD --poke 0305 60 \
   --type "CALL 768\r" --run-ms 500
# A          <- LDA #$41 / JSR $FDED (COUT) / RTS imprimiu "A"
```

| Opção | Função |
|---|---|
| `--poke ENDEREÇO VALOR` | escreve um byte (hexadecimal) |
| `--peek ENDEREÇO TAMANHO` | mostra bytes da memória |
| `--regs` | mostra PC, A, X, Y, S, P, ciclos e se está em ROM ou RAM |
| `--screen arquivo` | grava a tela como imagem PPM (280x192) |
| `--dump-ram arquivo` | grava os 64 KB de RAM |
| `--reset` | reinicia a máquina |
| `--ram128` | liga a expansão de 128K (experimental) |

### 15.3 Disco (Disk II)

```sh
tk2000cli --disk-rom roms/tk2000/DISKII_P5_341-0027.bin --disk1 imagem.dsk --run-ms 4000
```

`--disk-rom` liga a interface de disco com a ROM P5 de 256 bytes (e reinicia); `--disk1` e `--disk2` inserem imagens de 143.360 bytes. A imagem `CB2k.dsk` do Compactiboot, por exemplo, faz o boot e o teste `tk2000emu/tests/test_disk_boot.sh ROM_P5 imagem.dsk` imprime `PASS`.

### 15.4 Depuração

| Opção | Função |
|---|---|
| `--trace` e `--ring-at ENDEREÇO` | guarda o histórico de PCs e o despeja ao chegar no endereço |
| `--watch ENDEREÇO` | imprime cada mudança do byte e o PC que o alterou |
| `--log-at ENDEREÇO` | imprime registradores e topo da pilha a cada passagem |
| `--cout-s` | imprime cada caractere enviado ao COUT com o PC e a pilha |
| `--mli-log`, `--zp-diff`, `--rec-cmd HEX` | acompanham chamadas do ProDOS MLI |

A descrição completa está em `tk2000emu/LEIA-ME_tk2000emu_v1.06.md`.

### 15.5 Testes de regressão

```sh
tk2000emu/tests/test_rom_ram_switch.sh                 # PASS - ROM->RAM copy through $C05B/$C05A
tk2000emu/tests/test_ram128.sh                         # PASS
tk2000emu/tests/test_disk_boot.sh roms/tk2000/DISKII_P5_341-0027.bin CB2k.dsk   # PASS
```

### 15.6 Comparar a ROM do TK2000 com outras

```sh
rom_trace roms/tk2000/TK2000-I-II.rom C000 tk2000.s --labels docs/apple_monitor_symbols.info
rom_cmp roms/tk2000/TK2000-I-II.rom C000 outra.rom C000
```

O Monitor do TK2000 tem os mesmos vetores do Apple II+ ($FA62 RESET, $FA40 IRQ, $03FB NMI) e só 15 das rotinas conhecidas são idênticas; teclado, vídeo e inicialização são próprios. Como o TK2000 é um clone do MPF-II, **a referência correta de comparação é a ROM do MPF-II**.
