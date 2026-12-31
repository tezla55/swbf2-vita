#!/bin/bash
cd $(dirname $(readlink -f $0)); K=$1; T=${2:+-DR0_GOG_TEST}; O=out_$K${2:+_t}; mkdir -p $O
D="-DMAXIMUM_MTU_SIZE=1000 -DMINIMUM_MTU_SIZE=400 -DLIBCAT_SECURITY=0 -D_RAKNET_SUPPORT_NativeFeatureIncludes=0 -DNDEBUG"
case $K in linux) CC=g++;; win) CC=i686-w64-mingw32-g++-win32;; vita) export VITASDK=/usr/local/vitasdk PATH=/usr/local/vitasdk/bin:$PATH; CC="arm-vita-eabi-g++ -mtune=cortex-a9 -mfpu=neon -include vita_rak.h";; esac
ls raknet/*.cpp r0_gog.cpp r0_goghttp.cpp | grep -v RakNetSocket2_ > $O/l
xargs -P${JP:-12} -I{} sh -c "b=\$(basename {} .cpp); [ $O/\$b.o -nt {} ] && [ $O/\$b.o -nt r0_gog.h ] || $CC -O2 -w -fpermissive -ffunction-sections -Iraknet -I. $D $T -c {} -o $O/\$b.o 2> $O/\$b.err || echo FAIL {}" < $O/l
rm -f $O/librakgog.a; case $K in linux) ar rcs $O/librakgog.a $O/*.o;; win) i686-w64-mingw32-ar rcs $O/librakgog.a $O/*.o;; vita) arm-vita-eabi-ar rcs $O/librakgog.a $O/*.o;; esac
