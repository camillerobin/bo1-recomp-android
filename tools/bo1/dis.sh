#!/bin/bash
# dis.sh <bo1|bo1mp> <start hex> [count words]
f=~/bo-recomp/bo/tu0/default.elf; [ "$1" = bo1mp ] && f=~/bo-recomp/bo/tu0/default_mp.elf
s=$((0x$2)); n=${3:-40}
/opt/homebrew/opt/llvm/bin/llvm-objdump -d --mcpu=pwr7 "$f" --start-address=$s --stop-address=$((s + n*4)) 2>/dev/null | tail -n +7
