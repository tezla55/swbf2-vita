#!/bin/bash
set -e
R=$(cd "$(dirname "$0")" && pwd)
IMG=vitasdk/vitasdk:2026.08
JOBS=${JOBS:-6}
mkdir -p "$R/port/obj" "$R/port/logs" "$R/port/vitagl_lib"
run() { docker run --rm --memory=5g --memory-swap=6g -v "$R/game":/src:ro -v "$R/port":/w -w /w "$IMG" bash -c "$1"; }
if [ "${1:-all}" = all ]; then
  docker run --rm -v "$R/vitagl":/v -w /v "$IMG" make NO_DEBUG=1 -j4
  cp "$R/vitagl/libvitaGL.a" "$R/port/vitagl_lib/libvitaGL.a"
  run "cat /w/src_list.txt | xargs -P$JOBS -n1 /w/compile_one.sh"
fi
run "bash /w/gog/mk.sh vita && /w/compile_platform.sh && bash /w/link_vpk.sh"
cp "$R/port/decomp.vpk" "$R/swbf2-vita.vpk"
ls -l "$R/swbf2-vita.vpk"
