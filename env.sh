# source env.sh  -- coloca as ferramentas instaladas por setup.sh no PATH
R="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export CC65_HOME="$R/tools/cc65/share/cc65"
export PATH="$R/bin:$R/tools/cc65/bin:$R/tools/bin:$PATH"
export MERLIN_LIB="$R/tools/merlin32_Library"
export A2_ROMS="$R/roms"   # ROMs do TK2000 e da interface Disk II
