extern "C" { extern int vgl_r0_prof; extern unsigned int vgl_r0_t[8]; }
#include <math.h>
extern "C" int g_r0OldLocks, g_r0SemCap;
#include <psp2/power.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>

#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
extern "C" void R0SetClothMode(int v);
extern "C" void R0SetStretchLog(int v);
extern "C" void R0SetPostRt(int v);
extern "C" void R0SetHeroTest(int v);

int GameWinMain(HINSTANCE hInstance, HINSTANCE hPrev, char* lpCmdLine, int nShowCmd);
extern "C" void Stage2SndVM(const char* tag);

extern "C" void Stage4StatusInit(void);
extern "C" void R0SetPerfSw(int farTerr, int farLowRes, int skyPart);
extern "C" void R0SetDiscardAll(int v);
extern "C" void R0SetMaskFull(int v);
extern "C" void Stage4StatusEnd(int rc);
extern "C" void Stage4StatusNote(const char* line);
extern "C" void Stage4NetLine(const char* line);
extern "C" void Stage4MeasureClose(void);

extern "C" void R0RenderEnable(int on);
extern "C" void R0WorldEnable(int on);
extern "C" void R0SetFlat(int v);
extern "C" void R0SetColMajor(int v);
extern "C" void R0SetDiag(int v);
extern "C" void R0SetIdx(int v);
extern "C" void R0SetOne(int v);
extern "C" void R0SetSkip(int lo, int hi);
extern "C" void R0SetWedge(int f);
extern "C" void R0SetDumpVs(unsigned h);
extern "C" void R0SetSkipAT(int v);
extern "C" void R0SetATOpaque(int v);
extern "C" void R0SetATCheap(int v);
extern "C" void R0SetATSpecial(int v);
extern "C" void R0SetATPre(int v);
extern "C" void R0SetATPreOld(int v);
extern "C" void R0SetATPreProbe(int v);
extern "C" void R0SetATPreFail(int v);
extern "C" void R0SetATPreCheck(int v);
extern "C" void R0SetSceneFactor(float f);
extern "C" void R0SetTexDump(int v);
extern "C" void vglSetCpuSwizzle(int on);
extern "C" void R0SetRtLazy(int on);
extern "C" void R0SetWres(int pct);
extern "C" void R0SetFlip(const char* spec); extern "C" void R0SetSimDump(unsigned a, unsigned b); extern "C" void R0SetSimRaw(int n);
extern "C" void R0SetCapDisp(int v);
extern int g_r0NoLoadScr;
extern "C" void R0SetDepthSort(int);
extern int g_r0Sm1Half;
extern "C" void R0SetPose(float x, float y, float z, float yawDeg);
extern "C" void R0SetPoseLog(int v);
extern "C" void R0SetFxLoad(unsigned first, unsigned rate, unsigned mask, unsigned last);
extern "C" void R0SetRtVpOld(int v);
extern "C" { void R0SetCpuOld(int v); void R0SetCpuVerify(int v); void R0SetFixClk(int v); }
extern "C" void R0SetFadeLog(int v);
extern "C" void R0SetPB(unsigned mb);
extern "C" void R0SetBilin(int v);
extern "C" void R0SetATLast(int v);
extern "C" void R0SetATDepth(int v);
extern "C" void R0SetStaticFlip(int v);
extern "C" void R0SetNoProj(int v);
extern "C" void R0SetFarLate(int v);
extern "C" void R0SetSkyLate(int v);
extern "C" void R0SetWaterPre(int v);
extern "C" void R0SetSkyFade(int v);
extern "C" void R0SetSkyRb(int v);
extern "C" void R0SetSliceAt(unsigned n); extern "C" void R0SetWrapBug(int);
extern "C" void R0SetSkyDbg(int v); extern "C" void vglSetSkipOpenMask(int on); extern "C" void R0SetRtStoreDepth(int on);
extern "C" void R0SetConGc(int v);
extern "C" void R0SetLaunch(const char* s);
extern "C" void R0SetQuitAfter(int s);
extern "C" { extern int g_r0BlurTest; }
extern "C" void R0SetDepthLoss(int v);
extern "C" int g_r0NoSunOrder;
extern "C" { extern int g_r0NoTerrMerge; extern int g_r0FogTwice; }
extern "C" void R0SetConsoleSky(int);
extern "C" void R0SetHitchMs(int ms);
extern "C" void R0SetSimHash(int v);
extern "C" void R0SetDynRes(int floorPct);
extern "C" void R0SetHudNative(int on);
extern "C" void R0SetHudProbe(int f);
extern "C" void R0SetCap30(int on);
extern "C" void R0SetLvl0Only(int on);
extern "C" void R0SetMipColor(int on);
extern "C" void R0SetTexWatch(int on);
extern "C" void R0SetMipSqOnly(int on);
extern "C" void R0AddWedge(int f);
extern "C" void R0SetXlate(int v);
extern "C" void R0SetGlCount(int v);
extern "C" void R0SetAtlCensus(int);
extern "C" void R0SetFlareClr2(int);
extern "C" void R0SetFlareBatch(int);
extern "C" void R0SetGlCache(int v);

extern "C" void R0SetGlSafe(int v);
extern "C" void R0SetGlSafeDry(int v);
extern "C" void R0SetItemCount(int v);
extern "C" void R0SetItemFast(int v);
extern "C" void R0SetItemVerify(int v);
extern "C" void R0SetXlateTest(int v);
extern "C" void R0SetXlateIdxSel(int v);
extern "C" void R0SetPad(int v);
extern "C" void R0SetPadScript(int v);
extern "C" void R0SetPadOld(int v);
extern "C" { unsigned g_r0LoadSlow; }
extern "C" void R0SetLan(int v);
extern "C" void R0SetShellPad(int v);
extern "C" void R0SetVitaCtl(int v);
extern "C" void R0SetConMenu(int v);
extern "C" void R0SetVitaAim(int v);
extern "C" void R0SetTestSaves(int on);
extern "C" void R0SetAssistTest(int v);
extern "C" void R0SetAimLog(int v);
extern "C" void R0SetLangOld(int v); extern "C" void R0SetLangSys(int v);
extern "C" void R0SetGyroTest(int v);
extern "C" void R0SetGyroZoomDiv(int v);
extern "C" void R0SetPtrDtMs(int v);extern "C" void R0SetOrphan(int v);
extern "C" void R0SetNoFree(int v);
extern "C" void R0SetTexNew(int v);
extern "C" void R0SetSyncAll(int v);
extern "C" void R0SetIAlign(int v);
extern "C" void R0SetXDelOld(int v);
extern "C" void R0SetXClamp(int v);
extern "C" void R0SetFarObj(int v);
extern "C" void R0SetXIdxDbg(int v);
extern "C" void R0SetGpuProbe(int v);
extern "C" void R0SetGpuFin(int v);
extern "C" void R0SetIgMovie(int on);
extern "C" void R0SetTestAskTrain(int on);
extern "C" void R0SetFlareLog(int on);
extern "C" void R0SetFlareOcc(int on);
extern "C" void R0SetFarHalf(int v);
extern "C" void R0SetNoWaterRefl(int v);
extern "C" float g_r0FolFar;
extern "C" float g_r0PropK, g_r0LeafK; extern "C" int g_r0PropDbg; extern "C" unsigned g_r0PropAMinDraw;
extern "C" void R0SetSceneLog(unsigned f);
extern "C" void R0SetSceneEvery(unsigned n);
extern "C" void R0SetTour(int); extern "C" void R0SetTourAB(int);
extern "C" unsigned g_r0FlareLogEvery;
extern "C" void R0SetClearMerge(int); int g_r0FlareMerge = 1; int g_r0FlarePvs = 0;
extern "C" void R0SetGcovDump(unsigned f);
extern "C" int g_r0SndCpu2; extern "C" int g_r0AdpcmOld; extern "C" int g_r0MixOld; extern "C" int g_r0MixCheck; extern "C" int g_r0SndPassLog;
extern "C" void R0SetLazyClear(int on);
extern "C" void R0SetLastStore(int on);
extern "C" void R0SetFlareNoZ(int on);
extern "C" void R0SetFlareVis(int on);
extern "C" void R0SetStretchFlip(int on);
extern "C" void R0SetLuaTest(float at);
extern "C" void R0SetLuaTestEvery(float s);
extern "C" { int g_r0DupTarget = 0; }
extern "C" { int g_r0AwardTest = -1; float g_r0AwardAt = 40.0f; }
extern "C" { int g_r0SoldInfAmmo = 0; int g_r0AmmoLog = 0; int g_r0PropBoundOld = 0; float g_r0CamJump = 0.0f, g_r0CamYaw = 0.0f, g_r0CamPitch = 0.0f; }
extern "C" { int g_r0PvsTest = 0; }
extern "C" int g_r0FlyTest = 0;
extern "C" void R0SetMt(int v);
extern "C" void R0SetFlareDrainTest(int v);
extern "C" void R0SetPoseChk(int on);
extern "C" int g_r0NoOmni;
extern "C" int g_r0ConUi;
extern "C" int g_r0PatcherMB;
extern "C" int vgl_r0_vbo_rebase;
extern "C" void R0SetBoneCorrupt(int f);
extern "C" void R0SetDrawList(int on);
extern "C" void R0SetCls(unsigned, unsigned);
extern "C" void R0SetNoSleep(int v);
extern "C" void R0SetCubeSkip(int v);
extern "C" void R0SetIdxCheck(int v);
extern "C" void R0SetDSFail(int v);
extern "C" void R0AddCapFrame(unsigned f);
extern "C" int g_r0RProf;
extern "C" int g_r0SndJobOld;
extern "C" int g_r0TriCopyOld;
extern "C" int g_r0BufHint, g_r0ProfThin, g_r0ProfAll, g_r0MapLazy, g_r0FxFast;
extern "C" int g_r0SimFast;
extern "C" { int g_r0StarOld = 0, g_r0StarJoinOld = 0, g_r0FogPowOld = 0; }
extern int g_r0ShKeyOld;
extern "C" { int g_r0LeafLazyOld = 0; unsigned g_r0LeafClasses = 0, g_r0LeafUpdates = 0, g_r0LeafParts = 0; }
extern "C" void R0SetAb(unsigned frame, const char* arm, unsigned count);
extern "C" void R0SetNoCap(int v);
extern "C" void R0SetCapFrame(int v);
extern "C" void R0SetClearProbe(int v);
extern "C" void R0SetCapProbe(int v);
extern "C" void R0SetSky(int v);
extern "C" void R0SetTerrain(int v);
extern "C" void R0SetFarClear(int v);
extern "C" void R0SetIface(int v);
extern int g_r0IfaceUntilSpawn;
extern int g_r0Diag;
extern "C" void R0SetListOff(int n);
extern "C" void R0SetAlwaysUpload(int on);
extern "C" void R0SetBufCheck(int on);
extern "C" void R0SetPerfOld(int on);
extern "C" void R0SetPerfNoTime(int on);
extern "C" void R0SetAutoCap(int on);extern "C" void R0SetTinyMipsOld(int on);

extern "C" void R0AtcAddRange(unsigned a, unsigned b);
extern "C" void R0SetPs2Cull(int v);
extern "C" void R0SetPs2Prop(int v);
extern "C" void R0SetPcLow(int v);
extern "C" void R0SetNoMip(int on);
extern "C" void R0SetNoXCache(int on);
extern "C" void R0SetZDiag(int on);
extern "C" void R0SetResetOld(int on);
extern "C" void R0SetBoneChk(int on);
extern "C" void R0SetMatOld(int on);

extern "C" void R0SetPrevChk(int on);

extern "C" void R0SetUbFix(int on);
extern "C" void R0UbNote(int kind, unsigned a, unsigned b);

extern "C" void R0SetConstChk(int on);
extern "C" void R0SetConstFull(int on);
extern "C" void R0SetConstBreak(int f);
extern "C" void R0SetBonePrev0(int on);
extern "C" void R0SetXCache(int on);
extern "C" void R0SetTexAsyncOld(int on);
extern "C" void R0SetScratchOld(int on);
extern "C" void R0SetIsolate(unsigned f);
extern "C" void R0SetIsoDraw(unsigned f);
extern "C" void R0SetIsoBlock(unsigned b);
extern "C" void R0SetIsoOff(unsigned o);
extern "C" void R0SetDrawTrace(unsigned f);
extern "C" void R0SetLoadScr(int v);
extern "C" void R0SetSkipPs(unsigned h);
extern "C" void R0SetIfaceNoDraw(int v);
extern "C" void R0SetFx(int v);
extern "C" void R0SetJoinIpTest(int v);
extern "C" void R0OnlineNoDirect(int v);
extern "C" void R0SetCullOff(int v);
extern "C" void R0SetForcePrelit(int v);
extern "C" void R0SetAlpha(int v);
extern "C" void R0SetSkyStars(int v);
extern "C" void R0SetTrace(int v);
extern "C" void R0DevlogFrame(unsigned frame);
extern "C" void R0DevlogEnd(void);
extern "C" int g_r0Shaders;

static FILE* g_log = 0;
static bool g_stdout = true;

static int s_logSlowMs = 0;
static int s_logBufferOld = 0;
static int g_stepLog = 0;
static int g_profLog = 0;
static int s_logPending = 0;
extern "C" double Stage2NowMs(void);

