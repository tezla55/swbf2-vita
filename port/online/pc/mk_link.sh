#!/bin/bash
cd "$(dirname "$0")"
if [ ! -f gog_client_id.h ]; then
  for f in ../../../game/src/Steam/gfSteamAuth.cpp ../../../arm_src_opt/src/Steam/gfSteamAuth.cpp; do [ -f $f ] && tr -d '\r\n' < $f | sed -E 's/.*Init\("([^"]+)", *"([^"]+)".*/#define GOG_ID "\1"\n#define GOG_SECRET "\2"\n/' > gog_client_id.h && break; done
fi
CXX=$(command -v i686-w64-mingw32-g++-win32 || echo i686-w64-mingw32-g++)
$CXX -O2 -s -static ${FAKE:+-DFAKE} -DSTEAMUSER_VER='"SteamUser019"' swbf2_link.cpp -o ${OUT:-swbf2-link.exe} -lwinhttp -lws2_32 -liphlpapi -lbcrypt
