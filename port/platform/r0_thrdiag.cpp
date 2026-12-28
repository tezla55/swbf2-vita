
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/display.h>
#include <string.h>
#include <stdio.h>
extern "C" void Stage4Log(const char* fmt, ...);
extern int g_r0CpuDiag;
enum { kMax = 32 };
static SceUID s_id[kMax]; static unsigned char s_free[kMax];   static volatile int s_n = 0; static unsigned long long s_run[kMax]; static unsigned s_on[kMax][4], s_pre[kMax]; static int s_was[kMax]; static unsigned s_frames = 0;
int g_r0Aff12 = 0;

int g_r0Core2 = 0;
static void Add(SceUID t, bool freeMask = false)
{
    if (t < 0) return;
    const int n = s_n; for (int i = 0; i < n && i < kMax; ++i) if (s_id[i] == t) return;
    const int k = __sync_fetch_and_add(&s_n, 1); if (k < kMax) { s_free[k] = freeMask; __sync_synchronize(); s_id[k] = t; }
}
extern "C" SceUID __real_sceKernelCreateThread(const char*, SceKernelThreadEntry, int, SceSize, SceUInt, int, const SceKernelThreadOptParam*);
extern "C" SceUID __wrap_sceKernelCreateThread(const char* n, SceKernelThreadEntry e, int p, SceSize s, SceUInt a, int m, const SceKernelThreadOptParam* o)
{
    const SceUID t = __real_sceKernelCreateThread(n, e, p, s, a, m == 0 && g_r0Aff12 ? 0x60000 : m, o); Add(t, m == 0); return t;
}
extern "C" int __real_sceDisplaySetFrameBuf(const SceDisplayFrameBuf*, SceDisplaySetBufSync);
extern "C" int __wrap_sceDisplaySetFrameBuf(const SceDisplayFrameBuf* f, SceDisplaySetBufSync s)
{
    static bool s_seen = false; if (!s_seen) { s_seen = true; Add(sceKernelGetThreadId()); }
    return __real_sceDisplaySetFrameBuf(f, s);
}
static bool Info(SceUID t, SceKernelThreadInfo* i) { memset(i, 0, sizeof(*i)); i->size = sizeof(*i); return sceKernelGetThreadInfo(t, i) >= 0; }
void R0ThrDiagFrame()
{
    static int s_aff = 0;
    if (g_r0Aff12 != s_aff)
    {
        s_aff = g_r0Aff12; static int s_l = 0; const int n = s_n < kMax ? s_n : kMax;
        for (int k = 0; k < n; ++k)
        {
            if (!s_free[k]) continue;
            if (s_aff) s_was[k] = sceKernelGetThreadCpuAffinityMask(s_id[k]);
            const int want = s_aff ? 0x60000 : s_was[k]; int r = sceKernelChangeThreadCpuAffinityMask(s_id[k], want);
            const int r2 = r < 0 && !s_aff ? sceKernelChangeThreadCpuAffinityMask(s_id[k], 0x70000) : 0;
            SceKernelThreadInfo i; if (s_l < 40 && Info(s_id[k], &i)) { ++s_l; Stage4Log("R0AFF12 %d %s: had=0x%x want=0x%x r=0x%x r2=0x%x now=0x%x", s_aff, i.name, (unsigned)s_was[k], (unsigned)want, (unsigned)r, (unsigned)r2, (unsigned)i.currentCpuAffinityMask); }
        }
    }
    static int s_c2 = 0;
    if (g_r0Core2 != s_c2)
    {
        s_c2 = g_r0Core2; const SceUID me = sceKernelGetThreadId(); const int n = s_n < kMax ? s_n : kMax;
        for (int k = 0; k < n; ++k)
        {
            if (s_id[k] == me) continue;
            const int m = sceKernelGetThreadCpuAffinityMask(s_id[k]);
            if (m == (s_c2 ? 0x40000 : 0x10000)) sceKernelChangeThreadCpuAffinityMask(s_id[k], s_c2 ? 0x10000 : 0x40000);
        }
        const int r = sceKernelChangeThreadCpuAffinityMask(0, s_c2 ? 0x40000 : 0x10000);
        static int s_l = 0; if (s_l++ < 4) Stage4Log("R0CORE2 %d was=0x%x now=0x%x", s_c2, (unsigned)r, sceKernelGetThreadCpuAffinityMask(0));
    }
    if (!g_r0CpuDiag) return;
    ++s_frames; SceKernelThreadInfo i; const int n = s_n < kMax ? s_n : kMax;
    for (int k = 0; k < n; ++k) if (Info(s_id[k], &i)) ++s_on[k][i.lastExecutedCpuId & 3];
}
void R0ThrDiagLine(double nf)
{
    if (!g_r0CpuDiag) return;
    static bool s_first = true; Add(sceKernelGetThreadId()); const int n = s_n < kMax ? s_n : kMax; SceKernelThreadInfo i;
    for (int k = 0; k < n; ++k)
    {
        if (!Info(s_id[k], &i)) continue;
        const unsigned long long r = (unsigned long long)i.runClocks; const unsigned pre = i.threadPreemptCount;
        if (!s_first) Stage4Log("R0THR %-24s run=%.3f ms/f on0=%u%% on1=%u%% on2=%u%% mask=%x prio=%d preempted=%.1f/f intr=%u total", i.name, (r - s_run[k]) / nf / 1000.0, s_on[k][0] * 100 / (s_frames + !s_frames), s_on[k][1] * 100 / (s_frames + !s_frames), s_on[k][2] * 100 / (s_frames + !s_frames),
                                (unsigned)i.currentCpuAffinityMask, (int)i.currentPriority, (pre - s_pre[k]) / nf, (unsigned)i.intrPreemptCount);
        s_run[k] = r; s_pre[k] = pre; memset(s_on[k], 0, sizeof(s_on[k]));
    }
    s_first = false; s_frames = 0;
}

void R0ThrDelta(char* b, int cap)
{
    static unsigned long long s_r[kMax]; int o = 0; if (cap > 0) b[0] = 0;
    const int n = s_n < kMax ? s_n : kMax; SceKernelThreadInfo i;
    for (int k = 0; k < n; ++k)
    {
        if (!Info(s_id[k], &i)) continue;
        const unsigned long long r = (unsigned long long)i.runClocks; const double ms = (double)(r - s_r[k]) / 1000.0; s_r[k] = r;
        if (ms >= 0.5 && o < cap - 48) o += snprintf(b + o, cap - o, " %.16s=%.1f on%d", i.name, ms, (int)i.lastExecutedCpuId);
    }
}
void R0ThrAddMain() { Add(sceKernelGetThreadId()); }
