#!/usr/bin/env bash
# setup.sh -- baixa e compila as ferramentas em ./tools (Linux/macOS; precisa de git, gcc/cc, make, awk, curl)
set -e
R="$(cd "$(dirname "$0")" && pwd)"; T="$R/tools"; B="$T/bin"; W="$(mktemp -d)"; mkdir -p "$B"
need(){ command -v "$1" >/dev/null || { echo "falta: $1"; exit 1; }; }; for c in git make awk curl; do need $c; done
CC="${CC:-$(command -v cc || command -v gcc)}"; [ -n "$CC" ] || { echo "falta compilador C"; exit 1; }
J="$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)"
echo "== cc65 (ca65, ld65, da65, cl65, sim65)"
git clone -q --depth 1 https://github.com/cc65/cc65 "$W/cc65"
make -C "$W/cc65" -j"$J" >/dev/null && make -C "$W/cc65" PREFIX="$T/cc65" install >/dev/null
echo "== Bobbin (emulador Apple II+/IIe sem tela)"
git clone -q --depth 1 https://github.com/micahcowan/bobbin "$W/bobbin"; S="$W/bobbin/src"
( cd "$S"
  awk -f scripts/gen-options.awk  < ../README.md > option-names.h
  awk -f scripts/gen-machines.awk < ../README.md > machine-names.h
  awk -f scripts/gen-help.awk -v DOCDIR="$T/bobbin" < ../README.md > help-text.h
  printf '#define PACKAGE "bobbin"\n#define PACKAGE_NAME "bobbin"\n#define PACKAGE_VERSION "git"\n#define PACKAGE_STRING "bobbin git"\n#define PACKAGE_URL "https://github.com/micahcowan/bobbin"\n#define PACKAGE_BUGREPORT ""\n' > ac-config.h
  TTY=""; LIBS=""
  if echo '#include <curses.h>' | $CC -E - >/dev/null 2>&1; then echo '#define HAVE_LIBCURSES 1' >> ac-config.h; TTY="interfaces/tty.c"; LIBS="-lcurses"; fi
  mkdir -p "$T/bobbin"; cp -r roms "$T/bobbin/"; cp ../README.md "$T/bobbin/"
  $CC -O2 -std=gnu99 -w -I. -I.. -DROMSRCHDIR="\"$T/bobbin/roms\"" main.c bobbin.c config.c cpu.c mem.c trace.c interfaces/iface.c interfaces/simple.c $TTY util.c signal.c debug.c disasm.c machine.c event.c hook.c watch.c cmd.c periph.c periph/disk2.c periph/smartport-hdd.c format.c format/nib.c format/dsk.c format/empty.c sha-256.c timing.c delay-pc.c $LIBS -o "$B/bobbin" )
echo "== Cadius (imagens ProDOS)"
git clone -q --depth 1 https://github.com/mach-kernel/cadius "$W/cadius"; make -C "$W/cadius" >/dev/null 2>&1 && cp "$W/cadius/bin/release/cadius" "$B/" || echo "(Cadius nao compilou; opcional)"
echo "== Merlin32 (montador Merlin)"
git clone -q --depth 1 https://github.com/lroathe/merlin32 "$W/merlin32"; make -C "$W/merlin32/Source" >/dev/null 2>&1 && cp "$W/merlin32/Source/merlin32" "$B/" && cp -r "$W/merlin32/Library" "$T/merlin32_Library" || echo "(Merlin32 nao compilou; opcional)"
echo "== AppleCommander (binario oficial da release)"
case "$(uname -s)-$(uname -m)" in Linux-x86_64) A=ac-linux-amd64;; Linux-aarch64) A=ac-linux-aarch64;; Darwin-arm64) A=ac-mac-aarch64;; Darwin-x86_64) A=ac-mac-x86_64;; *) A="";; esac
if [ -n "$A" ]; then J2=$(curl -fsSL https://api.github.com/repos/AppleCommander/AppleCommander/releases/latest); V=$(printf '%s' "$J2" | sed -n 's/.*"tag_name": *"\([^"]*\)".*/\1/p' | sed -n 1p)
  curl -fsSL -o "$B/ac" "https://github.com/AppleCommander/AppleCommander/releases/download/$V/$A-$V" && chmod +x "$B/ac" || echo "(AppleCommander nao baixou; opcional)"; fi
echo "== tk2000cli (emulador TK2000 sem tela, GPL; fonte em ./tk2000emu)"
CXX="${CXX:-$(command -v g++ || command -v c++)}"
if [ -n "$CXX" ]; then cp -r "$R/tk2000emu" "$W/tk2000emu"; make -C "$W/tk2000emu/headless" CXX="$CXX" >/dev/null 2>&1 && cp "$W/tk2000emu/headless/tk2000cli" "$B/" || echo "(tk2000cli nao compilou; opcional)"; else echo "(sem g++; pulando tk2000cli)"; fi
rm -rf "$W"; echo; echo "Pronto. Use:  source $R/env.sh"