static int s_logAsync = 1;
static SceUID s_ringMtx = -1;
static SceUID s_ioMtx = -1;
static SceUID s_writerTid = -1;
static const unsigned kRing = 512u << 10;
static char* s_ring = 0;
static unsigned s_rHead = 0, s_rTail = 0;
static unsigned s_rDrop = 0, s_rDropRep = 0;
static FILE* s_asyncCsv = 0;
static unsigned RingUsed() { return s_rHead >= s_rTail ? s_rHead - s_rTail : kRing - s_rTail + s_rHead; }
static void RingPutBytes(const char* p, unsigned n)
{
    for (unsigned i = 0; i < n; ++i) { s_ring[s_rHead] = p[i]; s_rHead = (s_rHead + 1) % kRing; }
}
static bool RingPut(int stream, const char* p, unsigned n)
{
    if (n > 60000) n = 60000;
    bool ok = false;
    sceKernelLockMutex(s_ringMtx, 1, NULL);
    if (RingUsed() + n + 3 < kRing - 1)
    {
        const char h[3] = { (char)stream, (char)(n & 0xff), (char)(n >> 8) };
        RingPutBytes(h, 3);
        RingPutBytes(p, n);
        ok = true;
    }
    else ++s_rDrop;
    sceKernelUnlockMutex(s_ringMtx, 1);
    return ok;
}
static void RingDrain(void)
{
    static char s_chunk[64 << 10];
    sceKernelLockMutex(s_ioMtx, 1, NULL);
    bool wroteLog = false, wroteCsv = false;
    for (;;)
    {
        unsigned got = 0;
        sceKernelLockMutex(s_ringMtx, 1, NULL);

        while (s_rTail != s_rHead)
        {
            const unsigned n = (unsigned char)s_ring[(s_rTail + 1) % kRing] | ((unsigned char)s_ring[(s_rTail + 2) % kRing] << 8);
            if (got + n + 3 > sizeof(s_chunk)) break;
            for (unsigned i = 0; i < n + 3; ++i) s_chunk[got + i] = s_ring[(s_rTail + i) % kRing];
            s_rTail = (s_rTail + n + 3) % kRing;
            got += n + 3;
        }
        const unsigned drop = s_rDrop - s_rDropRep;
        s_rDropRep = s_rDrop;
        sceKernelUnlockMutex(s_ringMtx, 1);
        if (drop && g_log) { fprintf(g_log, "R0LOGASYNC dropped %u lines (ring full)\n", drop); wroteLog = true; }
        if (!got) break;
        for (unsigned o = 0; o < got;)
        {
            const int st = s_chunk[o];
            const unsigned n = (unsigned char)s_chunk[o + 1] | ((unsigned char)s_chunk[o + 2] << 8);
            FILE* f = st == 1 ? s_asyncCsv : g_log;
            if (f) { fwrite(s_chunk + o + 3, 1, n, f); if (st == 1) wroteCsv = true; else wroteLog = true; }
            o += n + 3;
        }
    }
    if (wroteLog && g_log) fflush(g_log);
    if (wroteCsv && s_asyncCsv) fflush(s_asyncCsv);
    sceKernelUnlockMutex(s_ioMtx, 1);
}
extern "C" void Stage4Log(const char* fmt, ...);
static int LogWriterMain(SceSize, void*)
{
    Stage4Log("LOGASYNC writer thread running");
    for (;;) { sceKernelDelayThread(50 * 1000); RingDrain(); }
    return 0;
}
static int s_failRc = 0;
static bool LogAsyncReady(void)
{
    if (!s_logAsync) return false;
    if (s_writerTid >= 0) return true;
    static int s_failed = 0, s_creating = 0;
    if (s_failed || s_creating) return false;
    s_creating = 1;
    s_ring = (char*)malloc(kRing);
    s_ringMtx = sceKernelCreateMutex("s4ring", 0, 0, NULL);
    s_ioMtx = sceKernelCreateMutex("s4logio", SCE_KERNEL_MUTEX_ATTR_RECURSIVE, 0, NULL);
    SceUID t = (s_ring && s_ringMtx >= 0 && s_ioMtx >= 0)
        ? sceKernelCreateThread("s4logw", LogWriterMain, 191  , 0x4000, 0, 0, NULL) : -1;
    if (t < 0 || sceKernelStartThread(t, 0, NULL) < 0) { s_failed = 1; s_failRc = (int)t; s_logAsync = 0; s_creating = 0; return false; }
    s_writerTid = t;
    s_creating = 0;
    return true;
}

extern "C" void R0LogCsv(FILE* f, const char* row)
{
    if (!f) return;
    if (LogAsyncReady()) { s_asyncCsv = f; RingPut(1, row, (unsigned)strlen(row)); }
    else fputs(row, f);
}

extern "C" void R0LogCsvClose(void)
{
    if (s_writerTid < 0) return;
    RingDrain();
    sceKernelLockMutex(s_ioMtx, 1, NULL);
    s_asyncCsv = 0;
    sceKernelUnlockMutex(s_ioMtx, 1);
}
extern "C" void R0LogSetSync(void) { if (s_writerTid >= 0) RingDrain(); s_logAsync = 0; }

extern "C" {

void Stage4LogOpen(void)
{
    if (!g_log)
    {

        static int s_rotChecked = 0;
        if (!s_rotChecked++)
        if (FILE* f = fopen("ux0:data/swbf2/decomp_log.txt", "rb"))
        {
            fseek(f, 0, SEEK_END);
            const long sz = ftell(f);
            fclose(f);
            if (sz > 32L * 1024 * 1024)
            {
                remove("ux0:data/swbf2/decomp_log_old.txt");
                rename("ux0:data/swbf2/decomp_log.txt", "ux0:data/swbf2/decomp_log_old.txt");
            }
        }
        g_log = fopen("ux0:data/swbf2/decomp_log.txt", "a");
        if (!g_log)
        {
            g_log = fopen("decomp_log.txt", "a");
        }
    }
}

void Stage4LogClose(void)
{
    if (s_writerTid >= 0) RingDrain();
    if (g_log)
    {
        fflush(g_log);
        fclose(g_log);
        g_log = 0;
    }
}

extern "C" void R0HitchAdd(int cat, double ms);
static SceUID s_logMtx = -1;
static void Stage4LogImpl(const char* buf);
static unsigned s_stepLines = 0;
int R0LogDropped(const char* fmt)
{
    if (fmt[0] == 'P') return !g_profLog && strncmp(fmt, "PROF", 4) == 0;
    return !g_stepLog && s_stepLines > 400 && fmt[0] == 'R' && (strncmp(fmt, "R0STEP", 6) == 0 || strncmp(fmt, "R0DEV", 5) == 0);
}
void Stage4Log(const char* fmt, ...)
{

    if (R0LogDropped(fmt)) return;
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (s_logMtx < 0) s_logMtx = sceKernelCreateMutex("s4log", SCE_KERNEL_MUTEX_ATTR_RECURSIVE, 0, NULL);
    const SceUInt64 r0ht0 = sceKernelGetProcessTimeWide();
    if (s_logMtx >= 0) sceKernelLockMutex(s_logMtx, 1, NULL);
    Stage4LogImpl(buf);
    if (s_logMtx >= 0) sceKernelUnlockMutex(s_logMtx, 1);
    R0HitchAdd(3, (double)(sceKernelGetProcessTimeWide() - r0ht0) / 1000.0);
}
static void Stage4LogImpl(const char* buf)
{

    if (!g_profLog && strncmp(buf, "PROF", 4) == 0) return;
    if (!g_stepLog && (strncmp(buf, "R0STEP", 6) == 0 || strncmp(buf, "R0DEV", 5) == 0))
    {
        if (++s_stepLines > 400) return;
    }
    if (!g_log)
    {
        Stage4LogOpen();
    }
    if (g_log && LogAsyncReady())
    {
        char line[1100];
        const int n = snprintf(line, sizeof(line), "%s\n", buf);
        RingPut(0, line, n > 0 && n < (int)sizeof(line) ? (unsigned)n : (unsigned)strlen(line));
    }
    else if (g_log)
    {
        if (s_ioMtx >= 0) sceKernelLockMutex(s_ioMtx, 1, NULL);
        if (s_failRc) { fprintf(g_log, "LOGASYNC writer thread FAILED %08x - synchronous log\n", (unsigned)s_failRc); s_failRc = 0; }
        fprintf(g_log, "%s\n", buf);
        if (s_ioMtx >= 0) sceKernelUnlockMutex(s_ioMtx, 1);
        int flushNow = s_logBufferOld;
        if (!flushNow)
        {

            static const char* const keep[] = {"FRAME", "STATUS", "PROF", "STATE", "BOOT", "EXIT", 0};
            for (int i = 0; keep[i]; ++i)
            {
                const size_t n = strlen(keep[i]);
                if (strncmp(buf, keep[i], n) == 0)
                {
                    flushNow = 1;
                    break;
                }
            }
            if (++s_logPending >= 32) flushNow = 1;
        }
        else
        {
            flushNow = 1;
        }
        if (flushNow)
        {
            fflush(g_log);
            s_logPending = 0;
            if (s_logSlowMs > 0)
            {
                const double t0 = Stage2NowMs();
                while (Stage2NowMs() - t0 < (double)s_logSlowMs)
                {

                }
            }
        }
    }

    Stage4StatusNote(buf);
    Stage4NetLine(buf);

    static int s_mirrored = 0;
    if (g_stdout && ++s_mirrored <= 400)
    {
        printf("%s\n", buf);
    }
}

}

extern "C" void R0SetRT(int on);
extern "C" void R0SetMsaa(int n);
extern "C" void R0SetRtScenes(int n);
extern "C" void R0SetRtDepth(int n);
extern "C" void R0SetRtTime(int n);
extern "C" void R0SetRtClip(int n);
extern "C" void R0SetRtSmall(int n);

static int g_r0opt[12] = { -1, -1, -1, 2, -1, -1, -1, 1, 1, -1, 50, 50 };
extern "C" int R0Opt(int i) { return (i >= 0 && i < 12) ? g_r0opt[i] : -1; }
#define STAGE4_CMD_PATH "ux0:data/swbf2/decomp_cmd.txt"
#define STAGE4_CMD_MAX  480

static char s_cmdLine[STAGE4_CMD_MAX] =

    "/norender /nomovies /nowait /nopregame /render /r0xlate";
static const char* s_cmdSource = "default";
extern "C" int g_r0UnbakedOld;
extern "C" int g_r0FadeLightOld, g_r0TreeLightOld;
extern "C" { extern int g_r0ZoomOld; extern float g_r0TestZoom; }
extern "C" int g_r0NearFadeOff, g_r0NearFadeAll;
extern "C" { int g_r0PopLog = 0; unsigned g_popFarPass, g_popFarPush, g_popFarNoLow, g_popFarFull, g_popNearToFar, g_popFarDrawn, g_popFarCand, g_popLodSkip[8], g_popLodDraw[8]; }

static float s_popR = 15.0f;
struct R0PopObj { const void* p; float x, y, z, r, a; char pass; signed char lod; };
static R0PopObj s_popCur[256], s_popPrev[256]; static int s_popNCur = 0, s_popNPrev = 0;
static float s_popCam[6]; static unsigned s_popFrame = 0, s_popLogs = 0;
static inline char R0PopCls(char c) { return c == 'f' ? 'F' : c; }
static void R0PopDesc(const char* what, const R0PopObj& o)
{
    const float dx = o.x - s_popCam[0], dy = o.y - s_popCam[1], dz = o.z - s_popCam[2];
    const float fwd = dx * s_popCam[3] + dy * s_popCam[4] + dz * s_popCam[5];
    const float d2 = dx * dx + dy * dy + dz * dz, side2 = d2 - fwd * fwd;
    Stage4Log("R0POPT f=%u %s %c lod=%d a=%.2f r=%.0f fwd=%.0f side=%.0f pos=%.0f,%.0f,%.0f p=%p", s_popFrame, what, o.pass, (int)o.lod,
              (double)o.a, (double)o.r, (double)fwd, (double)(side2 > 0.0f ? sqrtf(side2) : 0.0f), (double)o.x, (double)o.y, (double)o.z, o.p);
}
extern "C" void R0PopRec(const void* p, float x, float y, float z, float r, int pass, int lod, float a)
{
    if (r < s_popR || s_popNCur >= 256) return;
    R0PopObj& o = s_popCur[s_popNCur++]; o.p = p; o.x = x; o.y = y; o.z = z; o.r = r; o.a = a; o.pass = (char)pass; o.lod = (signed char)lod;
}
extern "C" void R0PopFrame(float cx, float cy, float cz, float fx, float fy, float fz)
{
    ++s_popFrame;
    if (s_popFrame > 30 && s_popLogs < 20000)
    {
        int n = 0;
        for (int i = 0; i < s_popNPrev && n < 40; ++i)
        {
            int j = 0; while (j < s_popNCur && !(s_popCur[j].p == s_popPrev[i].p && R0PopCls(s_popCur[j].pass) == R0PopCls(s_popPrev[i].pass))) ++j;
            if (j == s_popNCur) { R0PopDesc("OUT", s_popPrev[i]); ++n; }
            else if (s_popCur[j].lod != s_popPrev[i].lod) { R0PopDesc("SWAP", s_popCur[j]); ++n; }
        }
        for (int j = 0; j < s_popNCur && n < 40; ++j)
        {
            int i = 0; while (i < s_popNPrev && !(s_popPrev[i].p == s_popCur[j].p && R0PopCls(s_popPrev[i].pass) == R0PopCls(s_popCur[j].pass))) ++i;
            if (i == s_popNPrev) { R0PopDesc("IN", s_popCur[j]); ++n; }
        }
        s_popLogs += n;
    }
    memcpy(s_popPrev, s_popCur, sizeof(R0PopObj) * s_popNCur); s_popNPrev = s_popNCur; s_popNCur = 0;
    s_popCam[0] = cx; s_popCam[1] = cy; s_popCam[2] = cz; s_popCam[3] = fx; s_popCam[4] = fy; s_popCam[5] = fz;
}
static int s_r0DynResSet = 0;

static int StartsWithNoCase(const char* s, const char* prefix)
{
    while (*prefix)
    {
        char a = *s++;
        char b = *prefix++;
        if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
        if (a != b) return 0;
    }
    return 1;
}

