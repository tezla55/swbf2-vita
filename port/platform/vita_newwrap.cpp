
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <new>

extern "C" void Stage4Log(const char* fmt, ...);
extern char* gArenaStart;
extern char* gArenaEnd;

extern "C" void* __real__Znwj(unsigned n);
extern "C" void* __real__Znaj(unsigned n);
extern "C" void __real__ZdlPv(void* p);
extern "C" void __real__ZdaPv(void* p);

#include <psp2/kernel/threadmgr.h>
static unsigned s_mainLo = 0, s_mainHi = 0;
static SceKernelLwMutexWork s_heapMtx __attribute__((aligned(8)));
static int s_heapMtxOk = 0;
static void HeapInit()
{
    if (s_mainHi) return;
    SceKernelThreadInfo ti;
    memset(&ti, 0, sizeof(ti));
    ti.size = sizeof(ti);
    if (sceKernelGetThreadInfo(sceKernelGetThreadId(), &ti) < 0) return;
    s_heapMtxOk = sceKernelCreateLwMutex(&s_heapMtx, "r0heap", SCE_KERNEL_MUTEX_ATTR_RECURSIVE, 0, NULL) >= 0;
    s_mainLo = (unsigned)ti.stack;
    s_mainHi = s_mainLo + (unsigned)ti.stackSize;
}
static inline bool OffMain()
{
    const unsigned sp = (unsigned)__builtin_frame_address(0);
    return s_mainHi && sp - s_mainLo >= s_mainHi - s_mainLo;
}

struct HeapNote { const void* ra; int what, heap; unsigned size, n; SceUID tid; };
static HeapNote s_notes[16];
static volatile int s_nNotes = 0;
static int s_notesShown = 0;
struct BadLink { const void *ra, *tag, *prev, *next; };
static BadLink s_bad[16];
static volatile unsigned s_nBad = 0;
static unsigned s_badShown = 0;

extern "C" void R0HeapEnter(const void* caller, int what, int heap, unsigned size)
{
    HeapInit();
    if (s_heapMtxOk) sceKernelLockLwMutex(&s_heapMtx, 1, NULL);
    if (__builtin_expect(OffMain(), 0))
    {
        int i = 0;
        while (i < s_nNotes && (s_notes[i].ra != caller || s_notes[i].what != what)) ++i;
        if (i < s_nNotes) ++s_notes[i].n;
        else if (i < 16)
        {
            HeapNote nn = { caller, what, heap, size, 1, sceKernelGetThreadId() };
            s_notes[i] = nn;
            s_nNotes = i + 1;
        }
    }
}
extern "C" void R0HeapLeave()
{
    if (s_heapMtxOk) sceKernelUnlockLwMutex(&s_heapMtx, 1);
}
extern "C" void R0HeapBadLink(const void* ra, const void* tag, const void* prev, const void* next)
{
    const BadLink b = { ra, tag, prev, next };
    s_bad[s_nBad & 15u] = b;
    s_nBad = s_nBad + 1;
}

static const unsigned kTag0 = 0x52304D54u;
static const unsigned kTag1 = ~0x52304D54u;

static inline bool InArena(void* p)
{
    const unsigned b = (unsigned)p, a0 = (unsigned)gArenaStart, a1 = (unsigned)gArenaEnd;
    return a0 && b >= a0 && b < a1;
}

extern "C" unsigned g_r0WkLo, g_r0WkHi;
static void NoteNew(const void* ra, unsigned n)
{
    const unsigned sp = (unsigned)__builtin_frame_address(0);
    if (sp - g_r0WkLo < g_r0WkHi - g_r0WkLo) return;
    R0HeapEnter(ra, 5, -1, n);
    R0HeapLeave();
}
static void* WorkerAlloc(unsigned n)
{
    unsigned* q = (unsigned*)memalign(8, n + 8);
    if (!q)
    {
        Stage4Log("R0MT worker new(%u) failed", n);
        abort();
    }
    q[0] = kTag0;
    q[1] = kTag1;
    return q + 2;
}

static inline bool Tagged(void* p)
{
    if (InArena(p)) return false;
    const unsigned* q = (const unsigned*)p - 2;
    return q[0] == kTag0 && q[1] == kTag1;
}

static void* volatile s_park[4096];
static volatile unsigned s_parkHead = 0, s_parkTail = 0;
static unsigned s_parkLost = 0;

static void Park(void* p, int arr)
{
    if (s_heapMtxOk) sceKernelLockLwMutex(&s_heapMtx, 1, NULL);
    const unsigned h = s_parkHead;
    if (h - s_parkTail >= 4096u)
    {
        ++s_parkLost;
        R0HeapLeave();
        return;
    }
    s_park[h & 4095u] = (void*)((unsigned)p | (arr ? 1u : 0u));
    __sync_synchronize();
    s_parkHead = h + 1;
    R0HeapLeave();
}

extern "C" void R0NewWrapFlush(void)
{
    while (s_parkTail != s_parkHead)
    {
        __sync_synchronize();
        void* e = s_park[s_parkTail & 4095u];
        const unsigned u = (unsigned)e;
        if (u & 1u) __real__ZdaPv((void*)(u & ~1u));
        else __real__ZdlPv(e);
        s_parkTail = s_parkTail + 1;
    }
    if (s_parkLost)
    {
        Stage4Log("R0MT parked game-heap frees lost: %u", s_parkLost);
        s_parkLost = 0;
    }
    for (; s_notesShown < s_nNotes; ++s_notesShown)
    {
        const HeapNote& k = s_notes[s_notesShown];
        Stage4Log("R0HEAP off-main caller ra=%p what=%d heap=%d size=%u tid=%08x (New=%p)", k.ra, k.what, k.heap,
                  k.size, k.tid, (void*)&R0HeapEnter);
    }
    for (; s_badShown < s_nBad && s_badShown < 200; ++s_badShown)
    {
        const BadLink& b = s_bad[s_badShown & 15u];
        Stage4Log("R0HEAP BADLINK #%u ra=%p tag=%p prev=%p next=%p (New=%p) - block left alone", s_badShown, b.ra, b.tag,
                  b.prev, b.next, (void*)&R0HeapEnter);
    }
}

static int g_r0SysNew = 0;
extern "C" int R0SysNewSet(int n) { if (OffMain()) return 0; const int o = g_r0SysNew; g_r0SysNew = n; return o; }
extern "C" void* __wrap__Znwj(unsigned n)
{
    if (OffMain()) { NoteNew(__builtin_return_address(0), n); return WorkerAlloc(n); }
    if (g_r0SysNew) return WorkerAlloc(n);
    return __real__Znwj(n);
}

extern "C" void* __wrap__Znaj(unsigned n)
{
    if (OffMain()) { NoteNew(__builtin_return_address(0), n); return WorkerAlloc(n); }
    if (g_r0SysNew) return WorkerAlloc(n);
    return __real__Znaj(n);
}

extern "C" void __wrap__ZdlPv(void* p)
{
    if (!p) return;
    if (Tagged(p))
    {
        unsigned* q = (unsigned*)p - 2;
        q[0] = 0;
        free(q);
        return;
    }
    if (OffMain()) { Park(p, 0); return; }
    __real__ZdlPv(p);
}

extern "C" void __wrap__ZdaPv(void* p)
{
    if (!p) return;
    if (Tagged(p))
    {
        unsigned* q = (unsigned*)p - 2;
        q[0] = 0;
        free(q);
        return;
    }
    if (OffMain()) { Park(p, 1); return; }
    __real__ZdaPv(p);
}
