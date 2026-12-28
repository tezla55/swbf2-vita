
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include "r0_jobs.h"

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" { int g_r0L2Warm = 0;   int g_r0WarmTest = 0; }

static R0WarmList s_off = { R0WARM_MAX };
static R0WarmList s_list[2][2] __attribute__((aligned(32)));
extern "C" { R0WarmList* g_r0WarmCur = &s_off; unsigned g_r0WarmSeen[256]; }
static unsigned s_cur[2];
static SceUID s_tid = -1, s_go = -1, s_testDone = -1;
static const R0WarmList* s_job; static R0WarmList* volatile s_jobMain; static volatile unsigned s_jobN;
static unsigned s_lo = 1, s_hi = 0;
static unsigned* volatile s_testBuf; static volatile int s_testRead;
static volatile unsigned s_us[2], s_lines[2], s_late[2], s_runs[2]; static volatile int s_jobPart;

static inline void Fetch(unsigned v, bool bRead)
{
    const unsigned p = v & ~31u, n = (v & 31u) + 1;
    if (bRead && p >= s_lo && p < s_hi) (void)*(const volatile unsigned*)p;
    for (unsigned i = 0; i < n; ++i) __builtin_prefetch((const void*)(p + i * 32));
}
static int WarmThread(SceSize, void*)
{
    for (;;)
    {
        sceKernelWaitSema(s_go, 1, NULL);
        __sync_synchronize();
        if (unsigned* b = s_testBuf)
        {
            for (unsigned i = 0; i < 262144; i += 128) Fetch(((unsigned)b + i) | 3, s_testRead != 0);
            for (volatile int i = 0; i < 20000; ++i) {}
            s_testBuf = 0; sceKernelSignalSema(s_testDone, 1);
            continue;
        }
        const R0WarmList* const l = __atomic_exchange_n(&s_job, (const R0WarmList*)0, __ATOMIC_ACQ_REL);   const R0WarmList* const m = s_jobMain; const int k = s_jobPart;
        const unsigned n = s_jobN; unsigned nLines = 0, nLate = 0;
        if (!l || n > R0WARM_MAX) continue;
        const unsigned t0 = (unsigned)sceKernelGetProcessTimeWide();
        for (unsigned i = 0; i < n; ++i)
        {
            if ((i & 7) == 0)
            {
                if (g_r0WarmCur != m) break;
                const unsigned at = m->n; if (at > i) { nLate += at + 8 - i; i = at + 8; if (i >= n) break; }
            }
            Fetch(l->a[i], true); nLines += (l->a[i] & 31u) + 1;
        }
        s_us[k] += (unsigned)sceKernelGetProcessTimeWide() - t0; s_lines[k] += nLines; s_late[k] += nLate; ++s_runs[k];
    }
    return 0;
}

static double Chase(unsigned* m, unsigned bytes)
{
    const unsigned n = bytes / 64; unsigned at = 0;
    const unsigned long long t0 = sceKernelGetProcessTimeWide(); for (unsigned i = 0; i < n; ++i) at = m[at];
    const unsigned long long t1 = sceKernelGetProcessTimeWide(); static volatile unsigned s_sink; s_sink = at; return (t1 - t0) * 1000.0 / n;
}
static void WarmTest()
{
    unsigned* m = (unsigned*)memalign(64, 262144); unsigned* big = (unsigned*)memalign(64, 6u << 20);
    if (m && big)
    {
        memset(big, 1, 6u << 20);
        const unsigned n = 4096; for (unsigned i = 0; i < n; ++i) m[i * 16] = ((i * 1021u + 517u) % n) * 16;
        double r[3];
        for (int k = 0; k < 3; ++k)
        {
            unsigned q = 0; for (unsigned i = 0; i < (6u << 20) / 4; i += 8) q += ((volatile unsigned*)big)[i];
            if (k) { s_testRead = k == 2; __sync_synchronize(); s_testBuf = m; sceKernelSignalSema(s_go, 1); sceKernelWaitSema(s_testDone, 1, NULL); }
            r[k] = Chase(m, 262144);
        }
        Stage4Log("R0WARMTEST 256 KB on core 0: cold %.1f ns, after a hint on core 2 %.1f ns, after a read on core 2 %.1f ns", r[0], r[1], r[2]);
    }
    free(m); free(big);
}

extern "C" void R0WarmBegin(int k)
{
    if (!g_r0L2Warm || s_tid == -2) return;
    if (s_tid < 0)
    {
        s_go = sceKernelCreateSema("r0warmgo", 0, 0, 4, NULL); s_testDone = sceKernelCreateSema("r0warmtst", 0, 0, 1, NULL);
        const SceUID t = s_go >= 0 && s_testDone >= 0 ? sceKernelCreateThread("r0warm", WarmThread, 0x10000100 - 1, 0x4000, 0, SCE_KERNEL_CPU_MASK_USER_2, NULL) : -1;
        if (t < 0 || sceKernelStartThread(t, 0, NULL) < 0) { s_tid = -2; Stage4Log("R0WARM no thread 0x%08x: off", (unsigned)t); return; }
        void* h = malloc(64); SceKernelMemBlockInfo b; memset(&b, 0, sizeof(b)); b.size = sizeof(b);
        if (h && sceKernelGetMemBlockInfoByAddr(h, &b) >= 0 && (unsigned)h >= (unsigned)b.mappedBase && (unsigned)h < (unsigned)b.mappedBase + b.mappedSize)
        { s_lo = (unsigned)b.mappedBase; s_hi = s_lo + b.mappedSize; }
        free(h);
        s_tid = t; Stage4Log("R0WARM thread 0x%08x on core 2, heap block %08x..%08x", (unsigned)t, s_lo, s_hi);
    }
    static unsigned s_frames = 0;
    if (!(g_r0L2Warm & (1 << k))) { g_r0WarmCur = &s_off; return; }
    if (k == (g_r0L2Warm & 1 ? 0 : 1) && ++s_frames % 300 == 0)
    {
        for (int j = 0; j < 2; ++j)
        {
            const unsigned r = s_runs[j] ? s_runs[j] : 1;
            Stage4Log("R0WARM %s: runs=%u entries=%u lines=%u late=%u helper=%.3f ms", j ? "draw" : "sim", s_runs[j], s_list[j][s_cur[j]].n, s_lines[j] / r, s_late[j] / r, s_us[j] / 1000.0 / r);
            s_runs[j] = s_lines[j] = s_late[j] = s_us[j] = 0;
        }
        if (g_r0WarmTest && s_frames >= 300) { g_r0WarmTest = 0; WarmTest(); }
    }
    R0WarmList* const pOld = &s_list[k][s_cur[k]]; s_cur[k] ^= 1; R0WarmList* const pNew = &s_list[k][s_cur[k]];
    memset(g_r0WarmSeen, 0, sizeof(g_r0WarmSeen));
    pNew->n = 0; s_jobMain = pNew; s_jobN = pOld->n; s_jobPart = k; g_r0WarmCur = pNew;
    __atomic_store_n(&s_job, (const R0WarmList*)pOld, __ATOMIC_RELEASE);
    sceKernelSignalSema(s_go, 1);
}
