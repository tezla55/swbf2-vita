#!/bin/bash
set -u
cd /w
: > logs/link.log
VGLDIR=""
[ -f /w/VGL_LOCAL ] && VGLDIR="-L/w/vitagl_lib" && echo "link: local vitaGL" >> logs/link.log
EXTRA_OBJ=""
ORDER=""
[ -f /w/hot_order.ld ] && [ ! -f /w/LAYOUT_OFF ] && ORDER="-Wl,-T,/w/hot_order.ld" && echo "link: hot functions in front" >> logs/link.log
do_link() {
arm-vita-eabi-g++ -o decomp.elf $ORDER ${OBJ_DIR:-obj}/*.o $EXTRA_OBJ $VGLDIR \
  -Wl,-q -Wl,--allow-multiple-definition -Wl,--wrap=_free_r -Wl,--wrap=_exit -Wl,--wrap=sceGxmBeginScene -Wl,--wrap=sceKernelCreateThread -Wl,--wrap=sceDisplaySetFrameBuf \
  -Wl,--wrap=sceIoOpen -Wl,--wrap=sceIoClose -Wl,--wrap=sceIoRead -Wl,--wrap=sceIoWrite -Wl,--wrap=sceIoLseek -Wl,--wrap=sceIoLseek32 -Wl,--wrap=sceIoRemove -Wl,--wrap=sceIoRename -Wl,--wrap=sceIoDopen -Wl,--wrap=sceIoGetstat \
  -Wl,--wrap=inet_pton -Wl,--wrap=sceKernelCreateSema -Wl,--wrap=sceKernelDeleteSema -Wl,--wrap=_Znwj -Wl,--wrap=_Znaj -Wl,--wrap=_ZdlPv -Wl,--wrap=_ZdaPv \
  -Wl,--wrap=_ZN11RedRenderer24AllocBoneMatricesInCacheEj \
  -Wl,--wrap=_ZNK7RedPose15GetSkinMatricesEP9PblMatrixPKhj -Wl,--wrap=_ZNK7RedPose19GetHardSkinMatricesEP9PblMatrixPKhj \
  /w/third_party/ffmpeg-bink/lib/libavformat.a /w/third_party/ffmpeg-bink/lib/libavcodec.a /w/third_party/ffmpeg-bink/lib/libavutil.a \
  /w/gog/out_vita/librakgog.a -lcurl -lssl -lcrypto -lzstd \
  -lm -Wl,--whole-archive -lpthread -Wl,--no-whole-archive \
  -lSceKernelThreadMgr_stub -lSceIofilemgr_stub -lSceAppMgr_stub \
  -lSceProcessmgr_stub -lSceLibKernel_stub -lSceShellSvc_stub \
  -lSceNotificationUtil_stub -lSceAppUtil_stub -lSceSysmodule_stub -lSceRtc_stub \
  -lSceNet_stub -lSceNetCtl_stub -lSceCtrl_stub -lSceTouch_stub -lSceAudio_stub -lScePower_stub \
  -lSceMotion_stub \
  -lvitaGL -lvitashark -lSceShaccCgExt -lSceShaccCg_stub \
  -lSceGxm_stub -lSceDisplay_stub -lSceCommonDialog_stub -lSceAppMgr_stub \
  ${PGO_LD:-} -lmathneon -lSceKernelDmacMgr_stub -ltaihen_stub \
  -lfreetype -lpng -ljpeg -lbz2 -lz >> logs/link.log 2>&1
}
do_link
rc=$?
echo "link rc=$rc"
if [ ! -f decomp.elf ]; then
  echo "--- link errors:"; grep -m20 -E 'error|undefined' logs/link.log
  exit 1
fi
arm-vita-eabi-size decomp.elf
arm-vita-eabi-nm -u decomp.elf | tee logs/undef_after.txt | wc -l > logs/undef_count.txt
echo "undefined symbols left: $(cat logs/undef_count.txt)"
if [ "$(cat logs/undef_count.txt)" != "0" ]; then
  echo "--- unresolved symbols (a call would jump to 0):"
  cat logs/undef_after.txt
  exit 2
fi
rm -f decomp.velf eboot.bin decomp.vpk
vita-elf-create decomp.elf decomp.velf > logs/elfcreate.log 2>&1
rc=$?
if [ $rc -ne 0 ] && grep -q "overlaps" logs/elfcreate.log; then
  need=$(grep -o "allocate [0-9]* bytes" logs/elfcreate.log | grep -o "[0-9]*")
  endhex=$(arm-vita-eabi-readelf -lW decomp.elf | awk '$1=="LOAD" && $7=="R"{print $3, $5; exit}')
  end=$(( $(echo $endhex | awk '{print $1}') + $(echo $endhex | awk '{print $2}') ))
  rw=$(( (end + need + 64 + 4095) / 4096 * 4096 ))
  echo "elf-create overlap (need $need, text end $(printf 0x%x $end)) -> relink with data at $(printf 0x%x $rw)"
  EXTRA_OBJ="-Wl,--section-start=.init_array=$(printf 0x%x $rw)"
  rm -f decomp.elf; do_link; echo "relink rc=$?"
  vita-elf-create decomp.elf decomp.velf > logs/elfcreate.log 2>&1
  rc=$?
fi
echo "elf-create rc=$rc"
if [ $rc -ne 0 ] || [ ! -s decomp.velf ]; then tail -3 logs/elfcreate.log; echo "LINK FAILED: elf-create"; exit 3; fi
tail -3 logs/elfcreate.log
vita-make-fself decomp.velf eboot.bin > logs/fself.log 2>&1
echo "fself rc=$?"
vita-mksfoex -s TITLE_ID=SWBFDECMP -d ATTRIBUTE2=12 "Star Wars Battlefront II" param.sfo > logs/mksfo.log 2>&1
echo "mksfo rc=$?"
if [ -f sce_module/libshacccg.suprx ]; then
  EXTRA_A=""
  for f in $(cd vpk_extra 2>/dev/null && find . -type f | sed 's#^\./##'); do EXTRA_A="$EXTRA_A -a vpk_extra/$f=$f"; done
  for f in $(cd sce_sys_art 2>/dev/null && find sce_sys -type f); do EXTRA_A="$EXTRA_A -a sce_sys_art/$f=$f"; done
  vita-pack-vpk -s param.sfo -b eboot.bin \
    -a sce_module/libshacccg.suprx=sce_module/libshacccg.suprx $EXTRA_A decomp.vpk > logs/vpk.log 2>&1
else
  vita-pack-vpk -s param.sfo -b eboot.bin decomp.vpk > logs/vpk.log 2>&1
fi
echo "vpk rc=$?"
ls -l decomp.vpk 2>/dev/null
python3 -c "import zipfile;print(zipfile.ZipFile('decomp.vpk').namelist())" 2>/dev/null
