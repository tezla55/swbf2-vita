#!/bin/bash
f=$1
src=/src/$f
o=${OBJ_DIR:-/w/obj}/$(echo "$f" | tr '/' '_').o
log=/w/logs/$(echo "$f" | tr '/' '_').log
opt=-O2
[ -f /w/OPT_O3 ] && opt="-O3"
isa=-mthumb
[ -f /w/ISA_ARM ] && isa=-marm
fp=-fomit-frame-pointer
[ -f /w/FP_KEEP ] && fp=-fno-omit-frame-pointer
base="-g1 -ffunction-sections -fno-strict-aliasing -fno-lifetime-dse -w $opt $isa -fsigned-char -fshort-wchar -fno-short-enums"
[ -f /w/SHORT_ENUMS ] && base="${base/ -fno-short-enums/}"
case "$f" in
  src/Battlefront2/Source/NetGame.cpp|src/Battlefront2/Source/NetPredict.cpp|src/Battlefront2/Source/NetState.cpp) base="${base/ $opt / -Os }" ;;
esac
case "$f" in
  src/SoundFL/*) base="$base -fno-tree-slp-vectorize -fno-tree-vectorize" ;;
  src/*) [ -f /w/NOVEC_ALL ] && base="$base -fno-tree-slp-vectorize -fno-tree-vectorize" ;;
esac
case "$f" in
  src/Battlefront2/Source/EntitySoldier.cpp|src/Battlefront2/Source/DisplaySoldier.cpp|\
  src/Battlefront2/Source/AnimatedAddon.cpp|src/Battlefront2/Source/MountedTurret.cpp|\
  src/Battlefront2/Source/EntityHover.cpp|src/Battlefront2/Source/PowerupStation.cpp|\
  src/Battlefront2/Source/Aimer.cpp|src/Battlefront2/Source/WeaponMeleeThrow.cpp|\
  src/Battlefront2/Source/WeaponCatapult.cpp) base="$base -fstack-reuse=none" ;;
esac
case "$f" in
  src/RedEngineFL/Graphics/*|src/RedEngineFL/Application/*|src/RedEngineFL/Interface/*|src/Battlefront2/Source/EntitySoldier.cpp|\
  src/Battlefront2/Source/PropCluster.cpp) [ -f /w/GUARD_ON ] || base="$base -fno-threadsafe-statics" ;;
esac
case "$f" in
  *.c)
    CC=arm-vita-eabi-gcc
    FLAGS="-std=gnu11 $base"
    PRE="-include /w/compat/vita_c_pre.h"
    ;;
  *)
    CC=arm-vita-eabi-g++
    FLAGS="-std=gnu++11 -fpermissive $base $fp"
    PRE="-include /w/compat/vita_pre.h"
    ;;
esac
if [ -s "$o" ] && [ "$o" -nt "$src" ] && [ "$o" -nt /w/compat/vita_pre.h ]; then
  exit 0
fi
INC="-I/src/src -I/src/src/LuaFL/include -I/src/src/LuaFL/src -I/w/compat -I/w/win32inc -I/w/platform -D_WIN32 -D_WIN32_WINNT=0x0501 -DNDEBUG -DVITA"
if [ -f /w/PROF_ON ]; then
  FLAGS="$FLAGS -DSTAGE4_PROF"
  [ -f /w/RPROF_ON ] && FLAGS="$FLAGS -DSTAGE4_RPROF"
fi
FLAGS="$FLAGS ${PGO_FLAGS:-}"
$CC $FLAGS -c "$src" -o "$o" $PRE $INC > "$log" 2>&1
rc=$?
if [ $rc -ne 0 ]; then echo "FAIL $rc $f"; fi
exit $rc
