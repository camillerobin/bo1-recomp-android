#!/bin/bash
# Recompile one Black Ops title until its configuration converges:
#   tools/bo1/recomp.sh bo1|bo1mp
set -e
cd ~/bo-recomp
T=$1; PY=/opt/homebrew/opt/python@3.15/bin/python3.15; export MW2_TITLE=$T PYTHONUTF8=1
case $T in bo1) TOML=BO1.toml PPC=ppc_bo1 TAB=bo1_switch_tables.toml;; bo1mp) TOML=BO1MP.toml PPC=ppc_bo1_mp TAB=bo1mp_switch_tables.toml;; esac
LOG=/tmp/${T}_recomp.log
recomp() { rm -rf $PPC; mkdir $PPC; (cd config && ../XenonRecomp/build/XenonRecomp/XenonRecomp $TOML ../XenonRecomp/XenonUtils/ppc_context.h > $LOG 2>&1); \
  echo "  files $(ls $PPC | wc -l)  unrecognized $(grep -c 'Unrecognized instruction' $LOG)  outside $(grep -c 'trying to jump outside' $LOG)  rc $(grep -c 'RC bit enabled' $LOG)"; }
add_functions() { $PY tools/bo1/add_functions.py config/$TOML; }
echo "[$T] recompile 1"; recomp
for i in 1 2 3; do
  n=$(grep -c 'trying to jump outside' $LOG || true); [ "$n" = 0 ] && break
  $PY tools/fixbounds.py config/$TAB $LOG > /tmp/${T}_fb.txt 2>&1; grep '!!' /tmp/${T}_fb.txt | head -5 || true
  sed -n '/=== TOML ===/,$p' /tmp/${T}_fb.txt | add_functions
  echo "[$T] recompile after fixbounds $i"; recomp
done
$PY tools/ctr_branch_extents.py > /tmp/${T}_ctr.txt 2>&1 || true
if grep -q "address =" /tmp/${T}_ctr.txt; then add_functions < /tmp/${T}_ctr.txt; echo "[$T] recompile after ctr extents"; recomp; fi
if grep -qE 'Unrecognized instruction|RC bit enabled' $LOG; then
  $PY tools/extra_instructions.py $LOG; echo "[$T] recompile after extra instructions"; recomp
fi
$PY tools/genshared.py > /dev/null
$PY tools/gen_kernel_stubs.py | tail -3
echo "[$T] done"
