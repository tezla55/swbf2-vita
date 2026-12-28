#!/bin/bash
set -u
mkdir -p /w/obj
PROFDEF=""
[ -f /w/PROF_ON ] && PROFDEF="-DSTAGE4_PROF"
ENUMDEF="-fno-short-enums"
[ -f /w/SHORT_ENUMS ] && ENUMDEF=""
PLOPT=-Os
[ -f /w/PLAT_O0 ] && PLOPT=-O0
rc=0
for f in /w/platform/*.cpp; do
  [ -f "$f" ] || continue
  o=/w/obj/$(basename "$f" .cpp).o
  hot="-fno-omit-frame-pointer $PLOPT"
  case "$(basename "$f")" in
    r0_world.cpp|r0_sm1.cpp|vita_d3dxmath.cpp|r0_sound.cpp|vita_newwrap.cpp|vita_win32.cpp|vita_prof.cpp)
      [ -f /w/PLAT_O0 ] || [ -f /w/PLAT_OS ] || hot="-ffunction-sections -fomit-frame-pointer -O2 -fno-tree-slp-vectorize -fno-tree-vectorize" ;;
  esac
  arm-vita-eabi-g++ -std=gnu++11 -g -fpermissive -fno-strict-aliasing \
    -fno-lifetime-dse -w $hot -mthumb -fsigned-char -fshort-wchar \
    $ENUMDEF $PROFDEF \
    -c "$f" -o "$o" -include /w/compat/vita_pre.h \
    -I/src/src -I/src/src/LuaFL/include -I/src/src/LuaFL/src -I$VITASDK/arm-vita-eabi/include/freetype2 \
    -I/w/compat -I/w/win32inc -DWIN32 -D_WIN32 -D_WIN32_WINNT=0x0501 -DNDEBUG -DVITA \
    > /w/logs/platform_$(basename "$f" .cpp).log 2>&1 || { echo "PLATFORM FAIL $f"; rc=1; }
done
for f in /w/platform_ff/*.cpp; do
  [ -f "$f" ] || continue
  o=/w/obj/$(basename "$f" .cpp).o
  arm-vita-eabi-g++ -std=gnu++11 -g -w -Os -mthumb -fno-strict-aliasing -D__STDC_CONSTANT_MACROS \
    -I/w/third_party/ffmpeg-bink/include -c "$f" -o "$o" \
    > /w/logs/platform_$(basename "$f" .cpp).log 2>&1 || { echo "PLATFORM FAIL $f"; rc=1; }
done
mkdir -p /w/logs/r0/netabi
arm-vita-eabi-g++ -std=gnu++11 -g -fpermissive -fno-strict-aliasing \
  -fno-omit-frame-pointer -fno-lifetime-dse -w $PLOPT -mthumb -fsigned-char -fshort-wchar \
  $ENUMDEF \
  -c /w/netabi/r0_netabi.cpp -o /w/logs/r0/netabi/r0_netabi.o -include /w/compat/vita_pre.h \
  -I/src/src -I/src/src/LuaFL/include -I/src/src/LuaFL/src \
  -I/w/compat -I/w/win32inc -DWIN32 -D_WIN32 -D_WIN32_WINNT=0x0501 -DNDEBUG -DVITA \
  > /w/logs/r0/netabi/compile.log 2>&1 || { echo "PLATFORM FAIL /w/netabi/r0_netabi.cpp"; rc=1; }
exit $rc