static void ReadCmdFile(void)
{
    FILE* f = fopen(STAGE4_CMD_PATH, "r");
    char line[STAGE4_CMD_MAX];
    int lineno = 0;
    int foundLine = -1;
    if (!f)
    {
        s_cmdSource = "default (decomp_cmd.txt absent)";
        return;
    }
    while (fgets(line, sizeof(line), f))
    {
        char* p = line;
        char* e;
        int i;
        ++lineno;
        while (*p == ' ' || *p == '\t') ++p;
        e = p + strlen(p);
        while (e > p && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t')) --e;
        *e = '\0';
        if (!p[0] || p[0] == '#' || p[0] == ';') continue;
        if (p[0] != '/' && p[0] != '-') continue;
        if (foundLine >= 0)
        {
            Stage4Log("BOOT cmd file %s: line %d ignored (only line %d is used)",
                      STAGE4_CMD_PATH, lineno, foundLine);
            continue;
        }
        foundLine = lineno;
        if (StartsWithNoCase(p, "/norender"))
        {
            snprintf(s_cmdLine, sizeof(s_cmdLine), "%s", p);
        }
        else
        {
            snprintf(s_cmdLine, sizeof(s_cmdLine), "/norender %s", p);
            Stage4Log("BOOT cmd file %s: line %d has no /norender - prepended",
                      STAGE4_CMD_PATH, lineno);
        }

        for (i = 0; s_cmdLine[i]; ++i)
        {
            if (s_cmdLine[i] == '\t') s_cmdLine[i] = ' ';
        }
        {

            const char* pSlow = strstr(s_cmdLine, "logslow=");
            if (pSlow)
            {
                const int v = atoi(pSlow + 8);
                if (v > 0 && v <= 5000) s_logSlowMs = v;
            }
            if (strstr(s_cmdLine, "logbufferold")) s_logBufferOld = 1;
        }
    }
    fclose(f);
    if (foundLine >= 0)
    {
        s_cmdSource = "file";
        R0SetNoSleep(1);
        Stage4Log("BOOT cmd file %s: line %d used", STAGE4_CMD_PATH, foundLine);
        if (s_logSlowMs > 0)
        {
            Stage4Log("BOOT logslow=%d ms per flush (DECOMPMATCHEND harness stand-in)", s_logSlowMs);
        }
        Stage4Log("BOOT log %s", s_logBufferOld ? "logbufferold: fflush every line" :
                  "buffered: 32-line blocks + every FRAME/STATUS/PROF/STATE line");
    }
    else
    {
        s_cmdSource = "default (decomp_cmd.txt has no command-line line)";
    }
}

static void StripToken(char* s, const char* tok)
{
    size_t n = strlen(tok);
    char* from = s;
    char* p;
    while ((p = strstr(from, tok)) != NULL)
    {
        if (p[n] == ' ' || p[n] == '\0')
        {
            memmove(p, p + n, strlen(p + n) + 1);
            from = p;
        }
        else
        {

            from = p + n;
        }
    }
}

static void StripKeyValue(char* s, char* key, char* valueEnd)
{
    memmove(key, valueEnd, strlen(valueEnd) + 1);
}

extern "C" int g_r0Pld;
extern "C" int g_r0LitSame, g_r0SortTag;
extern "C" { extern int g_r0L2Warm, g_r0WarmTest; }
extern "C" int g_r0LitSame, g_r0SortTag, g_r0Pld2;
int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    Stage4LogOpen();

    Stage4Log("BOOT t=%.0f stage=main enter", Stage2NowMs());

    Stage4StatusInit();
    Stage4Log("BOOT t=%.0f stage=status channel up", Stage2NowMs());
    ReadCmdFile();
    Stage4Log("BOOT t=%.0f stage=cmdline read", Stage2NowMs());

    {
        const int before = scePowerGetArmClockFrequency(), gpuBefore = scePowerGetGpuClockFrequency();

        struct ClockBench { static unsigned Us(void) {
            volatile unsigned acc = 1; const SceUInt64 t0 = sceKernelGetProcessTimeWide();
            for (unsigned i = 0; i < 4000000u; ++i) acc = acc * 1664525u + i;
            return (unsigned)(sceKernelGetProcessTimeWide() - t0); } };
        const unsigned benchBefore = ClockBench::Us();
        if (strstr(s_cmdLine, "/r0noclock") == NULL)
        {
            scePowerSetArmClockFrequency(444);
            scePowerSetBusClockFrequency(222);
            scePowerSetGpuClockFrequency(222);
            scePowerSetGpuXbarClockFrequency(166);
        }
        else StripToken(s_cmdLine, "/r0noclock");
        const unsigned benchAfter = ClockBench::Us();
        Stage4Log("R0CLOCK bench %u us -> %u us (ratio %.2f)", benchBefore, benchAfter,
                  benchAfter ? (double)benchBefore / benchAfter : 0.0);
        Stage4Log("R0CLOCK arm %d->%d MHz bus %d gpu %d->%d xbar %d", before, scePowerGetArmClockFrequency(),
                  scePowerGetBusClockFrequency(), gpuBefore, scePowerGetGpuClockFrequency(),
                  scePowerGetGpuXbarClockFrequency());
    }
    Stage4Log("BOOT t=%.0f stage=clocks set", Stage2NowMs());

    int r0Render = 0;
    if (strstr(s_cmdLine, "/render") != NULL)
    {
        r0Render = 1;
        StripToken(s_cmdLine, "/render");
        R0SetPad(1);
    }
    {
        const char* oo = strstr(s_cmdLine, "/r0caps=");
        if (oo != NULL)
        {
            char num[1024]; int n = 0;
            const char* p = oo + 8;
            while (p[n] && p[n] != ' ' && n < 1023) { num[n] = p[n]; ++n; }
            num[n] = 0;
            for (char* t = strtok(num, ","); t; t = strtok(0, ",")) R0AddCapFrame((unsigned)atoi(t));
            StripKeyValue(s_cmdLine, (char*)oo, (char*)p + n);
        }
    }
    if (strstr(s_cmdLine, "/r0padscript") != NULL) { R0SetPadScript(1); StripToken(s_cmdLine, "/r0padscript"); }
    if (strstr(s_cmdLine, "/r0padold") != NULL) { R0SetPadOld(1); StripToken(s_cmdLine, "/r0padold"); }

    if (strstr(s_cmdLine, "/r0shellpad") != NULL) { R0SetShellPad(1); StripToken(s_cmdLine, "/r0shellpad"); }

    if (strstr(s_cmdLine, "/r0depthloss") != NULL) { R0SetDepthLoss(1); StripToken(s_cmdLine, "/r0depthloss"); }
    if (strstr(s_cmdLine, "/r0skyrb") != NULL) { R0SetSkyRb(1); StripToken(s_cmdLine, "/r0skyrb"); }
    if (char* q = strstr(s_cmdLine, "/r0poplog=")) { g_r0PopLog = atoi(q + 10); char t[24]; snprintf(t, sizeof(t), "/r0poplog=%d", g_r0PopLog); StripToken(s_cmdLine, t); }
    else if (strstr(s_cmdLine, "/r0poplog") != NULL) { g_r0PopLog = 1; StripToken(s_cmdLine, "/r0poplog"); }
    if (char* q = strstr(s_cmdLine, "/r0popr=")) { s_popR = (float)atoi(q + 8); char t[24]; snprintf(t, sizeof(t), "/r0popr=%d", (int)s_popR); StripToken(s_cmdLine, t); }
    if (strstr(s_cmdLine, "/r0tourab") != NULL) { R0SetTourAB(1); StripToken(s_cmdLine, "/r0tourab"); }
    { extern void R0SetTourSpin(float) __asm__("R0SetTourSpin"); const char* sl = strstr(s_cmdLine, "/r0tourspin="); if (sl) { R0SetTourSpin((float)atof(sl + 12)); char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(sl, " "), sl); StripToken(s_cmdLine, tk); } }
    { const char* sl = strstr(s_cmdLine, "/r0tour="); if (sl) { R0SetTour(atoi(sl + 8)); char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(sl, " "), sl); StripToken(s_cmdLine, tk); } }
    { const char* sl = strstr(s_cmdLine, "/r0sceneevery="); if (sl) { R0SetSceneEvery((unsigned)atoi(sl + 14)); char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(sl, " "), sl); StripToken(s_cmdLine, tk); } }
    { const char* sl = strstr(s_cmdLine, "/r0scenelog="); if (sl) { R0SetSceneLog((unsigned)atoi(sl + 12)); char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(sl, " "), sl); StripToken(s_cmdLine, tk); } }
    if (strstr(s_cmdLine, "/r0nolaststore") != NULL) { R0SetLastStore(0); StripToken(s_cmdLine, "/r0nolaststore"); }
    if (strstr(s_cmdLine, "/r0nolazyclear") != NULL) { R0SetLazyClear(0); StripToken(s_cmdLine, "/r0nolazyclear"); }
    if (strstr(s_cmdLine, "/r0noflareocc") != NULL) { R0SetFlareOcc(0); StripToken(s_cmdLine, "/r0noflareocc"); }
    if (strstr(s_cmdLine, "/r0flareocc") != NULL) { R0SetFlareOcc(1); StripToken(s_cmdLine, "/r0flareocc"); }
    if (strstr(s_cmdLine, "/r0flarelog") != NULL) { R0SetFlareLog(1); StripToken(s_cmdLine, "/r0flarelog"); }
    if (strstr(s_cmdLine, "/r0stretchflip") != NULL) { R0SetStretchFlip(1); StripToken(s_cmdLine, "/r0stretchflip"); }
    if (strstr(s_cmdLine, "/r0flarevis") != NULL) { R0SetFlareVis(1); StripToken(s_cmdLine, "/r0flarevis"); }
    if (strstr(s_cmdLine, "/r0flarenoz") != NULL) { R0SetFlareNoZ(1); StripToken(s_cmdLine, "/r0flarenoz"); }
    if (strstr(s_cmdLine, "/r0soldinfammo")) { g_r0SoldInfAmmo = 1; StripToken(s_cmdLine, "/r0soldinfammo"); }
    if (strstr(s_cmdLine, "/r0ammolog")) { g_r0AmmoLog = 1; StripToken(s_cmdLine, "/r0ammolog"); }
    if (strstr(s_cmdLine, "/r0propboundold")) { g_r0PropBoundOld = 1; StripToken(s_cmdLine, "/r0propboundold"); }
    { const char* cj = strstr(s_cmdLine, "/r0camjump="); if (cj) { sscanf(cj + 11, "%f,%f,%f", &g_r0CamJump, &g_r0CamYaw, &g_r0CamPitch); char tk[48]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(cj, " "), cj); StripToken(s_cmdLine, tk); } }
    if (strstr(s_cmdLine, "/r0duptarget")) { g_r0DupTarget = 1; StripToken(s_cmdLine, "/r0duptarget"); }
    { const char* lt = strstr(s_cmdLine, "/r0luatest="); if (lt) { R0SetLuaTest((float)atof(lt + 11)); { const char* cm = strpbrk(lt, ", "); if (cm && *cm == ',') R0SetLuaTestEvery((float)atof(cm + 1)); } char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(lt, " "), lt); StripToken(s_cmdLine, tk); } }
    { const char* at = strstr(s_cmdLine, "/r0awardtest="); if (at) { g_r0AwardTest = atoi(at + 13); const char* cm = strpbrk(at, ", "); if (cm && *cm == ',') g_r0AwardAt = (float)atof(cm + 1); char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(at, " "), at); StripToken(s_cmdLine, tk); } }
    { const char* pv = strstr(s_cmdLine, "/r0pvs="); if (pv) { g_r0PvsTest = atoi(pv + 7); char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(pv, " "), pv); StripToken(s_cmdLine, tk); } }
    if (strstr(s_cmdLine, "/r0flytest") != NULL) { g_r0FlyTest = 1; StripToken(s_cmdLine, "/r0flytest"); }
    if (strstr(s_cmdLine, "/r0asktrain") != NULL) { R0SetTestAskTrain(1); StripToken(s_cmdLine, "/r0asktrain"); }
    if (strstr(s_cmdLine, "/r0noigmovie") != NULL) { R0SetIgMovie(0); StripToken(s_cmdLine, "/r0noigmovie"); }
    { const char* ls = strstr(s_cmdLine, "/r0loadslow="); if (ls) { g_r0LoadSlow = (unsigned)atoi(ls + 12); char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(ls, " "), ls); StripToken(s_cmdLine, tk); } }
    if (strstr(s_cmdLine, "/r0noscis") != NULL) { vglSetSkipOpenMask(1); StripToken(s_cmdLine, "/r0noscis"); }
    if (strstr(s_cmdLine, "/r0simhash") != NULL) { R0SetSimHash(1); StripToken(s_cmdLine, "/r0simhash"); }
    if (strstr(s_cmdLine, "/r0wrapbug") != NULL) { R0SetWrapBug(1); StripToken(s_cmdLine, "/r0wrapbug"); }
    if (strstr(s_cmdLine, "/r0noskyfade") != NULL) { R0SetSkyFade(0); StripToken(s_cmdLine, "/r0noskyfade"); }
    if (const char* sl = strstr(s_cmdLine, "/r0skydbg=")) { R0SetSkyDbg(atoi(sl + 10)); char tk[32]; int n = 10; memcpy(tk, sl, 10); while (n < 31 && sl[n] >= '0' && sl[n] <= '9') { tk[n] = sl[n]; ++n; } tk[n] = 0; StripToken(s_cmdLine, tk); }
    if (const char* sl = strstr(s_cmdLine, "/r0slice=")) { R0SetSliceAt((unsigned)atoi(sl + 9)); char tk[32]; int n = 9; memcpy(tk, sl, 9); while (n < 31 && sl[n] >= '0' && sl[n] <= '9') { tk[n] = sl[n]; ++n; } tk[n] = 0; StripToken(s_cmdLine, tk); }
    if (strstr(s_cmdLine, "/r0fogtwice") != NULL) { g_r0FogTwice = 1; StripToken(s_cmdLine, "/r0fogtwice"); }
    if (strstr(s_cmdLine, "/r0noterrmerge") != NULL) { g_r0NoTerrMerge = 1; StripToken(s_cmdLine, "/r0noterrmerge"); }
    if (strstr(s_cmdLine, "/r0nosunorder") != NULL) { g_r0NoSunOrder = 1; StripToken(s_cmdLine, "/r0nosunorder"); }
    if (const char* sl = strstr(s_cmdLine, "/r0blurtest=")) { g_r0BlurTest = atoi(sl + 12); char tk[32]; int n = 12; memcpy(tk, sl, 12); while (n < 31 && sl[n] >= '0' && sl[n] <= '9') { tk[n] = sl[n]; ++n; } tk[n] = 0; StripToken(s_cmdLine, tk); }
    if (const char* sl = strstr(s_cmdLine, "/r0quitafter=")) { R0SetQuitAfter(atoi(sl + 13)); char tk[32]; int n = 13; memcpy(tk, sl, 13); while (n < 31 && sl[n] >= '0' && sl[n] <= '9') { tk[n] = sl[n]; ++n; } tk[n] = 0; StripToken(s_cmdLine, tk); }
    { char* q = strstr(s_cmdLine, "/r0launch=");
      if (q) { char m[64]; int n = 0; char* e = q + 10; while (*e && *e != ' ' && n < 63) m[n++] = *e++; m[n] = 0;
               R0SetLaunch(m); memmove(q, e, strlen(e) + 1); } }
    if (strstr(s_cmdLine, "/r0conmenu") != NULL) StripToken(s_cmdLine, "/r0conmenu");
    if (strstr(s_cmdLine, "/r0noconmenu") != NULL) StripToken(s_cmdLine, "/r0noconmenu"); else R0SetConMenu(1);

    if (strstr(s_cmdLine, "/r0vitactl") != NULL) StripToken(s_cmdLine, "/r0vitactl");
    if (strstr(s_cmdLine, "/r0novitactl") != NULL) StripToken(s_cmdLine, "/r0novitactl"); else R0SetVitaCtl(1);

    if (strstr(s_cmdLine, "/r0vitaaim") != NULL) StripToken(s_cmdLine, "/r0vitaaim");
    if (strstr(s_cmdLine, "/r0novitaaim") != NULL) StripToken(s_cmdLine, "/r0novitaaim"); else R0SetVitaAim(1);
    if (strstr(s_cmdLine, "/r0testsaves") != NULL) { R0SetTestSaves(1); StripToken(s_cmdLine, "/r0testsaves"); }
    if (strstr(s_cmdLine, "/r0assisttest=2") != NULL) { R0SetAssistTest(2); StripToken(s_cmdLine, "/r0assisttest=2"); }
    if (strstr(s_cmdLine, "/r0assisttest") != NULL) { R0SetAssistTest(1); StripToken(s_cmdLine, "/r0assisttest"); }
    if (strstr(s_cmdLine, "/r0aimlog") != NULL) { R0SetAimLog(1); StripToken(s_cmdLine, "/r0aimlog"); }
    if (strstr(s_cmdLine, "/r0gyrozoomdiv") != NULL) { R0SetGyroZoomDiv(1); StripToken(s_cmdLine, "/r0gyrozoomdiv"); }
    if (strstr(s_cmdLine, "/r0langold") != NULL) { R0SetLangOld(1); StripToken(s_cmdLine, "/r0langold"); }
    if (const char* p = strstr(s_cmdLine, "/r0syslang="))
    {
        char tok[24];
        const int v = atoi(p + 11);
        R0SetLangSys(v);
        snprintf(tok, sizeof tok, "/r0syslang=%d", v);
        StripToken(s_cmdLine, tok);
    }
    if (strstr(s_cmdLine, "/r0gyrotest") != NULL) { R0SetGyroTest(1); StripToken(s_cmdLine, "/r0gyrotest"); }

    {
        const char* oo = strstr(s_cmdLine, "/r0ptrdt=");
        if (oo != NULL)
        {
            const int ms = atoi(oo + 9);
            R0SetPtrDtMs(ms);
            StripKeyValue(s_cmdLine, (char*)oo, (char*)oo + 9 + strspn(oo + 9, "0123456789"));
        }
    }

    if (strstr(s_cmdLine, "/r0dsfail") != NULL) { R0SetDSFail(1); StripToken(s_cmdLine, "/r0dsfail"); }
    if (strstr(s_cmdLine, "/r0shaders") != NULL)
    {
        g_r0Shaders = 1;
        StripToken(s_cmdLine, "/r0shaders");
    }

    if (strstr(s_cmdLine, "/r0notrans") != NULL) { R0SetColMajor(0); StripToken(s_cmdLine, "/r0notrans"); }
    if (strstr(s_cmdLine, "/r0flat") != NULL) { R0SetFlat(1); StripToken(s_cmdLine, "/r0flat"); }
    if (strstr(s_cmdLine, "/r0diag") != NULL) { R0SetDiag(1); StripToken(s_cmdLine, "/r0diag"); }

    if (strstr(s_cmdLine, "/r0idx") != NULL) { R0SetIdx(1); StripToken(s_cmdLine, "/r0idx"); }
    {
        const char* oo = strstr(s_cmdLine, "/r0skip=");
        if (oo != NULL)
        {
            char num[32]; int n = 0;
            const char* p = oo + 8;
            while (p[n] && p[n] != ' ' && n < 31) { num[n] = p[n]; ++n; }
            num[n] = 0;
            int lo = 0, hi = 0;
            if (sscanf(num, "%d-%d", &lo, &hi) == 2) R0SetSkip(lo, hi);
            StripKeyValue(s_cmdLine, (char*)oo, (char*)p + n);
        }
    }
    {
        const char* oo = strstr(s_cmdLine, "/r0one=");
        if (oo != NULL)
        {
            char num[16]; int n = 0;
            const char* p = oo + 7;
            while (p[n] && p[n] != ' ' && n < 15) { num[n] = p[n]; ++n; }
            num[n] = 0;
            R0SetOne(atoi(num));
            StripKeyValue(s_cmdLine, (char*)oo, (char*)p + n);
        }
    }
    {

        const char* oo = strstr(s_cmdLine, "/r0wedge=");
        if (oo != NULL)
        {
            char num[16]; int n = 0;
            const char* p = oo + 9;
            while (p[n] && p[n] != ' ' && n < 15) { num[n] = p[n]; ++n; }
            num[n] = 0;
            R0SetWedge(atoi(num));
            StripKeyValue(s_cmdLine, (char*)oo, (char*)p + n);
        }
    }
    {

        char* wl = strstr(s_cmdLine, "/r0wedges=");
        if (wl != NULL)
        {
            char* q = wl + 10;
            while (*q && *q != ' ')
            {
                R0AddWedge(atoi(q));
                while (*q && *q != ' ' && *q != ',') ++q;
                if (*q == ',') ++q;
            }
            char* e = q;
            memmove(wl, e, strlen(e) + 1);
        }
    }

    if (strstr(s_cmdLine, "/r0idxcheck") != NULL) { R0SetIdxCheck(1); StripToken(s_cmdLine, "/r0idxcheck"); }
    if (strstr(s_cmdLine, "/r0cubeskip") != NULL) { R0SetCubeSkip(1); StripToken(s_cmdLine, "/r0cubeskip"); }
    if (strstr(s_cmdLine, "/r0gpuprobe") != NULL) { R0SetGpuProbe(1); StripToken(s_cmdLine, "/r0gpuprobe"); }
    if (strstr(s_cmdLine, "/r0nogpufin") != NULL) { R0SetGpuFin(0); StripToken(s_cmdLine, "/r0nogpufin"); }
    if (strstr(s_cmdLine, "/r0gpufin") != NULL) { R0SetGpuFin(1); StripToken(s_cmdLine, "/r0gpufin"); }
    if (strstr(s_cmdLine, "/r0dispcap") != NULL) { R0SetCapDisp(1); StripToken(s_cmdLine, "/r0dispcap"); }

    if (strstr(s_cmdLine, "/r0loadscr") != NULL) { R0SetLoadScr(1); StripToken(s_cmdLine, "/r0loadscr"); }
    if (strstr(s_cmdLine, "/r0noloadscr") != NULL) { g_r0NoLoadScr = 1; StripToken(s_cmdLine, "/r0noloadscr"); }
    if (strstr(s_cmdLine, "/r0pcsky") != NULL) { R0SetConsoleSky(-1); StripToken(s_cmdLine, "/r0pcsky"); }
    { const char* q = strstr(s_cmdLine, "/r0pose="); float x, y, z, w;
      if (q && sscanf(q + 8, "%f,%f,%f,%f", &x, &y, &z, &w) == 4) { R0SetPose(x, y, z, w); const char* e = q; while (*e && *e != ' ') ++e; char tok[96]; snprintf(tok, sizeof(tok), "%.*s", (int)(e - q), q); StripToken(s_cmdLine, tok); } }
    { const char* q = strstr(s_cmdLine, "/r0pb="); unsigned mb;
      if (q && sscanf(q + 6, "%u", &mb) == 1) { R0SetPB(mb); char tok[24]; snprintf(tok, sizeof(tok), "/r0pb=%u", mb); StripToken(s_cmdLine, tok); } }
    if (strstr(s_cmdLine, "/r0atlast") != NULL) { R0SetATLast(1); StripToken(s_cmdLine, "/r0atlast"); }
    if (strstr(s_cmdLine, "/r0farlate") != NULL) { R0SetFarLate(1); StripToken(s_cmdLine, "/r0farlate"); }
    if (strstr(s_cmdLine, "/r0sflip") != NULL) { R0SetStaticFlip(1); StripToken(s_cmdLine, "/r0sflip"); }
    if (strstr(s_cmdLine, "/r0nofarlate") != NULL) { R0SetFarLate(0); StripToken(s_cmdLine, "/r0nofarlate"); }
    if (strstr(s_cmdLine, "/r0noskylate") != NULL) { R0SetSkyLate(0); StripToken(s_cmdLine, "/r0noskylate"); }
    if (strstr(s_cmdLine, "/r0cpuverify") != NULL) { R0SetCpuVerify(1); StripToken(s_cmdLine, "/r0cpuverify"); }
    if (strstr(s_cmdLine, "/r0fixclk") != NULL) { R0SetFixClk(1); StripToken(s_cmdLine, "/r0fixclk"); }
    if (strstr(s_cmdLine, "/r0cpuold") != NULL) { R0SetCpuOld(1); StripToken(s_cmdLine, "/r0cpuold"); }
    if (strstr(s_cmdLine, "/r0rtvpold") != NULL) { R0SetRtVpOld(1); StripToken(s_cmdLine, "/r0rtvpold"); }
    if (strstr(s_cmdLine, "/r0nowaterpre") != NULL) { R0SetWaterPre(0); StripToken(s_cmdLine, "/r0nowaterpre"); }
    { const char* ff = strstr(s_cmdLine, "/r0propdbg="); if (ff) { g_r0PropDbg = atoi(ff + 11); char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(ff, " "), ff); StripToken(s_cmdLine, tk); } }
    { const char* ff = strstr(s_cmdLine, "/r0propamin="); if (ff) { g_r0PropAMinDraw = (unsigned)atoi(ff + 12); char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(ff, " "), ff); StripToken(s_cmdLine, tk); } }
    { const char* ff = strstr(s_cmdLine, "/r0propk="); if (ff) { g_r0PropK = (float)atof(ff + 9); char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(ff, " "), ff); StripToken(s_cmdLine, tk); } }
    { const char* ff = strstr(s_cmdLine, "/r0leafk="); if (ff) { g_r0LeafK = (float)atof(ff + 9); char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(ff, " "), ff); StripToken(s_cmdLine, tk); } }
    { const char* ff = strstr(s_cmdLine, "/r0folfar="); if (ff) { g_r0FolFar = (float)atof(ff + 10); char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(ff, " "), ff); StripToken(s_cmdLine, tk); } }
    if (strstr(s_cmdLine, "/r0farhalf") != NULL) { R0SetFarHalf(1); StripToken(s_cmdLine, "/r0farhalf"); }
    if (strstr(s_cmdLine, "/r0vglprof") != NULL) { vgl_r0_prof = 1; StripToken(s_cmdLine, "/r0vglprof"); }
    if (strstr(s_cmdLine, "/r0nosflip") != NULL) { R0SetStaticFlip(0); StripToken(s_cmdLine, "/r0nosflip"); }
    if (strstr(s_cmdLine, "/r0noproj") != NULL) { R0SetNoProj(1); StripToken(s_cmdLine, "/r0noproj"); }

    if (strstr(s_cmdLine, "/r0clothstep") != NULL) { R0SetClothMode(1); StripToken(s_cmdLine, "/r0clothstep"); }
    if (strstr(s_cmdLine, "/r0herotest") != NULL) { R0SetHeroTest(1); StripToken(s_cmdLine, "/r0herotest"); }
    if (strstr(s_cmdLine, "/r0noaddon") != NULL) { R0SetAddonFix(0); StripToken(s_cmdLine, "/r0noaddon"); }
    if (strstr(s_cmdLine, "/r0addonfix") != NULL) { R0SetAddonFix(1); StripToken(s_cmdLine, "/r0addonfix"); }

    if (strstr(s_cmdLine, "/r0filelog") != NULL) { R0SetFileLog(1); StripToken(s_cmdLine, "/r0filelog"); }

    if (strstr(s_cmdLine, "/r0nolan") != NULL) { R0SetLan(0); StripToken(s_cmdLine, "/r0nolan"); }
    if (strstr(s_cmdLine, "/r0lan") != NULL) { R0SetLan(1); StripToken(s_cmdLine, "/r0lan"); }
    if (strstr(s_cmdLine, "/r0atdepth") != NULL) { R0SetATDepth(1); StripToken(s_cmdLine, "/r0atdepth"); }
    if (strstr(s_cmdLine, "/r0atfirst") != NULL) { R0SetATLast(0); StripToken(s_cmdLine, "/r0atfirst"); }
    if (strstr(s_cmdLine, "/r0bilin") != NULL) { R0SetBilin(1); StripToken(s_cmdLine, "/r0bilin"); }
    if (strstr(s_cmdLine, "/r0fadelog") != NULL) { R0SetFadeLog(1); StripToken(s_cmdLine, "/r0fadelog"); }

    { extern int g_r0HaloSplit; if (strstr(s_cmdLine, "/r0halonosplit") != NULL) { g_r0HaloSplit = 0; StripToken(s_cmdLine, "/r0halonosplit"); } }
    { extern int g_r0SunClear; if (strstr(s_cmdLine, "/r0nosunclear") != NULL) { g_r0SunClear = 0; StripToken(s_cmdLine, "/r0nosunclear"); } }
    { extern int g_r0HaloSplit; if (strstr(s_cmdLine, "/r0halosplitall") != NULL) { g_r0HaloSplit = 2; StripToken(s_cmdLine, "/r0halosplitall"); } }
    { extern int g_r0HaloOld, g_r0HaloSplit; if (strstr(s_cmdLine, "/r0haloold") != NULL) { g_r0HaloOld = 1; g_r0HaloSplit = 0; StripToken(s_cmdLine, "/r0haloold"); } }
    { extern int g_r0HaloProbe; const char* sl = strstr(s_cmdLine, "/r0haloprobe="); if (sl) { g_r0HaloProbe = atoi(sl + 13); char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(sl, " "), sl); StripToken(s_cmdLine, tk); } }
    { extern int g_r0FlareOne; if (strstr(s_cmdLine, "/r0flareone") != NULL) { g_r0FlareOne = 1; StripToken(s_cmdLine, "/r0flareone"); } }

    { extern int g_r0NoFogOld; if (strstr(s_cmdLine, "/r0fogold") != NULL) { g_r0NoFogOld = 1; StripToken(s_cmdLine, "/r0fogold"); } }
    { extern int g_r0LightFewOld; if (strstr(s_cmdLine, "/r0lightfewold") != NULL) { g_r0LightFewOld = 1; StripToken(s_cmdLine, "/r0lightfewold"); } }
    if (strstr(s_cmdLine, "/r0fxopt") != NULL) { extern int g_r0PartCropOld, g_r0LightFewOld, g_r0LightSegOld, g_r0NoFogOld; g_r0PartCropOld = g_r0LightFewOld = g_r0LightSegOld = g_r0NoFogOld = 0; StripToken(s_cmdLine, "/r0fxopt"); }
    { extern int g_r0HazeOld; if (strstr(s_cmdLine, "/r0hazeold") != NULL) { g_r0HazeOld = 1; StripToken(s_cmdLine, "/r0hazeold"); } }
    { extern int g_r0PartCropOld, g_r0PartCropThr; if (strstr(s_cmdLine, "/r0partcrop2") != NULL) { g_r0PartCropOld = 0; g_r0PartCropThr = 510; StripToken(s_cmdLine, "/r0partcrop2"); } }
    { extern int g_r0PartCropOld; if (strstr(s_cmdLine, "/r0partcrop") != NULL) { g_r0PartCropOld = 0; StripToken(s_cmdLine, "/r0partcrop"); } }
    { extern int g_r0NoFlashPass; if (strstr(s_cmdLine, "/r0noflashpass") != NULL) { g_r0NoFlashPass = 1; StripToken(s_cmdLine, "/r0noflashpass"); } }
    { extern int g_r0PartAb; if (strstr(s_cmdLine, "/r0partab") != NULL) { g_r0PartAb = 1; StripToken(s_cmdLine, "/r0partab"); } }
    { extern int g_r0SubTest; if (strstr(s_cmdLine, "/r0subton") != NULL) { g_r0SubTest = 1; StripToken(s_cmdLine, "/r0subton"); } }
    { extern int g_r0ShaStress; if (strstr(s_cmdLine, "/r0shastress") != NULL) { g_r0ShaStress = 1; StripToken(s_cmdLine, "/r0shastress"); } }
    { extern int g_r0RealAddon; if (strstr(s_cmdLine, "/r0realaddon") != NULL) { g_r0RealAddon = 1; StripToken(s_cmdLine, "/r0realaddon"); } }
    { extern int g_r0PsFill; if (strstr(s_cmdLine, "/r0psfill") != NULL) { g_r0PsFill = 1; StripToken(s_cmdLine, "/r0psfill"); } }
    { extern int g_r0ShaMemOld; if (strstr(s_cmdLine, "/r0shamemold") != NULL) { g_r0ShaMemOld = 1; StripToken(s_cmdLine, "/r0shamemold"); } }
    { extern int g_r0PsTest; if (strstr(s_cmdLine, "/r0pstest") != NULL) { g_r0PsTest = 1; StripToken(s_cmdLine, "/r0pstest"); } }
    { extern int g_r0FogPsOld; if (strstr(s_cmdLine, "/r0fogvs") != NULL) { g_r0FogPsOld = 0; StripToken(s_cmdLine, "/r0fogvs"); } }
    { extern int g_r0Cost; if (strstr(s_cmdLine, "/r0costall") != NULL) { g_r0Cost = 1; StripToken(s_cmdLine, "/r0costall"); } }
    { extern int g_r0LightFewOld; if (strstr(s_cmdLine, "/r0lightfew") != NULL) { g_r0LightFewOld = 0; StripToken(s_cmdLine, "/r0lightfew"); } }
    { extern int g_r0LightSegOld; if (strstr(s_cmdLine, "/r0lightseg") != NULL) { g_r0LightSegOld = 0; StripToken(s_cmdLine, "/r0lightseg"); } }
    { extern int g_r0NoFogOld; if (strstr(s_cmdLine, "/r0nofog") != NULL) { g_r0NoFogOld = 0; StripToken(s_cmdLine, "/r0nofog"); } }
    { extern int g_r0LcBad; if (strstr(s_cmdLine, "/r0lcbad") != NULL) { g_r0LcBad = 1; StripToken(s_cmdLine, "/r0lcbad"); } }
    { extern int g_r0PartZeroOld; if (strstr(s_cmdLine, "/r0partzero") != NULL) { g_r0PartZeroOld = 0; StripToken(s_cmdLine, "/r0partzero"); } }
    { extern int g_r0LightClipOld; if (strstr(s_cmdLine, "/r0lightclipold") != NULL) { g_r0LightClipOld = 1; StripToken(s_cmdLine, "/r0lightclipold"); } }
    { const char* q = strstr(s_cmdLine, "/r0fxload="); unsigned a, b, c, d = 0xFFFFFFFFu;
      if (q && sscanf(q + 10, "%u,%u,%u,%u", &a, &b, &c, &d) >= 3) { R0SetFxLoad(a, b, c, d); const char* e = q; while (*e && *e != ' ') ++e; char tok[96]; snprintf(tok, sizeof(tok), "%.*s", (int)(e - q), q); StripToken(s_cmdLine, tok); } }
    if (strstr(s_cmdLine, "/r0poselog") != NULL) { R0SetPoseLog(1); StripToken(s_cmdLine, "/r0poselog"); }
    if (strstr(s_cmdLine, "/r0consky") != NULL) { R0SetConsoleSky(1); StripToken(s_cmdLine, "/r0consky"); }
    if (char* q = strstr(s_cmdLine, "/r0simraw=")) { R0SetSimRaw(atoi(q + 10)); char* e = q; while (*e && *e != ' ') ++e; StripKeyValue(s_cmdLine, q, e); }
    if (char* q = strstr(s_cmdLine, "/r0simdump=")) {  unsigned a = 1, b = 0; sscanf(q + 11, "%u,%u", &a, &b); R0SetSimDump(a, b); char* e = q; while (*e && *e != ' ') ++e; StripKeyValue(s_cmdLine, q, e); }
    if (char* q = strstr(s_cmdLine, "/r0hulltest=")) { extern int g_r0HullTest; g_r0HullTest = atoi(q + 12); char* e = q; while (*e && *e != ' ') ++e; StripKeyValue(s_cmdLine, q, e); }
    if (char* q = strstr(s_cmdLine, "/r0flip=")) { R0SetFlip(q + 8); char* e = q; while (*e && *e != ' ') ++e; StripKeyValue(s_cmdLine, q, e); }
    { extern int g_r0ConstOld; if (strstr(s_cmdLine, "/r0constold") != NULL) { g_r0ConstOld = 1; StripToken(s_cmdLine, "/r0constold"); } }
    { extern int g_r0FlatTex, g_r0FogOnBake;
      if (strstr(s_cmdLine, "/r0fogonold")) { g_r0FogOnBake = 0; StripToken(s_cmdLine, "/r0fogonold"); }
      if (strstr(s_cmdLine, "/r0atbakeold")) { R0SetATSpecial(0); StripToken(s_cmdLine, "/r0atbakeold"); }
      const bool all = strstr(s_cmdLine, "/r0psopt") != NULL; if (all) StripToken(s_cmdLine, "/r0psopt");
      if (all || strstr(s_cmdLine, "/r0flattex")) { g_r0FlatTex = 1; StripToken(s_cmdLine, "/r0flattex"); }
      if (all || strstr(s_cmdLine, "/r0fogon")) { g_r0FogOnBake = 1; StripToken(s_cmdLine, "/r0fogon"); }
      if (all || strstr(s_cmdLine, "/r0atbake")) { R0SetATSpecial(1); StripToken(s_cmdLine, "/r0atbake"); } }
    { extern int g_r0WarmMake; if (strstr(s_cmdLine, "/r0warmmake") != NULL) { g_r0WarmMake = 1; StripToken(s_cmdLine, "/r0warmmake"); } }
    if (strstr(s_cmdLine, "/r0pshalf") != NULL) { { extern int g_r0PsHalf; g_r0PsHalf = 1; } StripToken(s_cmdLine, "/r0pshalf"); }
    if (strstr(s_cmdLine, "/r0matsort") != NULL) { R0SetDepthSort(0); StripToken(s_cmdLine, "/r0matsort"); }
    if (strstr(s_cmdLine, "/r0depthsort") != NULL) { R0SetDepthSort(1); StripToken(s_cmdLine, "/r0depthsort"); }
    if (strstr(s_cmdLine, "/r0unifold") != NULL) { extern int vgl_r0_unif_old; vgl_r0_unif_old = 1; StripToken(s_cmdLine, "/r0unifold"); }

    if (strstr(s_cmdLine, "/r0poolstat") != NULL) { extern int g_r0PoolStat; g_r0PoolStat = 1; StripToken(s_cmdLine, "/r0poolstat"); }
    {
        const char* pc = strstr(s_cmdLine, "/r0poolcap=");
        if (pc != NULL)
        {
            extern int g_r0PoolCapKB; g_r0PoolCapKB = atoi(pc + 11);
            char tok[32]; int n = 0; tok[n++] = '/'; tok[n] = 0;
            const char* q = pc + 1;
            while (*q && *q != ' ' && n < 31) tok[n++] = *q++;
            tok[n] = 0;
            StripToken(s_cmdLine, tok);
        }
    }
    if (strstr(s_cmdLine, "/r0flaredrain") != NULL) { R0SetFlareDrainTest(1); StripToken(s_cmdLine, "/r0flaredrain"); }
    if (strstr(s_cmdLine, "/r0mt=0") != NULL) { R0SetMt(0); StripToken(s_cmdLine, "/r0mt=0"); }
    if (strstr(s_cmdLine, "/r0mt=1") != NULL) { R0SetMt(1); StripToken(s_cmdLine, "/r0mt=1"); }
    if (strstr(s_cmdLine, "/r0mt=2") != NULL) { R0SetMt(2); StripToken(s_cmdLine, "/r0mt=2"); }
    if (strstr(s_cmdLine, "/r0xidxdbg") != NULL) { R0SetXIdxDbg(1); StripToken(s_cmdLine, "/r0xidxdbg"); }
    if (strstr(s_cmdLine, "/r0farobjab") != NULL) { R0SetFarObj(2); StripToken(s_cmdLine, "/r0farobjab"); }
    if (strstr(s_cmdLine, "/r0nofarobj") != NULL) { R0SetFarObj(0); StripToken(s_cmdLine, "/r0nofarobj"); }
    if (strstr(s_cmdLine, "/r0xnoclamp") != NULL) { R0SetXClamp(0); StripToken(s_cmdLine, "/r0xnoclamp"); }
    if (strstr(s_cmdLine, "/r0xclamp") != NULL) { R0SetXClamp(1); StripToken(s_cmdLine, "/r0xclamp"); }
    if (strstr(s_cmdLine, "/r0xidxsel") != NULL) { R0SetXlateIdxSel(1); StripToken(s_cmdLine, "/r0xidxsel"); }
    if (strstr(s_cmdLine, "/r0xlatetest") != NULL) { R0SetXlateTest(1); StripToken(s_cmdLine, "/r0xlatetest"); }
    if (strstr(s_cmdLine, "/r0xlate") != NULL) { R0SetXlate(1); StripToken(s_cmdLine, "/r0xlate"); }
    if (strstr(s_cmdLine, "/r0nocap") != NULL) { R0SetNoCap(1); StripToken(s_cmdLine, "/r0nocap"); }
    {

        const char* cf = strstr(s_cmdLine, "/r0capframe=");
        if (cf != NULL)
        {
            char num[16]; int n = 0;
            const char* p = cf + 12;
            while (p[n] && p[n] != ' ' && n < 15) { num[n] = p[n]; ++n; }
            num[n] = 0;
            R0SetCapFrame(atoi(num));
            StripKeyValue(s_cmdLine, (char*)cf, (char*)p + n);
        }
    }
    if (strstr(s_cmdLine, "/r0clearprobe") != NULL) { R0SetClearProbe(1); StripToken(s_cmdLine, "/r0clearprobe"); }
    if (strstr(s_cmdLine, "/r0cap") != NULL) { R0SetCapProbe(1); StripToken(s_cmdLine, "/r0cap"); }

    {

        int ft = 1, lr = 0, sp = 1;
        if (strstr(s_cmdLine, "/r0nofarterr") != NULL) { ft = 0; StripToken(s_cmdLine, "/r0nofarterr"); }
        if (strstr(s_cmdLine, "/r0farlowresab") != NULL) { lr = 2; StripToken(s_cmdLine, "/r0farlowresab"); }
        if (strstr(s_cmdLine, "/r0farlowres") != NULL) { lr = 1; StripToken(s_cmdLine, "/r0farlowres"); }
        if (strstr(s_cmdLine, "/r0noskypart") != NULL) { sp = 0; StripToken(s_cmdLine, "/r0noskypart"); }
        R0SetPerfSw(ft, lr, sp);
        if (strstr(s_cmdLine, "/r0discardall") != NULL) { R0SetDiscardAll(1); StripToken(s_cmdLine, "/r0discardall"); }
        if (strstr(s_cmdLine, "/r0maskfull") != NULL) { R0SetMaskFull(1); StripToken(s_cmdLine, "/r0maskfull"); }
    }
    if (strstr(s_cmdLine, "/r0nosky") != NULL) { R0SetSky(0); StripToken(s_cmdLine, "/r0nosky"); }
    if (strstr(s_cmdLine, "/r0noterr") != NULL) { R0SetTerrain(0); StripToken(s_cmdLine, "/r0noterr"); }
    if (strstr(s_cmdLine, "/r0nofarclear") != NULL) { R0SetFarClear(0); StripToken(s_cmdLine, "/r0nofarclear"); }
    if (strstr(s_cmdLine, "/r0noiface") != NULL) { R0SetIface(0); StripToken(s_cmdLine, "/r0noiface"); }
    if (const char* dt = strstr(s_cmdLine, "/r0drawtrace="))
    {
        R0SetDrawTrace((unsigned)atoi(dt + 13));
        char tok[40]; int n = 0; while (dt[n] && dt[n] != ' ' && n < 39) { tok[n] = dt[n]; ++n; } tok[n] = 0;
        StripToken(s_cmdLine, tok);
    }
    if (const char* sp = strstr(s_cmdLine, "/r0skipps="))
    {
        const char* q = sp + 10;
        while (*q && *q != ' ')
        {
            char* e = 0;
            R0SetSkipPs((unsigned)strtoul(q, &e, 16));
            if (!e || e == q) break;
            q = (*e == ',') ? e + 1 : e;
        }
        char tok[300]; int n = 0; while (sp[n] && sp[n] != ' ' && n < 299) { tok[n] = sp[n]; ++n; } tok[n] = 0;
        StripToken(s_cmdLine, tok);
    }
    if (const char* dv = strstr(s_cmdLine, "/r0vsrc="))
    {
        R0SetDumpVs((unsigned)strtoul(dv + 8, 0, 16));
        char tok[40]; int n = 0; while (dv[n] && dv[n] != ' ' && n < 39) { tok[n] = dv[n]; ++n; } tok[n] = 0;
        StripToken(s_cmdLine, tok);
    }
    if (const char* is = strstr(s_cmdLine, "/r0isolate="))
    {
        R0SetIsolate((unsigned)atoi(is + 11));
        char tok[40]; int n = 0; while (is[n] && is[n] != ' ' && n < 39) { tok[n] = is[n]; ++n; } tok[n] = 0;
        StripToken(s_cmdLine, tok);
    }
    if (const char* id = strstr(s_cmdLine, "/r0isodraw="))
    {
        R0SetIsoDraw((unsigned)atoi(id + 11));

        const char* end = strchr(id, ' ');
        const char* bl = strchr(id + 11, ':');
        if (bl && (!end || bl < end))
        {
            R0SetIsoBlock((unsigned)atoi(bl + 1));
            const char* of = strchr(bl + 1, ':');
            if (of && (!end || of < end)) R0SetIsoOff((unsigned)atoi(of + 1));
        }
        char tok[40]; int n = 0; while (id[n] && id[n] != ' ' && n < 39) { tok[n] = id[n]; ++n; } tok[n] = 0;
        StripToken(s_cmdLine, tok);
    }
    if (strstr(s_cmdLine, "/r0ifacenodraw") != NULL) { R0SetIfaceNoDraw(1); StripToken(s_cmdLine, "/r0ifacenodraw"); }
    {
        static const char* kNoList[] = { "/r0nolist2", "/r0nolist8", "/r0nolist9", "/r0nolist6", "/r0nolist7" };
        static const int kNoListN[] = { 2, 8, 9, 6, 7 };
        for (int i = 0; i < 5; ++i)
            if (strstr(s_cmdLine, kNoList[i]) != NULL) { R0SetListOff(kNoListN[i]); StripToken(s_cmdLine, kNoList[i]); }
    }
    if (strstr(s_cmdLine, "/r0xdelold") != NULL) { R0SetXDelOld(1); StripToken(s_cmdLine, "/r0xdelold"); }
    if (strstr(s_cmdLine, "/r0ialign") != NULL) { R0SetIAlign(1); StripToken(s_cmdLine, "/r0ialign"); }
    if (strstr(s_cmdLine, "/r0orphan") != NULL) { R0SetOrphan(1); StripToken(s_cmdLine, "/r0orphan"); }

    if (strstr(s_cmdLine, "/r0nofree") != NULL) { R0SetNoFree(1); StripToken(s_cmdLine, "/r0nofree"); }
    if (strstr(s_cmdLine, "/r0texnew") != NULL) { R0SetTexNew(1); StripToken(s_cmdLine, "/r0texnew"); }
    if (strstr(s_cmdLine, "/r0xnodel") != NULL) { R0SetXDelOld(0); StripToken(s_cmdLine, "/r0xnodel"); }
    if (strstr(s_cmdLine, "/r0syncall") != NULL) { R0SetSyncAll(1); StripToken(s_cmdLine, "/r0syncall"); }
    if (strstr(s_cmdLine, "/r0alwaysupload") != NULL) { R0SetAlwaysUpload(1); StripToken(s_cmdLine, "/r0alwaysupload"); }
    if (strstr(s_cmdLine, "/r0bufcheck") != NULL) { R0SetBufCheck(1); StripToken(s_cmdLine, "/r0bufcheck"); }

    if (strstr(s_cmdLine, "/r0xlold") != NULL) { R0SetPerfOld(1); StripToken(s_cmdLine, "/r0xlold"); }
    if (strstr(s_cmdLine, "/r0glcount") != NULL) { R0SetGlCount(1); StripToken(s_cmdLine, "/r0glcount"); }
    { extern int g_r0Sm1Early; if (strstr(s_cmdLine, "/r0atearly") != NULL) { g_r0Sm1Early = 1; StripToken(s_cmdLine, "/r0atearly"); } if (strstr(s_cmdLine, "/r0noatearly") != NULL) { g_r0Sm1Early = 0; StripToken(s_cmdLine, "/r0noatearly"); } }
    if (strstr(s_cmdLine, "/r0noclearmerge") != NULL) { R0SetClearMerge(0); StripToken(s_cmdLine, "/r0noclearmerge"); }
    if (strstr(s_cmdLine, "/r0noflaremerge") != NULL) { g_r0FlareMerge = 0; StripToken(s_cmdLine, "/r0noflaremerge"); }
    if (strstr(s_cmdLine, "/r0flarepvscheck") != NULL) { g_r0FlarePvs = 2; g_r0FlareLogEvery = 30; StripToken(s_cmdLine, "/r0flarepvscheck"); }
    if (strstr(s_cmdLine, "/r0flarepvs") != NULL) { g_r0FlarePvs = 1; StripToken(s_cmdLine, "/r0flarepvs"); }
    if (strstr(s_cmdLine, "/r0noflareclr2") != NULL) { R0SetFlareClr2(0); StripToken(s_cmdLine, "/r0noflareclr2"); }
    if (strstr(s_cmdLine, "/r0noflarebatch") != NULL) { R0SetFlareBatch(0); StripToken(s_cmdLine, "/r0noflarebatch"); }
    { if (strstr(s_cmdLine, "/r0atlcensus") != NULL) { R0SetAtlCensus(1); StripToken(s_cmdLine, "/r0atlcensus"); } }
    { extern int g_r0CmpOld; if (strstr(s_cmdLine, "/r0cmpold") != NULL) { g_r0CmpOld = 1; StripToken(s_cmdLine, "/r0cmpold"); } }
    { extern int g_unifDedup; if (strstr(s_cmdLine, "/r0nounifdedup") != NULL) { g_unifDedup = 0; StripToken(s_cmdLine, "/r0nounifdedup"); } }
    if (strstr(s_cmdLine, "/r0noglcache") != NULL) { R0SetGlCache(0); StripToken(s_cmdLine, "/r0noglcache"); }
    if (strstr(s_cmdLine, "/r0glcache") != NULL) { R0SetGlCache(1); StripToken(s_cmdLine, "/r0glcache"); }

    if (strstr(s_cmdLine, "/r0glsafe") != NULL) { R0SetGlSafe(1); StripToken(s_cmdLine, "/r0glsafe"); }
    if (strstr(s_cmdLine, "/r0glsafedry") != NULL) { R0SetGlSafe(1); R0SetGlSafeDry(1); StripToken(s_cmdLine, "/r0glsafedry"); }

    if (strstr(s_cmdLine, "/r0itemcount") != NULL) { R0SetItemCount(1); StripToken(s_cmdLine, "/r0itemcount"); }
    if (strstr(s_cmdLine, "/r0itemfast") != NULL) { R0SetItemFast(1); StripToken(s_cmdLine, "/r0itemfast"); }
    if (strstr(s_cmdLine, "/r0itemverify") != NULL) { R0SetItemVerify(1); StripToken(s_cmdLine, "/r0itemverify"); }
    if (strstr(s_cmdLine, "/r0perftimers") != NULL) { R0SetPerfNoTime(0); StripToken(s_cmdLine, "/r0perftimers"); }
    if (strstr(s_cmdLine, "/r0perfoff") != NULL) { R0SetPerfNoTime(1); StripToken(s_cmdLine, "/r0perfoff"); }
    if (strstr(s_cmdLine, "/r0texasyncold") != NULL) { R0SetTexAsyncOld(1); StripToken(s_cmdLine, "/r0texasyncold"); }
    if (strstr(s_cmdLine, "/r0scratchold") != NULL) { R0SetScratchOld(1); StripToken(s_cmdLine, "/r0scratchold"); }
    if (strstr(s_cmdLine, "/r0autocap") != NULL) { R0SetAutoCap(1); StripToken(s_cmdLine, "/r0autocap"); }

    {
        char* m = strstr(s_cmdLine, "/r0atcf=");
        if (m)
        {
            char buf[160]; int n = 0;
            const char* q = m + 8;
            while (*q && *q != ' ' && *q != '/' && n < 159) buf[n++] = *q++;
            buf[n] = 0;
            for (char* tok = strtok(buf, ","); tok; tok = strtok(0, ","))
            {
                unsigned a = 0, b = 0;
                char* dash = strchr(tok, '-');
                if (dash) { *dash = 0; a = (unsigned)atoi(tok); b = (unsigned)atoi(dash + 1); }
                else a = b = (unsigned)atoi(tok);
                if (a) R0AtcAddRange(a, b ? b : a);
            }
            char* e = m; while (*e && *e != ' ') ++e;
            memmove(m, e, strlen(e) + 1);
            Stage4Log("R0ATCF parsed");
        }
    }
    if (strstr(s_cmdLine, "/r0ps2cull") != NULL) { R0SetPs2Cull(1); StripToken(s_cmdLine, "/r0ps2cull"); }
    if (strstr(s_cmdLine, "/r0ps2prop") != NULL) { R0SetPs2Prop(1); StripToken(s_cmdLine, "/r0ps2prop"); }
    if (strstr(s_cmdLine, "/r0pclow") != NULL) { R0SetPcLow(1); StripToken(s_cmdLine, "/r0pclow"); }
    if (strstr(s_cmdLine, "/r0steplog") != NULL) { g_stepLog = 1; StripToken(s_cmdLine, "/r0steplog"); }
    {

        char* o = strstr(s_cmdLine, "/r0opt=");
        if (o)
        {
            static const char* kNames[] = { "hdr", "shadow", "water", "terrain", "particle", "specular", "bump",
                                            "distortion", "motionblur", "texdetail", "farscene", "nearfade" };
            char buf[256]; int n = 0;
            const char* q = o + 7;
            while (*q && *q != ' ' && n < 255) buf[n++] = *q++;
            buf[n] = 0;
            for (char* tok = strtok(buf, ","); tok; tok = strtok(0, ","))
            {
                char* c = strchr(tok, ':'); if (!c) continue; *c = 0;
                for (int i = 0; i < 12; ++i) if (!strcmp(tok, kNames[i])) g_r0opt[i] = atoi(c + 1);
            }
            memmove(o, q, strlen(q) + 1);
            Stage4Log("R0OPT hdr=%d shadow=%d water=%d terrain=%d particle=%d specular=%d bump=%d distortion=%d motionblur=%d texdetail=%d farscene=%d nearfade=%d",
                      g_r0opt[0], g_r0opt[1], g_r0opt[2], g_r0opt[3], g_r0opt[4], g_r0opt[5], g_r0opt[6], g_r0opt[7], g_r0opt[8], g_r0opt[9], g_r0opt[10], g_r0opt[11]);
        }
    }
    if (strstr(s_cmdLine, "/r0rttime2") != NULL) { R0SetRtTime(2); StripToken(s_cmdLine, "/r0rttime2"); }
    if (strstr(s_cmdLine, "/r0rttime") != NULL) { R0SetRtTime(1); StripToken(s_cmdLine, "/r0rttime"); }
    {
        char* m = strstr(s_cmdLine, "/r0rtclip=");
        if (m) { R0SetRtClip(atoi(m + 10)); char* e = m; while (*e && *e != ' ') ++e; memmove(m, e, strlen(e) + 1); }
    }
    {
        char* m = strstr(s_cmdLine, "/r0rtsmall=");
        if (m) { R0SetRtSmall(atoi(m + 11)); char* e = m; while (*e && *e != ' ') ++e; memmove(m, e, strlen(e) + 1); }
    }
    if (strstr(s_cmdLine, "/r0rtnostore") != NULL) { R0SetRtStoreDepth(0); StripToken(s_cmdLine, "/r0rtnostore"); }
    if (strstr(s_cmdLine, "/r0pcgc") != NULL) { R0SetConGc(0); StripToken(s_cmdLine, "/r0pcgc"); }
    if (strstr(s_cmdLine, "/r0rtdepth") != NULL) { R0SetRtDepth(1); StripToken(s_cmdLine, "/r0rtdepth"); }
    if (strstr(s_cmdLine, "/r0rt") != NULL) { R0SetRT(1); StripToken(s_cmdLine, "/r0rt"); }
    {
        char* m = strstr(s_cmdLine, "/r0msaa=");
        if (m) { R0SetMsaa(atoi(m + 8)); char* e = m; while (*e && *e != ' ') ++e; memmove(m, e, strlen(e) + 1); }
    }
    {
        char* m = strstr(s_cmdLine, "/r0scenes=");
        if (m) { R0SetRtScenes(atoi(m + 10)); char* e = m; while (*e && *e != ' ') ++e; memmove(m, e, strlen(e) + 1); }
    }
    if (strstr(s_cmdLine, "/r0nocache") != NULL) { R0SetNoXCache(1); StripToken(s_cmdLine, "/r0nocache"); }
    if (strstr(s_cmdLine, "/r0zdiag") != NULL) { R0SetZDiag(1); StripToken(s_cmdLine, "/r0zdiag"); }
    if (strstr(s_cmdLine, "/r0resetold") != NULL) { R0SetResetOld(1); StripToken(s_cmdLine, "/r0resetold"); }
    if (const char* bc = strstr(s_cmdLine, "/r0bonecorrupt=")) { R0SetBoneCorrupt(atoi(bc + 15)); char* w = (char*)bc; char* e = w; while (*e && *e != ' ') ++e; memmove(w, e, strlen(e) + 1); }
    { unsigned l = 0, k = 0; const char* q; char tk[32];
      if ((q = strstr(s_cmdLine, "/r0clslog=")) != NULL) { l = (unsigned)atoi(q + 10); snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(q, " "), q); StripToken(s_cmdLine, tk); }
      if ((q = strstr(s_cmdLine, "/r0clsskip=")) != NULL) { k = (unsigned)atoi(q + 11); snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(q, " "), q); StripToken(s_cmdLine, tk); }
      if (l || k) R0SetCls(l, k); }
    if (strstr(s_cmdLine, "/r0drawlist") != NULL) { R0SetDrawList(1); StripToken(s_cmdLine, "/r0drawlist"); }
    { if (strstr(s_cmdLine, "/r0vboabs")) { vgl_r0_vbo_rebase = 0; StripToken(s_cmdLine, "/r0vboabs"); } }
    { const char* t = strstr(s_cmdLine, "/r0sp="); if (t) { g_r0PatcherMB = atoi(t + 6); char tok[16]; snprintf(tok, sizeof(tok), "/r0sp=%d", g_r0PatcherMB); StripToken(s_cmdLine, tok); } }
    { extern int g_r0Sm1Trim; if (strstr(s_cmdLine, "/r0notrim") != NULL) { g_r0Sm1Trim = 0; StripToken(s_cmdLine, "/r0notrim"); } }
    { extern int g_warmOld; if (strstr(s_cmdLine, "/r0warmold") != NULL) { g_warmOld = 1; StripToken(s_cmdLine, "/r0warmold"); } }
    { const char* gd = strstr(s_cmdLine, "/r0gcovdump="); if (gd) { R0SetGcovDump((unsigned)atoi(gd + 12)); char tk[32]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(gd, " "), gd); StripToken(s_cmdLine, tk); } }
    if (const char* ab = strstr(s_cmdLine, "/r0ab="))
    {
        unsigned f = 0, cnt = 1; char arm[24] = "none";
        sscanf(ab, "/r0ab=%u,%23[a-z0-9],%u", &f, arm, &cnt);
        R0SetAb(f, arm, cnt);
        char tok[48]; int n = 0;
        while (ab[n] && ab[n] != ' ' && n < 47) { tok[n] = ab[n]; ++n; }
        tok[n] = 0;
        StripToken(s_cmdLine, tok);
    }
    { extern int g_r0SyncSh; if (strstr(s_cmdLine, "/r0syncsh") != NULL) { g_r0SyncSh = 1; StripToken(s_cmdLine, "/r0syncsh"); } }
    { if (strstr(s_cmdLine, "/r0logsync") != NULL) { R0LogSetSync(); StripToken(s_cmdLine, "/r0logsync"); } }
    { extern int g_r0NoShipCache; if (strstr(s_cmdLine, "/r0noshipcache") != NULL) { g_r0NoShipCache = 1; StripToken(s_cmdLine, "/r0noshipcache"); } }
    { extern int g_r0NoTexWarm; if (strstr(s_cmdLine, "/r0notexwarm") != NULL) { g_r0NoTexWarm = 1; StripToken(s_cmdLine, "/r0notexwarm"); } }
    if (strstr(s_cmdLine, "/r0importold")) { extern int g_r0ImportOld; g_r0ImportOld = 1; StripToken(s_cmdLine, "/r0importold"); }
    if (strstr(s_cmdLine, "/r0packsync")) { extern int g_r0PackSync; g_r0PackSync = 1; StripToken(s_cmdLine, "/r0packsync"); }
    { const char* t = strstr(s_cmdLine, "/r0hitch="); if (t) { const int v = atoi(t + 9); R0SetHitchMs(v); char tok[20]; snprintf(tok, sizeof(tok), "/r0hitch=%d", v); StripToken(s_cmdLine, tok); } }
    { extern int g_r0TexWarmMs; const char* t = strstr(s_cmdLine, "/r0texwarm="); if (t) { const int v = atoi(t + 11); g_r0TexWarmMs = v; { extern int g_r0NoTexWarm; g_r0NoTexWarm = (v <= 0); } char tok[24]; snprintf(tok, sizeof(tok), "/r0texwarm=%d", v); StripToken(s_cmdLine, tok); } }
    { if (strstr(s_cmdLine, "/r0pcui") != NULL) { g_r0ConUi = 0; Stage4Log("R0CONUI off: PC menu art"); StripToken(s_cmdLine, "/r0pcui"); } }
    { if (strstr(s_cmdLine, "/r0noomni") != NULL) { g_r0NoOmni = 1; Stage4Log("R0NOOMNI on (token seen)"); StripToken(s_cmdLine, "/r0noomni"); } }
    if (strstr(s_cmdLine, "/r0bonechk") != NULL) { R0SetBoneChk(1); R0SetPoseChk(1); StripToken(s_cmdLine, "/r0bonechk"); }

    if (strstr(s_cmdLine, "/r0constchk") != NULL) { R0SetConstChk(1); StripToken(s_cmdLine, "/r0constchk"); }
    if (strstr(s_cmdLine, "/r0constfull") != NULL) { R0SetConstFull(1); StripToken(s_cmdLine, "/r0constfull"); }
    if (char* cb = strstr(s_cmdLine, "/r0constbreak="))
    {
        R0SetConstBreak(atoi(cb + 14));
        char* e = cb; while (*e && *e != ' ') ++e;
        memmove(cb, e, strlen(e) + 1);
    }

    {
        const char* ff = strstr(s_cmdLine, "/r0forcefade");
        if (ff != NULL)
        {
            int v = 1;
            const char* p = ff + 12;
            if (*p == '=')
            {
                v = atoi(p + 1);
                ++p;
                while (*p >= '0' && *p <= '9') ++p;
            }
            extern int g_r0ForceFade; g_r0ForceFade = v;
            StripKeyValue(s_cmdLine, (char*)ff, (char*)p);
        }
    }

    if (strstr(s_cmdLine, "/r0prevchk") != NULL) { R0SetPrevChk(1); StripToken(s_cmdLine, "/r0prevchk"); }

    if (strstr(s_cmdLine, "/r0ubfix") != NULL) { R0SetUbFix(1); StripToken(s_cmdLine, "/r0ubfix"); }

    if (strstr(s_cmdLine, "/r0ubbreak") != NULL) { R0SetUbFix(1); R0UbNote(2, 200u, 33u); StripToken(s_cmdLine, "/r0ubbreak"); }
    if (strstr(s_cmdLine, "/r0matold") != NULL) { R0SetMatOld(1); StripToken(s_cmdLine, "/r0matold"); }
    if (strstr(s_cmdLine, "/r0boneprev0w") != NULL) { R0SetBonePrev0(2); StripToken(s_cmdLine, "/r0boneprev0w"); }
    else if (strstr(s_cmdLine, "/r0boneprev0") != NULL) { R0SetBonePrev0(1); StripToken(s_cmdLine, "/r0boneprev0"); }
    if (strstr(s_cmdLine, "/r0mipsq") != NULL) { R0SetMipSqOnly(1); StripToken(s_cmdLine, "/r0mipsq"); }
    if (strstr(s_cmdLine, "/r0texwatch") != NULL) { R0SetTexWatch(1); StripToken(s_cmdLine, "/r0texwatch"); }
    if (strstr(s_cmdLine, "/r0mipcolor") != NULL) { R0SetMipColor(1); StripToken(s_cmdLine, "/r0mipcolor"); }
    if (strstr(s_cmdLine, "/r0mips") != NULL) { R0SetLvl0Only(0); StripToken(s_cmdLine, "/r0mips"); }
    if (strstr(s_cmdLine, "/r0skipat") != NULL) { R0SetSkipAT(1); StripToken(s_cmdLine, "/r0skipat"); }
    if (strstr(s_cmdLine, "/r0atopaque") != NULL) { R0SetATOpaque(1); StripToken(s_cmdLine, "/r0atopaque"); }
    if (strstr(s_cmdLine, "/r0atcheap") != NULL) { R0SetATCheap(1); StripToken(s_cmdLine, "/r0atcheap"); }
    if (strstr(s_cmdLine, "/r0atbranch") != NULL) { R0SetATSpecial(0); StripToken(s_cmdLine, "/r0atbranch"); }
    if (strstr(s_cmdLine, "/r0atpre=1") != NULL) { R0SetATPre(1); StripToken(s_cmdLine, "/r0atpre=1"); }
    if (strstr(s_cmdLine, "/r0atpre=0") != NULL) { R0SetATPre(0); StripToken(s_cmdLine, "/r0atpre=0"); }

    if (strstr(s_cmdLine, "/r0atpreprobe") != NULL) { R0SetATPreProbe(1); StripToken(s_cmdLine, "/r0atpreprobe"); }
    if (strstr(s_cmdLine, "/r0atprefail") != NULL) { R0SetATPreFail(1); StripToken(s_cmdLine, "/r0atprefail"); }
    if (strstr(s_cmdLine, "/r0atprecheck") != NULL) { R0SetATPreCheck(1); StripToken(s_cmdLine, "/r0atprecheck"); }
    if (char* sf = strstr(s_cmdLine, "/r0scene="))
    {
        R0SetSceneFactor((float)atof(sf + 9));
        char* e = sf + 9; while (*e && *e != ' ') ++e;
        StripKeyValue(s_cmdLine, sf, e);
    }
    if (char* bd = strstr(s_cmdLine, "/r0blurdbg=")) { extern int g_r0BlurDbgSet(int); g_r0BlurDbgSet(atoi(bd + 11)); bd[0] = ' '; }
    if (strstr(s_cmdLine, "/r0stretchlog") != NULL) { R0SetStretchLog(1); StripToken(s_cmdLine, "/r0stretchlog"); }
    if (strstr(s_cmdLine, "/r0postrt") != NULL) { R0SetPostRt(1); StripToken(s_cmdLine, "/r0postrt"); }
    if (strstr(s_cmdLine, "/r0texdump2") != NULL) { R0SetTexDump(2); StripToken(s_cmdLine, "/r0texdump2"); }
    if (strstr(s_cmdLine, "/r0texdump") != NULL) { R0SetTexDump(1); StripToken(s_cmdLine, "/r0texdump"); }

    vglSetCpuSwizzle(strstr(s_cmdLine, "/r0dmaswz") == NULL);
    StripToken(s_cmdLine, "/r0dmaswz"); StripToken(s_cmdLine, "/r0cpuswz");
    if (strstr(s_cmdLine, "/r0rtlazy=0") != NULL) { R0SetRtLazy(0); StripToken(s_cmdLine, "/r0rtlazy=0"); }
    if (char* dr = strstr(s_cmdLine, "/r0dynres="))
    {
        s_r0DynResSet = 1;
        R0SetDynRes(atoi(dr + 10));
        char* e = dr + 10; while (*e && *e != ' ') ++e;
        StripKeyValue(s_cmdLine, dr, e);
    }
    if (char* wr = strstr(s_cmdLine, "/r0wres="))
    {
        s_r0DynResSet = 1;
        R0SetWres(atoi(wr + 8));
        char* e = wr + 8; while (*e && *e != ' ') ++e;
        StripKeyValue(s_cmdLine, wr, e);
    }

    if (char* tm = strstr(s_cmdLine, "/r0textmin="))
    {
        extern int g_r0TextMin;
        g_r0TextMin = atoi(tm + 11);
        char* e = tm + 11; while (*e && *e != ' ') ++e;
        StripKeyValue(s_cmdLine, tm, e);
    }

    if (strstr(s_cmdLine, "/r0fontcaps") != NULL)
    {
        extern int g_r0FontCaps;
        g_r0FontCaps = 1;
        Stage4Log("R0CONUIFONT caps: /r0fontcaps on (lowercase glyph slots -> capitals)");
        StripToken(s_cmdLine, "/r0fontcaps");
    }
    if (strstr(s_cmdLine, "/r0nocap") != NULL) { R0SetCap30(0); StripToken(s_cmdLine, "/r0nocap"); }

    { extern int g_r0NoMspLock, g_r0MemGuard; if (strstr(s_cmdLine, "/r0nomsplock") != NULL) { g_r0NoMspLock = 1; StripToken(s_cmdLine, "/r0nomsplock"); } if (strstr(s_cmdLine, "/r0memguard") != NULL) { g_r0MemGuard = 1; StripToken(s_cmdLine, "/r0memguard"); } }
    { extern int g_r0RtFreeOld; if (strstr(s_cmdLine, "/r0rtfreeold") != NULL) { g_r0RtFreeOld = 1; StripToken(s_cmdLine, "/r0rtfreeold"); } }
    { extern int g_r0PldAb; if (strstr(s_cmdLine, "/r0pldab") != NULL) { g_r0PldAb = 1; StripToken(s_cmdLine, "/r0pldab"); } }
    { if (strstr(s_cmdLine, "/r0fxold") != NULL) { g_r0BufHint = g_r0ProfThin = g_r0MapLazy = g_r0FxFast = 0; StripToken(s_cmdLine, "/r0fxold"); } }
    { if (strstr(s_cmdLine, "/r0bufhintold") != NULL) { g_r0BufHint = 0; StripToken(s_cmdLine, "/r0bufhintold"); } }
    { if (strstr(s_cmdLine, "/r0profthinold") != NULL) { g_r0ProfThin = 0; StripToken(s_cmdLine, "/r0profthinold"); } }
    { if (strstr(s_cmdLine, "/r0maplazyold") != NULL) { g_r0MapLazy = 0; StripToken(s_cmdLine, "/r0maplazyold"); } }
    { if (strstr(s_cmdLine, "/r0fxfastold") != NULL) { g_r0FxFast = 0; StripToken(s_cmdLine, "/r0fxfastold"); } }
    { if (strstr(s_cmdLine, "/r0tricopyold") != NULL) { g_r0TriCopyOld = 1; StripToken(s_cmdLine, "/r0tricopyold"); } }
    { if (strstr(s_cmdLine, "/r0l2warmold") != NULL) { g_r0L2Warm = 0; StripToken(s_cmdLine, "/r0l2warmold"); }
      if (strstr(s_cmdLine, "/r0l2warmsim") != NULL) { g_r0L2Warm = 1; StripToken(s_cmdLine, "/r0l2warmsim"); }
      if (strstr(s_cmdLine, "/r0l2warmdraw") != NULL) { g_r0L2Warm = 2; StripToken(s_cmdLine, "/r0l2warmdraw"); }
      if (strstr(s_cmdLine, "/r0l2warmon") != NULL) { g_r0L2Warm = 3; StripToken(s_cmdLine, "/r0l2warmon"); }
      if (strstr(s_cmdLine, "/r0warmtest") != NULL) { g_r0WarmTest = 1; StripToken(s_cmdLine, "/r0warmtest"); } }
    { if (strstr(s_cmdLine, "/r0leaflazyold") != NULL) { g_r0LeafLazyOld = 1; StripToken(s_cmdLine, "/r0leaflazyold"); } }
    { if (strstr(s_cmdLine, "/r0sndjobold") != NULL) { g_r0SndJobOld = 1; StripToken(s_cmdLine, "/r0sndjobold"); } }
    { if (strstr(s_cmdLine, "/r0litsameold") != NULL) { g_r0LitSame = 0; StripToken(s_cmdLine, "/r0litsameold"); } }
    { if (strstr(s_cmdLine, "/r0pld2old") != NULL) { g_r0Pld2 = 0; StripToken(s_cmdLine, "/r0pld2old"); } }
    { if (strstr(s_cmdLine, "/r0sorttagold") != NULL) { g_r0SortTag = 0; StripToken(s_cmdLine, "/r0sorttagold"); } }
    { extern int g_r0NoOccl; if (strstr(s_cmdLine, "/r0occlold") != NULL) { g_r0NoOccl = 0; StripToken(s_cmdLine, "/r0occlold"); } }
    { extern int g_r0LightReuse, g_r0ShadReg, g_r0ScenePld;
      if (strstr(s_cmdLine, "/r0lreuseold") != NULL) { g_r0LightReuse = 0; StripToken(s_cmdLine, "/r0lreuseold"); }
      if (strstr(s_cmdLine, "/r0shadregold") != NULL) { g_r0ShadReg = 0; StripToken(s_cmdLine, "/r0shadregold"); }
      if (strstr(s_cmdLine, "/r0scenepldold") != NULL) { g_r0ScenePld = 0; StripToken(s_cmdLine, "/r0scenepldold"); }
      if (strstr(s_cmdLine, "/r0lreuse") != NULL) { g_r0LightReuse = 1; StripToken(s_cmdLine, "/r0lreuse"); }
      if (strstr(s_cmdLine, "/r0shadreg") != NULL) { g_r0ShadReg = 1; StripToken(s_cmdLine, "/r0shadreg"); }
      if (strstr(s_cmdLine, "/r0scenepld") != NULL) { g_r0ScenePld = 1; StripToken(s_cmdLine, "/r0scenepld"); } }
    { extern int g_r0RecOld, g_r0PlayOld, g_r0RecVerify;
      if (strstr(s_cmdLine, "/r0recold") != NULL) { g_r0RecOld = 1; StripToken(s_cmdLine, "/r0recold"); }
      if (strstr(s_cmdLine, "/r0playold") != NULL) { g_r0PlayOld = 1; StripToken(s_cmdLine, "/r0playold"); }
      if (strstr(s_cmdLine, "/r0recverify") != NULL) { g_r0RecVerify = 1; StripToken(s_cmdLine, "/r0recverify"); } }
    { if (strstr(s_cmdLine, "/r0shkeyold") != NULL) { g_r0ShKeyOld = 1; StripToken(s_cmdLine, "/r0shkeyold"); } }
    { if (strstr(s_cmdLine, "/r0fogpowold") != NULL) { g_r0FogPowOld = 1; StripToken(s_cmdLine, "/r0fogpowold"); } }
    { extern int g_r0SlowCmd; const char* q = strstr(s_cmdLine, "/r0slowcmd"); if (q) { g_r0SlowCmd = q[10] == '=' ? atoi(q + 11) : 50; if (g_r0SlowCmd < 1) g_r0SlowCmd = 1; StripToken(s_cmdLine, "/r0slowcmd"); } }
    { extern int g_r0LuaGcOld, g_r0LuaGcLog; if (strstr(s_cmdLine, "/r0luagcold") != NULL) { g_r0LuaGcOld = 1; StripToken(s_cmdLine, "/r0luagcold"); } if (strstr(s_cmdLine, "/r0luagclog") != NULL) { g_r0LuaGcLog = 1; StripToken(s_cmdLine, "/r0luagclog"); } }
    if (strstr(s_cmdLine, "/r0adpcmold") != NULL) { g_r0AdpcmOld = 1; StripToken(s_cmdLine, "/r0adpcmold"); }
    if (strstr(s_cmdLine, "/r0mixold") != NULL) { g_r0MixOld = 1; StripToken(s_cmdLine, "/r0mixold"); }
    if (strstr(s_cmdLine, "/r0mixcheck") != NULL) { g_r0MixCheck = 1; StripToken(s_cmdLine, "/r0mixcheck"); }
    if (strstr(s_cmdLine, "/r0sndpass") != NULL) { g_r0SndPassLog = 1; StripToken(s_cmdLine, "/r0sndpass"); }
    { extern int g_r0SndWrap; if (strstr(s_cmdLine, "/r0sndwrap") != NULL) { g_r0SndWrap = 1; StripToken(s_cmdLine, "/r0sndwrap"); } }
    { extern int g_r0SndLow; if (strstr(s_cmdLine, "/r0sndlow") != NULL) { g_r0SndLow = 1; StripToken(s_cmdLine, "/r0sndlow"); } }
    { extern int g_r0ProgShare; if (strstr(s_cmdLine, "/r0progshareold") != NULL) { g_r0ProgShare = 0; StripToken(s_cmdLine, "/r0progshareold"); } }
    { if (strstr(s_cmdLine, "/r0starjoinold") != NULL) { g_r0StarJoinOld = 1; StripToken(s_cmdLine, "/r0starjoinold"); } }
    { if (strstr(s_cmdLine, "/r0starold") != NULL) { g_r0StarOld = 1; StripToken(s_cmdLine, "/r0starold"); } }
    { if (strstr(s_cmdLine, "/r0simold") != NULL) { g_r0SimFast = 0; StripToken(s_cmdLine, "/r0simold"); } if (strstr(s_cmdLine, "/r0simnew") != NULL) { g_r0SimFast = 1; StripToken(s_cmdLine, "/r0simnew"); } }
    { if (strstr(s_cmdLine, "/r0pldold") != NULL) { g_r0Pld = 0; StripToken(s_cmdLine, "/r0pldold"); } }
    { extern int g_r0Aff12; if (strstr(s_cmdLine, "/r0aff12") != NULL) { g_r0Aff12 = 1; StripToken(s_cmdLine, "/r0aff12"); } }
    { extern int g_r0CpuDiag; if (strstr(s_cmdLine, "/r0cpudiag") != NULL) { g_r0CpuDiag = 1; StripToken(s_cmdLine, "/r0cpudiag"); } }
    { extern int g_r0AsyncFullOld; if (strstr(s_cmdLine, "/r0asyncfullold") != NULL) { g_r0AsyncFullOld = 1; StripToken(s_cmdLine, "/r0asyncfullold"); } }
    { extern int g_r0NoTexList; if (strstr(s_cmdLine, "/r0notexlist") != NULL) { g_r0NoTexList = 1; StripToken(s_cmdLine, "/r0notexlist"); } }
    { if (strstr(s_cmdLine, "/r0nearfadeall") != NULL) { g_r0NearFadeAll = 1; StripToken(s_cmdLine, "/r0nearfadeall"); } }
    if (char* q = strstr(s_cmdLine, "/r0capr="))
    {
        unsigned a = 0, b = 0, c = 1;
        if (sscanf(q + 8, "%u,%u,%u", &a, &b, &c) == 3 && c) for (; a <= b; a += c) R0AddCapFrame(a);
        char tk[48]; snprintf(tk, sizeof(tk), "%.*s", (int)strcspn(q, " "), q); StripToken(s_cmdLine, tk);
    }
    if (strstr(s_cmdLine, "/r0unbakedold") != NULL) { g_r0UnbakedOld = 1; StripToken(s_cmdLine, "/r0unbakedold"); }
    if (strstr(s_cmdLine, "/r0treelightold") != NULL) { g_r0TreeLightOld = 1; StripToken(s_cmdLine, "/r0treelightold"); }
    if (strstr(s_cmdLine, "/r0zoomold") != NULL) { g_r0ZoomOld = 1; StripToken(s_cmdLine, "/r0zoomold"); }
    if (const char* z = strstr(s_cmdLine, "/r0testzoom=")) { g_r0TestZoom = (float)atof(z + 12); char tz[40]; int n = 0; while (z[n] && z[n] != ' ' && n < 39) { tz[n] = z[n]; ++n; } tz[n] = 0; StripToken(s_cmdLine, tz); }
    if (strstr(s_cmdLine, "/r0fadelightold") != NULL) { g_r0FadeLightOld = 1; StripToken(s_cmdLine, "/r0fadelightold"); }
    { if (strstr(s_cmdLine, "/r0nonearfade") != NULL) { g_r0NearFadeOff = 1; StripToken(s_cmdLine, "/r0nonearfade"); } }
    { extern int g_r0WarmEndOld; if (strstr(s_cmdLine, "/r0warmendold") != NULL) { g_r0WarmEndOld = 1; StripToken(s_cmdLine, "/r0warmendold"); } }
    { extern int g_r0TexListOnce; if (strstr(s_cmdLine, "/r0texlistonce") != NULL) { g_r0TexListOnce = 1; StripToken(s_cmdLine, "/r0texlistonce"); } }
    { extern int g_r0MipRealloc; if (strstr(s_cmdLine, "/r0miprealloc") != NULL) { g_r0MipRealloc = 1; StripToken(s_cmdLine, "/r0miprealloc"); } }
    { extern int g_r0TexHash; if (strstr(s_cmdLine, "/r0texhash") != NULL) { g_r0TexHash = 1; StripToken(s_cmdLine, "/r0texhash"); } }
    if (strstr(s_cmdLine, "/r0sndcpu2") != NULL) { g_r0SndCpu2 = 1; StripToken(s_cmdLine, "/r0sndcpu2"); }
    { extern int g_r0SkySizeOld; if (strstr(s_cmdLine, "/r0skysizeold") != NULL) { g_r0SkySizeOld = 1; StripToken(s_cmdLine, "/r0skysizeold"); } }
    { extern int g_r0RgnChk; if (strstr(s_cmdLine, "/r0rgnchk") != NULL) { g_r0RgnChk = 1; StripToken(s_cmdLine, "/r0rgnchk"); } }
    { extern int g_r0SceneOld; if (strstr(s_cmdLine, "/r0sceneold") != NULL) { g_r0SceneOld = 1; StripToken(s_cmdLine, "/r0sceneold"); } }
    { extern int g_r0RgnOld; if (strstr(s_cmdLine, "/r0rgnold") != NULL) { g_r0RgnOld = 1; StripToken(s_cmdLine, "/r0rgnold"); } }
    { extern int g_r0NoopOld; if (strstr(s_cmdLine, "/r0noopdraw") != NULL) { g_r0NoopOld = 1; StripToken(s_cmdLine, "/r0noopdraw"); } }
    { extern int g_r0DepthOld; if (strstr(s_cmdLine, "/r0depthold") != NULL) { g_r0DepthOld = 1; StripToken(s_cmdLine, "/r0depthold"); } }
    { extern int g_r0DepthTrash; if (strstr(s_cmdLine, "/r0depthtrash") != NULL) { g_r0DepthTrash = 1; StripToken(s_cmdLine, "/r0depthtrash"); } }
    { extern int g_r0HudWorld; if (strstr(s_cmdLine, "/r0hudworld") != NULL) { g_r0HudWorld = 1; StripToken(s_cmdLine, "/r0hudworld"); } }
    if (strstr(s_cmdLine, "/r0hudnative") != NULL) { R0SetHudNative(1); StripToken(s_cmdLine, "/r0hudnative"); }

    {
        static int s_dynExplicit = 0;
        if (strstr(s_cmdLine, "/r0nodynres") != NULL) { s_dynExplicit = 1; StripToken(s_cmdLine, "/r0nodynres"); }
        if (!s_dynExplicit && !s_r0DynResSet) { R0SetDynRes(80); R0SetHudNative(1); }
    }
    if (char* hp = strstr(s_cmdLine, "/r0hudprobe="))
    {
        R0SetHudProbe(atoi(hp + 12));
        char* e = hp + 12; while (*e && *e != ' ') ++e;
        StripKeyValue(s_cmdLine, hp, e);
    }
    if (strstr(s_cmdLine, "/r0lvl0") != NULL) { R0SetLvl0Only(1); StripToken(s_cmdLine, "/r0lvl0"); }
    if (strstr(s_cmdLine, "/r0nomip") != NULL) { R0SetNoMip(1); StripToken(s_cmdLine, "/r0nomip"); }
    if (strstr(s_cmdLine, "/r0tinymipsold") != NULL) { R0SetTinyMipsOld(1); StripToken(s_cmdLine, "/r0tinymipsold"); }
    if (strstr(s_cmdLine, "/r0rprof") != NULL) { g_r0RProf = 1; StripToken(s_cmdLine, "/r0rprof"); }
    { if (strstr(s_cmdLine, "/r0proflog") != NULL) g_r0ProfAll = 1; }
    if (strstr(s_cmdLine, "/r0proflog") != NULL) { g_profLog = 1; StripToken(s_cmdLine, "/r0proflog"); }
    if (strstr(s_cmdLine, "/r0xcache") != NULL) { R0SetXCache(1); StripToken(s_cmdLine, "/r0xcache"); }
    if (strstr(s_cmdLine, "/r0pdiag") != NULL) { g_r0Diag = 1; StripToken(s_cmdLine, "/r0pdiag"); }
    if (strstr(s_cmdLine, "/r0ifaceuntilspawn") != NULL) { g_r0IfaceUntilSpawn = 1; StripToken(s_cmdLine, "/r0ifaceuntilspawn"); }
    if (const char* sc = strstr(s_cmdLine, "/r0relay=")) { extern int GogRelayMs; char t[32]; GogRelayMs = atoi(sc + 9); snprintf(t, sizeof t, "/r0relay=%d", GogRelayMs); StripToken(s_cmdLine, t); }
    if (const char* sc = strstr(s_cmdLine, "/r0loadwait=")) { extern int g_r0LoadWait; char t[32]; g_r0LoadWait = atoi(sc + 12); snprintf(t, sizeof t, "/r0loadwait=%d", g_r0LoadWait); StripToken(s_cmdLine, t); }
    if (strstr(s_cmdLine, "/r0oldlocks") != NULL) { g_r0OldLocks = 1; StripToken(s_cmdLine, "/r0oldlocks"); }
    if (const char* sc = strstr(s_cmdLine, "/r0semcap=")) { char t[32]; g_r0SemCap = atoi(sc + 10); snprintf(t, sizeof t, "/r0semcap=%d", g_r0SemCap); StripToken(s_cmdLine, t); }
    if (strstr(s_cmdLine, "/r0gogtest") != NULL) { extern bool GogTest; GogTest = true; StripToken(s_cmdLine, "/r0gogtest"); }
    if (strstr(s_cmdLine, "/r0onlinerelay") != NULL) { R0OnlineNoDirect(1); StripToken(s_cmdLine, "/r0onlinerelay"); }
    if (strstr(s_cmdLine, "/r0joiniptest") != NULL) { R0SetJoinIpTest(1); StripToken(s_cmdLine, "/r0joiniptest"); }
    if (strstr(s_cmdLine, "/r0nofx") != NULL) { R0SetFx(0); StripToken(s_cmdLine, "/r0nofx"); }
    if (strstr(s_cmdLine, "/r0fx") != NULL) { R0SetFx(3); StripToken(s_cmdLine, "/r0fx"); }
    if (strstr(s_cmdLine, "/r0nowaterrefl") != NULL) { R0SetNoWaterRefl(1); StripToken(s_cmdLine, "/r0nowaterrefl"); }
    if (strstr(s_cmdLine, "/r0nowater") != NULL) { R0SetFx(1); StripToken(s_cmdLine, "/r0nowater"); }
    if (strstr(s_cmdLine, "/r0nocull") != NULL) { R0SetCullOff(1); StripToken(s_cmdLine, "/r0nocull"); }
    if (strstr(s_cmdLine, "/r0prelit") != NULL) { R0SetForcePrelit(1); StripToken(s_cmdLine, "/r0prelit"); }
    if (strstr(s_cmdLine, "/r0noalpha") != NULL) { R0SetAlpha(0); StripToken(s_cmdLine, "/r0noalpha"); }
    if (strstr(s_cmdLine, "/r0trace") != NULL) { R0SetTrace(1); StripToken(s_cmdLine, "/r0trace"); }
    if (strstr(s_cmdLine, "/r0skystars") != NULL) { R0SetSkyStars(1); StripToken(s_cmdLine, "/r0skystars"); }
    if (strstr(s_cmdLine, "/r0noskystars") != NULL) { R0SetSkyStars(0); StripToken(s_cmdLine, "/r0noskystars"); }
    R0RenderEnable(r0Render);

    if (r0Render)
    {
        g_r0Shaders = 1;
        R0WorldEnable(1);
    }
    {

        extern unsigned char gLocalColor[4], gNeutralColor[4], gEnemyColor[4];
        Stage4Log("INITORDER gLocalColor=%02x%02x%02x%02x gNeutralColor=%02x%02x%02x%02x gEnemyColor=%02x%02x%02x%02x (b,g,r,a)",
                  gLocalColor[0], gLocalColor[1], gLocalColor[2], gLocalColor[3], gNeutralColor[0], gNeutralColor[1],
                  gNeutralColor[2], gNeutralColor[3], gEnemyColor[0], gEnemyColor[1], gEnemyColor[2], gEnemyColor[3]);
    }
    Stage4Log("BOOT stage4 ARM no-render decomp: cmdline=%s (source: %s, %d chars, render=%d shaders=%d)",
              s_cmdLine, s_cmdSource, (int)strlen(s_cmdLine), r0Render, g_r0Shaders);
    Stage4Log("BOOT t=%.0f stage=tokens parsed, entering the game", Stage2NowMs());
    Stage2SndVM("main-enter");
    int rc = GameWinMain((HINSTANCE)0, (HINSTANCE)0, s_cmdLine, 0);
    Stage4Log("BOOT t=%.0f stage=game returned rc=%d", Stage2NowMs(), rc);
    Stage4Log("EXIT GameWinMain rc=%d", rc);
    R0DevlogEnd();
    Stage4StatusEnd(rc);
    Stage4MeasureClose();
    Stage4LogClose();
    fflush(stdout);
    return rc;
}

extern "C" void __real__exit(int status);

extern "C" void __wrap__exit(int status)
{
    Stage4Log("EXIT _exit(%d)", status);
    R0DevlogEnd();
    Stage4StatusEnd(status);
    Stage4MeasureClose();
    Stage4LogClose();
    fflush(stdout);
    __real__exit(status);
}
