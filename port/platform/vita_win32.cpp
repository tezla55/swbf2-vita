
#include <errno.h>
#include <wchar.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <sys/time.h>

#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/io/dirent.h>
#include <psp2/rtc.h>
#include <tlhelp32.h>
#include <io.h>

extern "C" void Stage4Log(const char* fmt, ...);

static const char* kDataRoot = "ux0:data/swbf2/GameData/";

int g_r0RealAddon = 0;

static int s_r0TestSaves = 0;
extern "C" void R0SetTestSaves(int on) { s_r0TestSaves = on; }
static void VitaPath(const char* in, char* out, size_t n)
{
    if (!in)
    {
        out[0] = 0;
        return;
    }
    size_t i = 0, j = 0;
    bool absolute = (strchr(in, ':') != 0) || in[0] == '/';
    if (!absolute)
    {
        const char* root = (s_r0TestSaves && strncasecmp(in, "SaveGames", 9) == 0) ? "ux0:data/swbf2/test_saves/" : kDataRoot;
        while (root[i] && j + 1 < n)
            out[j++] = root[i++];
    }
    for (const char* p = in; *p && j + 1 < n; ++p)
        out[j++] = (*p == '\\') ? '/' : *p;
    out[j] = 0;

    if (out[0] == '/' && out[1] == '/')
    {
        memmove(out, out + 1, strlen(out));
    }
    if (s_r0TestSaves && !g_r0RealAddon)
    {
        for (char* p = out; *p; ++p)
            if (strncasecmp(p, "/addon", 6) == 0 && (p[6] == '/' || !p[6]))
            {
                char rest[512];
                snprintf(rest, sizeof(rest), "%s", p + 6);
                snprintf(out, n, "ux0:data/swbf2/test_addon%s", rest);
                break;
            }
    }
}

extern "C" void R0VitaPath(const char* in, char* out, unsigned n) { VitaPath(in, out, n); }

static int s_r0AddonFix = 1;
static int s_clothMode = 0, s_heroTest = 0;
extern "C" int R0ClothMode(void) { return s_clothMode; }
extern "C" void R0SetClothMode(int v) { s_clothMode = v; }
extern "C" int R0HeroTest(void) { return s_heroTest; }
extern "C" void R0SetHeroTest(int v) { s_heroTest = v; }
extern "C" int R0AddonFix(void) { return s_r0AddonFix; }
extern "C" void R0SetAddonFix(int on) { s_r0AddonFix = on; }

static int s_r0FileLog = 0;
extern "C" int R0FileLog(void) { return s_r0FileLog; }
extern "C" void R0SetFileLog(int on) { s_r0FileLog = on; }

static bool CiHas(const char* s, const char* needle)
{
    if (!s || !needle) return false;
    const size_t n = strlen(needle);
    for (; *s; ++s)
    {
        size_t i = 0;
        while (i < n && s[i] && tolower((unsigned char)s[i]) == tolower((unsigned char)needle[i])) ++i;
        if (i == n) return true;
    }
    return false;
}

static bool CiEqual(const char* a, const char* b)
{
    while (*a && *b)
    {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
        ++a; ++b;
    }
    return *a == *b;
}

static bool R0CiResolve(const char* path, char* out, size_t n)
{
    if (!path || !path[0] || n < 8) return false;
    size_t o = 0;
    const char* p = path;
    if (p[0] && p[1] == ':')
    {
        out[o++] = *p++;
        out[o++] = *p++;
    }
    out[o] = 0;
    while (*p)
    {
        if (*p == '/')
        {
            if (o + 2 >= n) return false;
            out[o++] = '/';
            out[o] = 0;
            ++p;
            continue;
        }
        char comp[128];
        size_t c = 0;
        while (*p && *p != '/' && c + 1 < sizeof(comp)) comp[c++] = *p++;
        comp[c] = 0;
        if (!comp[0]) break;
        const size_t base = o;
        if (o + c + 1 >= n) return false;
        memcpy(out + o, comp, c + 1);
        SceIoStat st;
        memset(&st, 0, sizeof(st));
        if (sceIoGetstat(out, &st) >= 0)
        {
            o += c;
            continue;
        }

        out[base] = 0;
        bool found = false;
        SceUID d = sceIoDopen(base ? out : "ux0:");
        if (d >= 0)
        {
            SceIoDirent de;
            for (;;)
            {
                memset(&de, 0, sizeof(de));
                if (sceIoDread(d, &de) <= 0) break;
                if (!CiEqual(de.d_name, comp)) continue;
                if (base + strlen(de.d_name) + 1 >= n) break;
                memcpy(out + base, de.d_name, strlen(de.d_name) + 1);
                found = true;
                break;
            }
            sceIoDclose(d);
        }
        if (!found)
        {
            memcpy(out + base, comp, c + 1);
            o = base + c;
            continue;
        }
        o = base + strlen(out + base);
    }
    return true;
}

enum { H_NONE = 0, H_FILE, H_THREAD, H_MUTEX, H_SEMA, H_EVENT };

#define HF_MANUAL 1
#define HF_SET    2
struct HandleSlot
{
    int type;
    int id;
    int flags;
};
static HandleSlot g_handles[256];

static SceUID g_evLock = sceKernelCreateMutex("s4evlock", SCE_KERNEL_MUTEX_ATTR_RECURSIVE, 0, 0);
static void EvLock(void) { if (g_evLock >= 0) sceKernelLockMutex(g_evLock, 1, 0); }
static void EvUnlock(void) { if (g_evLock >= 0) sceKernelUnlockMutex(g_evLock, 1); }

static HANDLE AllocHandle(int type, int id)
{
    for (int i = 1; i < 256; ++i)
    {
        if (g_handles[i].type == H_NONE)
        {
            g_handles[i].type = type;
            g_handles[i].id = id;
            g_handles[i].flags = 0;
            return (HANDLE)(uintptr_t)i;
        }
    }
    return INVALID_HANDLE_VALUE;
}

static HandleSlot* Lookup(HANDLE h)
{
    uintptr_t i = (uintptr_t)h;
    if (i == 0 || i >= 256)
        return 0;
    return g_handles[i].type == H_NONE ? 0 : &g_handles[i];
}

static int ReleaseHandle(HANDLE h)
{
    HandleSlot* s = Lookup(h);
    if (!s)
        return 0;
    int id = s->id;
    s->type = H_NONE;
    return id;
}

static int g_tls[64];
static bool g_tlsUsed[64];

extern "C" {

DWORD WINAPI GetLastError(void) { return (DWORD)g_tls[0]; }
void WINAPI SetLastError(DWORD e) { g_tls[0] = (int)e; }
DWORD WINAPI GetCurrentThreadId(void) { return (DWORD)sceKernelGetThreadId(); }
DWORD WINAPI GetCurrentProcessId(void) { return 1; }
HANDLE WINAPI GetCurrentThread(void) { return (HANDLE)(uintptr_t)0x1000; }
HANDLE WINAPI GetCurrentProcess(void) { return (HANDLE)(uintptr_t)0x1001; }

DWORD WINAPI TlsAlloc(void)
{
    for (int i = 1; i < 64; ++i)
        if (!g_tlsUsed[i])
        {
            g_tlsUsed[i] = true;
            g_tls[i] = 0;
            return (DWORD)i;
        }
    return 0xFFFFFFFF;
}
BOOL WINAPI TlsFree(DWORD i)
{
    if (i < 64) g_tlsUsed[i] = false;
    return TRUE;
}
LPVOID WINAPI TlsGetValue(DWORD i) { return (i < 64) ? (LPVOID)(uintptr_t)g_tls[i] : 0; }
BOOL WINAPI TlsSetValue(DWORD i, LPVOID v)
{
    if (i < 64) g_tls[i] = (int)(uintptr_t)v;
    return TRUE;
}

struct VAAlloc
{
    void* base;
    void* raw;
    size_t size;
};
static VAAlloc g_va[32];

LPVOID WINAPI VirtualAlloc(LPVOID addr, SIZE_T size, DWORD type, DWORD protect)
{
    (void)addr;
    (void)protect;
    size_t total = (size_t)size + 4096;
    void* raw = malloc(total);
    if (!raw)
        return 0;
    uintptr_t p = ((uintptr_t)raw + 4095) & ~(uintptr_t)4095;
    for (int i = 0; i < 32; ++i)
    {
        if (g_va[i].base == 0)
        {
            g_va[i].base = (void*)p;
            g_va[i].raw = raw;
            g_va[i].size = size;
            break;
        }
    }
    if (type & MEM_COMMIT)
        memset((void*)p, 0, size);
    return (void*)p;
}

BOOL WINAPI VirtualFree(LPVOID addr, SIZE_T size, DWORD type)
{
    (void)size;
    for (int i = 0; i < 32; ++i)
    {
        if (g_va[i].base && g_va[i].base == addr)
        {
            if (type & MEM_RELEASE)
            {
                free(g_va[i].raw);
                g_va[i].base = 0;
                g_va[i].raw = 0;
                g_va[i].size = 0;
            }
            return TRUE;
        }
    }

    return (type & MEM_RELEASE) ? FALSE : TRUE;
}

BOOL WINAPI VirtualProtect(LPVOID addr, SIZE_T size, DWORD newProt, PDWORD oldProt)
{
    (void)addr;
    (void)size;
    (void)newProt;
    if (oldProt) *oldProt = PAGE_READWRITE;
    return TRUE;
}

SIZE_T WINAPI VirtualQuery(LPCVOID addr, PMEMORY_BASIC_INFORMATION mbi, SIZE_T len)
{
    (void)addr;
    if (!mbi || len < sizeof(*mbi))
        return 0;
    memset(mbi, 0, sizeof(*mbi));
    mbi->State = MEM_COMMIT;
    mbi->Protect = PAGE_READWRITE;
    mbi->RegionSize = 0x10000;
    return sizeof(*mbi);
}

static uint64_t NowUs(void)
{
    return (uint64_t)sceKernelGetProcessTimeWide();
}

static int s_fixClk = 0; static uint64_t s_fixUs = 0; static SceUID s_fixTid = 0;
extern "C" void R0SetFixClk(int v) { s_fixClk = v; s_fixTid = sceKernelGetThreadId(); s_fixUs = 1000000; }
extern "C" unsigned R0FixClkNow(void) { return (unsigned)s_fixUs; }
extern "C" void R0FixClkFrame(void) { if (s_fixClk) s_fixUs = (s_fixUs / 40000 + 1) * 40000; }

extern "C" int gettimeofday(struct timeval*, void*);
extern "C" time_t time(time_t* t)
{
    time_t r; if (s_fixClk) r = 1700000000; else { struct timeval tv; gettimeofday(&tv, 0); r = tv.tv_sec; }
    if (t) *t = r; return r;
}
static uint64_t GameUs(void)
{
    if (s_fixClk && sceKernelGetThreadId() == s_fixTid) return ++s_fixUs;
    return NowUs();
}
BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER* c)
{
    if (c) c->QuadPart = (LONGLONG)GameUs();
    return TRUE;
}
BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER* f)
{
    if (f) f->QuadPart = 1000000LL;
    return TRUE;
}
BOOL WINAPI QueryProcessCycleTime(HANDLE, ULONG64* cycles)
{
    if (cycles) *cycles = 0;
    return TRUE;
}
BOOL WINAPI QueryThreadCycleTime(HANDLE, ULONG64* cycles)
{
    if (cycles) *cycles = 0;
    return TRUE;
}
DWORD WINAPI GetTickCount(void) { return (DWORD)(GameUs() / 1000); }
void WINAPI GetSystemTimeAsFileTime(FILETIME* ft)
{
    uint64_t us = NowUs();
    uint64_t t = (us / 1000000ULL + 11644473600ULL) * 10000000ULL;
    if (ft)
    {
        ft->dwLowDateTime = (DWORD)t;
        ft->dwHighDateTime = (DWORD)(t >> 32);
    }
}
void WINAPI GetLocalTime(LPSYSTEMTIME st)
{
    if (!st)
        return;
    time_t t = time(0);
    struct tm tmv;
    localtime_r(&t, &tmv);
    memset(st, 0, sizeof(*st));
    st->wYear = tmv.tm_year + 1900;
    st->wMonth = tmv.tm_mon + 1;
    st->wDayOfWeek = tmv.tm_wday;
    st->wDay = tmv.tm_mday;
    st->wHour = tmv.tm_hour;
    st->wMinute = tmv.tm_min;
    st->wSecond = tmv.tm_sec;
}

void WINAPI Sleep(DWORD ms) { sceKernelDelayThread(ms ? ms * 1000 : 100); }
DWORD WINAPI SleepEx(DWORD ms, BOOL) { sceKernelDelayThread((ms ? ms : 1) * 1000); return 0; }

int WINAPI GetThreadPriority(HANDLE) { return THREAD_PRIORITY_NORMAL; }
BOOL WINAPI SetThreadPriority(HANDLE, int) { return TRUE; }
DWORD WINAPI SuspendThread(HANDLE) { return 0; }
DWORD WINAPI ResumeThread(HANDLE) { return 0; }
BOOL WINAPI TerminateThread(HANDLE, DWORD) { return TRUE; }

extern "C" void Stage4StatusEnd(int rc);
void WINAPI ExitProcess(UINT code) { Stage4Log("EXITPROCESS %u", code); Stage4StatusEnd((int)code); fflush(stdout); sceKernelExitProcess((int)code); }
BOOL WINAPI TerminateProcess(HANDLE, UINT code)
{
    Stage4Log("TERMINATEPROCESS %u", code);
    Stage4StatusEnd((int)code);
    fflush(stdout);
    sceKernelExitProcess((int)code);
    return TRUE;
}

struct ThreadStart
{
    LPTHREAD_START_ROUTINE fn;
    LPVOID arg;
};

static int ThreadTrampoline(SceSize, void* p)
{

    ThreadStart* ts = *(ThreadStart**)p;
    LPTHREAD_START_ROUTINE fn = ts->fn;
    LPVOID arg = ts->arg;
    Stage4Log("THREAD start argblock=%p ts=%p fn=%p arg=%p", p, ts, fn, arg);
    free(ts);
    fn(arg);
    return 0;
}

extern "C" { int g_r0SndCpu2 = 0; }
int g_r0SndLow = 0;
HANDLE WINAPI CreateThread(LPSECURITY_ATTRIBUTES, SIZE_T stack, LPTHREAD_START_ROUTINE fn,
                           LPVOID arg, DWORD flags, LPDWORD id)
{
    ThreadStart* ts = (ThreadStart*)malloc(sizeof(ThreadStart));
    ts->fn = fn;
    ts->arg = arg;
    char name[32];
    static int s_n = 0;
    snprintf(name, sizeof(name), "s4t%d", ++s_n);

    SceUID uid = sceKernelCreateThread(name, ThreadTrampoline, 0x10000100 + (g_r0SndLow ? 8 : 0), (int)(stack ? stack : 0x40000),
                                       0, g_r0SndCpu2 ? SCE_KERNEL_CPU_MASK_USER_2 : SCE_KERNEL_CPU_MASK_USER_1 | SCE_KERNEL_CPU_MASK_USER_2, 0);
    if (uid < 0)
    {
        Stage4Log("CreateThread failed 0x%08x", uid);
        free(ts);
        return 0;
    }
    sceKernelStartThread(uid, sizeof(ThreadStart*), &ts);

    Stage4Log("THREAD %s uid=0x%08x affinity=0x%08x creatorAffinity=0x%08x", name, (unsigned)uid,
              (unsigned)sceKernelGetThreadCpuAffinityMask(uid), (unsigned)sceKernelGetThreadCpuAffinityMask(sceKernelGetThreadId()));
    if (id) *id = (DWORD)uid;
    return AllocHandle(H_THREAD, uid);
}

static bool MakeTimeout(DWORD ms, unsigned int* outUs)
{
    if (ms == INFINITE)
        return false;
    *outUs = (unsigned int)(ms * 1000);
    return true;
}

static bool EventTake(HandleSlot* s)
{
    EvLock();
    const bool signalled = (s->flags & HF_SET) != 0;
    if (signalled && !(s->flags & HF_MANUAL))
        s->flags &= ~HF_SET;
    EvUnlock();
    return signalled;
}

static DWORD WaitEvent(HANDLE h, HandleSlot* s, DWORD ms)
{
    (void)h;
    const uint64_t start = NowUs();
    for (;;)
    {
        if (EventTake(s))
            return WAIT_OBJECT_0;
        if (ms != INFINITE && (NowUs() - start) / 1000 >= (uint64_t)ms)
            return WAIT_TIMEOUT;
        sceKernelDelayThread(200);
    }
}

DWORD WINAPI WaitForSingleObject(HANDLE h, DWORD ms)
{
    HandleSlot* s = Lookup(h);
    if (!s)
        return WAIT_FAILED;
    unsigned int us = 0;
    switch (s->type)
    {
    case H_THREAD:
        return sceKernelWaitThreadEnd(s->id, 0, MakeTimeout(ms, &us) ? &us : 0) < 0 ? WAIT_TIMEOUT : WAIT_OBJECT_0;
    case H_MUTEX:
        return sceKernelLockMutex(s->id, 1, MakeTimeout(ms, &us) ? &us : 0) < 0 ? WAIT_TIMEOUT : WAIT_OBJECT_0;
    case H_SEMA:
        return sceKernelWaitSema(s->id, 1, MakeTimeout(ms, &us) ? &us : 0) < 0 ? WAIT_TIMEOUT : WAIT_OBJECT_0;
    case H_EVENT:
        return WaitEvent(h, s, ms);
    default:
        return WAIT_OBJECT_0;
    }
}

DWORD WINAPI WaitForMultipleObjects(DWORD n, const HANDLE* hs, BOOL all, DWORD ms)
{
    if (!hs || n == 0 || n > 64)
        return WAIT_FAILED;
    const uint64_t start = NowUs();
    for (DWORD i = 0; i < n; ++i)
        if (!Lookup(hs[i]))
            return WAIT_FAILED;
    for (;;)
    {
        if (all)
        {

            bool ok = true;
            for (DWORD i = 0; i < n && ok; ++i)
            {
                HandleSlot* s = Lookup(hs[i]);
                if (s->type == H_EVENT)
                {
                    EvLock();
                    ok = (s->flags & HF_SET) != 0;
                    EvUnlock();
                }
                else
                {
                    ok = WaitForSingleObject(hs[i], 0) == WAIT_OBJECT_0;
                }
            }
            if (ok)
            {
                for (DWORD i = 0; i < n; ++i)
                {
                    HandleSlot* s = Lookup(hs[i]);
                    if (s->type == H_EVENT && !(s->flags & HF_MANUAL))
                    {
                        EvLock();
                        s->flags &= ~HF_SET;
                        EvUnlock();
                    }
                }
                return WAIT_OBJECT_0;
            }
        }
        else
        {

            for (DWORD i = 0; i < n; ++i)
                if (WaitForSingleObject(hs[i], 0) == WAIT_OBJECT_0)
                    return WAIT_OBJECT_0 + i;
        }
        if (ms != INFINITE && (NowUs() - start) / 1000 >= (uint64_t)ms)
            return WAIT_TIMEOUT;
        sceKernelDelayThread(200);
    }
}

HANDLE WINAPI CreateMutexA(LPSECURITY_ATTRIBUTES, BOOL initial, LPCSTR name)
{

    SceUID uid = sceKernelCreateMutex(name ? name : "s4mutex",
                                      SCE_KERNEL_MUTEX_ATTR_RECURSIVE,
                                      initial ? 1 : 0, 0);
    return uid < 0 ? 0 : AllocHandle(H_MUTEX, uid);
}
BOOL WINAPI ReleaseMutex(HANDLE h)
{
    HandleSlot* s = Lookup(h);
    return s && s->type == H_MUTEX ? sceKernelUnlockMutex(s->id, 1) >= 0 : FALSE;
}
HANDLE WINAPI CreateSemaphoreA(LPSECURITY_ATTRIBUTES, LONG init, LONG max, LPCSTR name)
{

    SceUID uid = sceKernelCreateSema(name ? name : "s4sema", 0, init,
                                     max > 0 ? max : 0x7fffffff, 0);
    return uid < 0 ? 0 : AllocHandle(H_SEMA, uid);
}
HANDLE WINAPI CreateSemaphoreW(LPSECURITY_ATTRIBUTES, LONG init, LONG max, LPCWSTR)
{
    return CreateSemaphoreA(0, init, max, 0);
}
BOOL WINAPI ReleaseSemaphore(HANDLE h, LONG n, LPLONG prev)
{
    HandleSlot* s = Lookup(h);
    if (!s || s->type != H_SEMA)
        return FALSE;
    if (prev) *prev = 0;
    return sceKernelSignalSema(s->id, n) >= 0;
}
HANDLE WINAPI CreateEventA(LPSECURITY_ATTRIBUTES, BOOL manual, BOOL initial, LPCSTR name)
{
    (void)name;

    HANDLE h = AllocHandle(H_EVENT, -1);
    HandleSlot* s = Lookup(h);
    if (!s)
        return 0;
    s->flags = (manual ? HF_MANUAL : 0) | (initial ? HF_SET : 0);
    return h;
}
HANDLE WINAPI CreateEventW(LPSECURITY_ATTRIBUTES sa, BOOL manual, BOOL initial, LPCWSTR name)
{
    (void)name;
    return CreateEventA(sa, manual, initial, 0);
}
BOOL WINAPI SetEvent(HANDLE h)
{
    HandleSlot* s = Lookup(h);
    if (!s || s->type != H_EVENT)
        return FALSE;

    EvLock();
    s->flags |= HF_SET;
    EvUnlock();
    return TRUE;
}
BOOL WINAPI ResetEvent(HANDLE h)
{
    HandleSlot* s = Lookup(h);
    if (!s || s->type != H_EVENT)
        return FALSE;
    EvLock();
    s->flags &= ~HF_SET;
    EvUnlock();
    return TRUE;
}

void WINAPI InitializeCriticalSection(LPCRITICAL_SECTION cs)
{

    SceUID uid = sceKernelCreateMutex("s4cs", SCE_KERNEL_MUTEX_ATTR_RECURSIVE, 0, 0);
    if (uid < 0)
    {
        static int s_n = 0;
        if (s_n++ < 4)
            Stage4Log("CS create failed 0x%08x", uid);
    }
    *(int**)cs = (int*)(uintptr_t)uid;
}
void WINAPI EnterCriticalSection(LPCRITICAL_SECTION cs)
{
    int rc = sceKernelLockMutex((SceUID)(uintptr_t)(*(int**)cs), 1, 0);
    if (rc < 0)
    {
        static int s_n = 0;
        if (s_n++ < 4)
            Stage4Log("CS enter failed 0x%08x (cs=%p)", rc, (void*)cs);
    }
}
void WINAPI LeaveCriticalSection(LPCRITICAL_SECTION cs)
{
    sceKernelUnlockMutex((SceUID)(uintptr_t)(*(int**)cs), 1);
}
void WINAPI DeleteCriticalSection(LPCRITICAL_SECTION cs)
{
    sceKernelDeleteMutex((SceUID)(uintptr_t)(*(int**)cs));
    *(int**)cs = 0;
}
BOOL WINAPI TryEnterCriticalSection(LPCRITICAL_SECTION cs)
{
    return sceKernelTryLockMutex((SceUID)(uintptr_t)(*(int**)cs), 1) >= 0;
}

HANDLE WINAPI CreateToolhelp32Snapshot(DWORD, DWORD) { return INVALID_HANDLE_VALUE; }
BOOL WINAPI Thread32First(HANDLE, THREADENTRY32*) { return FALSE; }
BOOL WINAPI Thread32Next(HANDLE, THREADENTRY32*) { return FALSE; }
HANDLE WINAPI OpenThread(DWORD, BOOL, DWORD) { return 0; }
BOOL WINAPI GetThreadContext(HANDLE, LPCONTEXT) { return FALSE; }
BOOL WINAPI SetThreadContext(HANDLE, const CONTEXT*) { return FALSE; }

extern "C" void R0HitchAdd(int cat, double ms);
namespace { struct R0HitchTimer { int c; SceUInt64 t; explicit R0HitchTimer(int cc) : c(cc), t(sceKernelGetProcessTimeWide()) {}
    ~R0HitchTimer() { R0HitchAdd(c, (double)(sceKernelGetProcessTimeWide() - t) / 1000.0); } }; }
extern "C" void R0LangPath(char* path, unsigned n);
extern "C" int R0CiPath(const char* path, char* out, unsigned n) { return R0CiResolve(path, out, n) ? 1 : 0; }
HANDLE WINAPI CreateFileA(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
                          DWORD disposition, DWORD flags, HANDLE tmpl)
{
    (void)share; (void)sa; (void)flags; (void)tmpl;
    R0HitchTimer r0ht(1);
    char path[512];
    VitaPath(name, path, sizeof(path));
    if (disposition == OPEN_EXISTING && !(access & GENERIC_WRITE)) R0LangPath(path, sizeof(path));
    int oflags = 0;
    int mode = 0;
    bool hasAccess = (access & (GENERIC_WRITE | GENERIC_READ)) != 0;
    switch (disposition)
    {
    case CREATE_NEW: oflags |= SCE_O_CREAT | SCE_O_EXCL; break;
    case CREATE_ALWAYS: oflags |= SCE_O_CREAT | SCE_O_TRUNC; break;
    case OPEN_EXISTING: oflags |= 0; break;
    case OPEN_ALWAYS: oflags |= SCE_O_CREAT; break;
    case TRUNCATE_EXISTING: oflags |= SCE_O_TRUNC; break;
    }
    if (!hasAccess || (access & GENERIC_WRITE))
        oflags |= SCE_O_WRONLY;
    else
        oflags |= SCE_O_RDONLY;
    if ((access & GENERIC_READ) && (access & GENERIC_WRITE))
        oflags = (oflags & ~SCE_O_WRONLY) | SCE_O_RDWR;
    const bool addonLog = R0AddonFix() && CiHas(path, "addon");
    if (addonLog) Stage4Log("R0ADDON open %s", path);
    SceUID fd = sceIoOpen(path, oflags, 0666);
    if (fd < 0 && R0AddonFix())
    {

        if (R0FileLog()) Stage4Log("R0FILE retry %s", path);
        char fixed[512];
        if (R0CiResolve(path, fixed, sizeof(fixed)) && strcmp(fixed, path) != 0)
        {
            if (R0FileLog()) Stage4Log("R0FILE casefix %s -> %s", path, fixed);
            fd = sceIoOpen(fixed, oflags, 0666);
            if (fd >= 0) Stage4Log("R0ADDON casefix %s -> %s", path, fixed);
        }
    }
    if (R0FileLog())
        Stage4Log("R0FILE open 0x%x %s -> %s", (unsigned)oflags, path, fd >= 0 ? "ok" : "FAIL");
    if (fd < 0)
    {
        if (addonLog) Stage4Log("R0ADDON open %s -> FAIL", path);
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    if (addonLog) Stage4Log("R0ADDON open %s -> ok fd 0x%08x", path, (unsigned)fd);
    return AllocHandle(H_FILE, fd);
}

BOOL WINAPI ReadFile(HANDLE h, LPVOID buf, DWORD n, LPDWORD read, LPOVERLAPPED ov)
{
    (void)ov;
    HandleSlot* s = Lookup(h);
    if (!s || s->type != H_FILE)
        return FALSE;
    const SceUInt64 t0 = sceKernelGetProcessTimeWide();
    int r = sceIoRead(s->id, buf, n);
    R0HitchAdd(0, (double)(sceKernelGetProcessTimeWide() - t0) / 1000.0);
    if (r < 0)
        return FALSE;
    if (read) *read = (DWORD)r;
    return TRUE;
}

BOOL WINAPI WriteFile(HANDLE h, LPCVOID buf, DWORD n, LPDWORD written, LPOVERLAPPED ov)
{
    (void)ov;
    HandleSlot* s = Lookup(h);
    if (!s || s->type != H_FILE)
        return FALSE;
    int r = sceIoWrite(s->id, buf, n);
    if (r < 0)
        return FALSE;
    if (written) *written = (DWORD)r;
    return TRUE;
}

DWORD WINAPI SetFilePointer(HANDLE h, LONG lo, PLONG hi, DWORD method)
{
    HandleSlot* s = Lookup(h);
    if (!s || s->type != H_FILE)
        return 0xFFFFFFFF;
    int whence = (method == FILE_BEGIN) ? SCE_SEEK_SET : (method == FILE_CURRENT) ? SCE_SEEK_CUR : SCE_SEEK_END;
    int64_t off = (int64_t)lo;
    if (hi) off |= ((int64_t)*hi) << 32;
    off = sceIoLseek(s->id, off, whence);
    if (off < 0)
        return 0xFFFFFFFF;
    if (hi) *hi = (LONG)(off >> 32);
    return (DWORD)off;
}

BOOL WINAPI SetFilePointerEx(HANDLE h, LARGE_INTEGER dist, PLARGE_INTEGER newPos, DWORD method)
{
    LONG hi = dist.HighPart;
    DWORD lo = SetFilePointer(h, dist.LowPart, &hi, method);
    if (lo == 0xFFFFFFFF)
        return FALSE;
    if (newPos)
    {
        newPos->LowPart = lo;
        newPos->HighPart = hi;
    }
    return TRUE;
}

DWORD WINAPI GetFileSize(HANDLE h, LPDWORD hi)
{
    HandleSlot* s = Lookup(h);
    if (!s || s->type != H_FILE)
        return 0xFFFFFFFF;
    SceIoStat st;
    memset(&st, 0, sizeof(st));
    if (sceIoGetstatByFd(s->id, &st) < 0)
        return 0xFFFFFFFF;
    if (hi) *hi = (DWORD)(st.st_size >> 32);
    return (DWORD)st.st_size;
}

BOOL WINAPI CloseHandle(HANDLE h)
{
    HandleSlot* s = Lookup(h);
    if (!s)
        return FALSE;
    switch (s->type)
    {
    case H_FILE: sceIoClose(s->id); break;
    case H_THREAD:   break;
    case H_MUTEX: sceKernelDeleteMutex(s->id); break;
    case H_SEMA: sceKernelDeleteSema(s->id); break;
    case H_EVENT:   break;
    }
    ReleaseHandle(h);
    return TRUE;
}

BOOL WINAPI DeleteFileA(LPCSTR name)
{
    char path[512];
    VitaPath(name, path, sizeof(path));
    return sceIoRemove(path) >= 0;
}
BOOL WINAPI CreateDirectoryA(LPCSTR name, LPSECURITY_ATTRIBUTES)
{
    char path[512];
    VitaPath(name, path, sizeof(path));
    return sceIoMkdir(path, 0777) >= 0;
}
DWORD WINAPI GetCurrentDirectoryA(DWORD n, LPSTR buf)
{
    if (buf && n)
        strncpy(buf, "ux0:data/swbf2/GameData", n);
    return 24;
}
BOOL WINAPI SetCurrentDirectoryA(LPCSTR) { return TRUE; }
DWORD WINAPI GetModuleFileNameA(HMODULE, LPSTR buf, DWORD n)
{
    if (buf && n)
        snprintf(buf, n, "ux0:app/SWBFDECMP/eboot.bin");
    return 24;
}
DWORD WINAPI GetTempPathA(DWORD n, LPSTR buf)
{
    if (buf && n)
        snprintf(buf, n, "ux0:data/swbf2/");
    return 16;
}
BOOL WINAPI GetDiskFreeSpaceA(LPCSTR, LPDWORD a, LPDWORD b, LPDWORD c, LPDWORD d)
{
    if (a) *a = 512;
    if (b) *b = 8;
    if (c) *c = 0x10000;
    if (d) *d = 0x10000;
    return TRUE;
}
BOOL WINAPI GetDiskFreeSpaceExW(LPCWSTR, PULARGE_INTEGER a, PULARGE_INTEGER b, PULARGE_INTEGER c)
{
    if (a) a->QuadPart = 0x10000000LL;
    if (b) b->QuadPart = 0x10000000LL;
    if (c) c->QuadPart = 0x10000000LL;
    return TRUE;
}

struct FindState
{
    SceUID dir;
    char pattern[256];
    bool addonLog;
};

static bool GlobMatch(const char* pat, const char* name)
{
    const char* star = 0;
    const char* mark = 0;
    while (*name)
    {
        if (*pat == '*')
        {
            star = pat++;
            mark = name;
        }
        else if (*pat == '?' || tolower((unsigned char)*pat) == tolower((unsigned char)*name))
        {
            ++pat; ++name;
        }
        else if (star)
        {
            pat = star + 1;
            name = ++mark;
        }
        else
        {
            return false;
        }
    }
    while (*pat == '*') ++pat;
    return *pat == 0;
}

HANDLE WINAPI FindFirstFileA(LPCSTR spec, LPWIN32_FIND_DATAA data)
{
    char path[512];
    VitaPath(spec, path, sizeof(path));
    char* slash = strrchr(path, '/');
    char dir[512];
    if (slash)
    {
        size_t n = (size_t)(slash - path);
        memcpy(dir, path, n);
        dir[n] = 0;
    }
    else
    {
        strcpy(dir, ".");
    }
    SceUID d = sceIoDopen(dir);
    if (d < 0 && R0AddonFix())
    {

        if (R0FileLog()) Stage4Log("R0FILE find retry %s", dir);
        char fixed[512];
        if (R0CiResolve(dir, fixed, sizeof(fixed)) && strcmp(fixed, dir) != 0)
        {
            if (R0FileLog()) Stage4Log("R0FILE find casefix %s -> %s", dir, fixed);
            d = sceIoDopen(fixed);
            if (d >= 0) Stage4Log("R0ADDON casefix %s -> %s", dir, fixed);
        }
    }
    if (d < 0)
    {
        if (R0FileLog()) Stage4Log("R0FILE find %s -> FAIL (dir %s)", spec, dir);
        if (R0AddonFix() && CiHas(spec, "addon")) Stage4Log("R0ADDON scan %s -> no directory", spec);
        return INVALID_HANDLE_VALUE;
    }
    FindState* f = new FindState();
    f->dir = d;
    f->addonLog = R0AddonFix() && CiHas(spec, "addon");
    if (f->addonLog) Stage4Log("R0ADDON scan %s -> dir %s", spec, dir);
    if (R0FileLog()) Stage4Log("R0FILE find %s -> dir %s", spec, dir);
    snprintf(f->pattern, sizeof(f->pattern), "%s", slash ? slash + 1 : path);
    if (!FindNextFileA((HANDLE)f, data))
    {
        FindClose((HANDLE)f);
        return INVALID_HANDLE_VALUE;
    }
    return (HANDLE)f;
}

BOOL WINAPI FindNextFileA(HANDLE h, LPWIN32_FIND_DATAA data)
{
    FindState* f = (FindState*)h;
    if (!f || h == INVALID_HANDLE_VALUE)
        return FALSE;
    SceIoDirent de;
    memset(&de, 0, sizeof(de));
    while (sceIoDread(f->dir, &de) > 0)
    {
        if (!GlobMatch(f->pattern, de.d_name))
        {
            memset(&de, 0, sizeof(de));
            continue;
        }
        memset(data, 0, sizeof(*data));
        strncpy(data->cFileName, de.d_name, MAX_PATH - 1);
        data->dwFileAttributes = (de.d_stat.st_mode & SCE_S_IFDIR) ? FILE_ATTRIBUTE_DIRECTORY
                                                                   : FILE_ATTRIBUTE_NORMAL;
        data->nFileSizeLow = (DWORD)de.d_stat.st_size;
        if (f->addonLog)
            Stage4Log("R0ADDON scan hit %s attrib 0x%08x", de.d_name, (unsigned)data->dwFileAttributes);
        return TRUE;
    }
    return FALSE;
}

BOOL WINAPI FindClose(HANDLE h)
{
    FindState* f = (FindState*)h;
    if (!f || h == INVALID_HANDLE_VALUE)
        return FALSE;
    sceIoDclose(f->dir);
    delete f;
    return TRUE;
}

intptr_t _findfirst(const char* spec, struct _finddata_t* data)
{
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(spec, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return -1;
    memset(data, 0, sizeof(*data));
    data->attrib = fd.dwFileAttributes;
    data->size = (long)fd.nFileSizeLow;
    strncpy(data->name, fd.cFileName, sizeof(data->name) - 1);
    return (intptr_t)h;
}

int _findnext(intptr_t h, struct _finddata_t* data)
{
    WIN32_FIND_DATAA fd;
    if (!FindNextFileA((HANDLE)h, &fd))
        return -1;
    memset(data, 0, sizeof(*data));
    data->attrib = fd.dwFileAttributes;
    data->size = (long)fd.nFileSizeLow;
    strncpy(data->name, fd.cFileName, sizeof(data->name) - 1);
    return 0;
}

int _findclose(intptr_t h)
{
    return FindClose((HANDLE)h) ? 0 : -1;
}

static void W2A(const wchar_t* in, char* out, size_t n)
{
    size_t i = 0;
    for (; in && in[i] && i + 1 < n; ++i) out[i] = (in[i] < 256) ? (char)in[i] : '?';
    out[i] = 0;
}
static void A2W(const char* in, wchar_t* out, size_t n)
{
    size_t i = 0;
    for (; in && in[i] && i + 1 < n; ++i) out[i] = (wchar_t)(unsigned char)in[i];
    out[i] = 0;
}
extern "C" FILE* _wfopen(const wchar_t* name, const wchar_t* mode)
{
    char n[512], m[16], path[512];
    W2A(name, n, sizeof(n)); W2A(mode, m, sizeof(m));
    VitaPath(n, path, sizeof(path));
    FILE* f = fopen(path, m);
    Stage4Log("SAVE _wfopen %s %s -> %p", path, m, (void*)f);
    return f;
}
extern "C" int _wremove(const wchar_t* name)
{
    char n[512], path[512];
    W2A(name, n, sizeof(n)); VitaPath(n, path, sizeof(path));
    return sceIoRemove(path) >= 0 ? 0 : -1;
}
extern "C" int _wmkdir(const wchar_t* name)
{
    char n[512], path[512];
    W2A(name, n, sizeof(n)); VitaPath(n, path, sizeof(path));
    const int r = sceIoMkdir(path, 0777);
    Stage4Log("SAVE _wmkdir %s -> 0x%08x", path, (unsigned)r);
    return (r >= 0 || r == (int)0x80010011  ) ? 0 : -1;
}
extern "C" wchar_t* _wmakepath(wchar_t* path, const wchar_t* drv, const wchar_t* dir, const wchar_t* name,
                               const wchar_t* ext)
{

    path[0] = 0;
    if (drv && drv[0]) wcscat(path, drv);
    if (dir && dir[0])
    {
        wcscat(path, dir);
        const size_t n = wcslen(path);
        if (path[n - 1] != L'\\' && path[n - 1] != L'/') wcscat(path, L"\\");
    }
    if (name) wcscat(path, name);
    if (ext && ext[0])
    {
        if (ext[0] != L'.') wcscat(path, L".");
        wcscat(path, ext);
    }
    return path;
}
extern "C" void _wsplitpath(const wchar_t* path, wchar_t* drv, wchar_t* dir, wchar_t* name, wchar_t* ext)
{
    if (drv) drv[0] = 0;
    if (dir) dir[0] = 0;
    if (name) name[0] = 0;
    if (ext) ext[0] = 0;
    if (!path) return;
    const wchar_t* base = path;
    for (const wchar_t* p = path; *p; ++p) if (*p == L'\\' || *p == L'/' || *p == L':') base = p + 1;
    if (dir) { size_t n = (size_t)(base - path); wcsncpy(dir, path, n); dir[n] = 0; }
    const wchar_t* dot = 0;
    for (const wchar_t* p = base; *p; ++p) if (*p == L'.') dot = p;
    if (!dot) dot = base + wcslen(base);
    if (name) { size_t n = (size_t)(dot - base); wcsncpy(name, base, n); name[n] = 0; }
    if (ext) wcscpy(ext, dot);
}
static void FindToW(const WIN32_FIND_DATAA& fd, struct _wfinddata_t* data)
{
    memset(data, 0, sizeof(*data));
    data->attrib = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? 0x10 : 0x00;
    data->size = (long)fd.nFileSizeLow;
    A2W(fd.cFileName, data->name, 260);
}
extern "C" long _wfindfirst(const wchar_t* spec, struct _wfinddata_t* data)
{
    char n[512];
    W2A(spec, n, sizeof(n));
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(n, &fd);
    if (h == INVALID_HANDLE_VALUE) { errno = ENOENT; return -1; }
    FindToW(fd, data);
    return (long)(intptr_t)h;
}
extern "C" int _wfindnext(long h, struct _wfinddata_t* data)
{
    WIN32_FIND_DATAA fd;
    if (!FindNextFileA((HANDLE)(intptr_t)h, &fd)) return -1;
    FindToW(fd, data);
    return 0;
}

HMODULE WINAPI GetModuleHandleA(LPCSTR) { return (HMODULE)(uintptr_t)0x400000; }
HMODULE WINAPI GetModuleHandleW(LPCWSTR) { return (HMODULE)(uintptr_t)0x400000; }
HMODULE WINAPI LoadLibraryA(LPCSTR) { return 0; }
HMODULE WINAPI LoadLibraryW(LPCWSTR) { return 0; }
FARPROC WINAPI GetProcAddress(HMODULE, LPCSTR) { return 0; }
BOOL WINAPI FreeLibrary(HMODULE) { return TRUE; }
void WINAPI GetStartupInfoA(LPSTARTUPINFOA si)
{
    if (si) memset(si, 0, sizeof(*si));
}
LANGID WINAPI GetUserDefaultLangID(void) { return 0x0409; }
BOOL WINAPI IsDBCSLeadByteEx(UINT, BYTE) { return FALSE; }

BOOL WINAPI GetVersionExA(LPOSVERSIONINFOA vi)
{
    if (!vi)
        return FALSE;
    DWORD size = vi->dwOSVersionInfoSize;
    memset(vi, 0, size);
    vi->dwOSVersionInfoSize = size;
    vi->dwMajorVersion = 5;
    vi->dwMinorVersion = 1;
    vi->dwPlatformId = VER_PLATFORM_WIN32_NT;
    strcpy(vi->szCSDVersion, "Vita");
    return TRUE;
}

int WINAPI MultiByteToWideChar(UINT cp, DWORD flags, LPCSTR in, int inLen, LPWSTR out, int outLen)
{
    (void)cp; (void)flags;
    if (!in) return 0;
    int n = 0;
    while ((inLen < 0 || n < inLen) && in[n]) ++n;
    if (inLen < 0) ++n;
    if (!out || outLen == 0) return n;
    int k = n < outLen ? n : outLen;
    for (int i = 0; i < k; ++i) out[i] = (WCHAR)(unsigned char)in[i];
    return k;
}

int WINAPI WideCharToMultiByte(UINT cp, DWORD flags, LPCWSTR in, int inLen, LPSTR out, int outLen,
                               LPCSTR def, LPBOOL used)
{
    (void)cp; (void)flags; (void)def;
    if (used) *used = FALSE;
    if (!in) return 0;
    int n = 0;
    while ((inLen < 0 || n < inLen) && in[n]) ++n;
    if (inLen < 0) ++n;
    if (!out || outLen == 0) return n;
    int k = n < outLen ? n : outLen;
    for (int i = 0; i < k; ++i) out[i] = (in[i] < 256) ? (char)in[i] : '?';
    return k;
}

LPSTR WINAPI lstrcpyA(LPSTR d, LPCSTR s) { return strcpy(d, s); }
LPSTR WINAPI lstrcatA(LPSTR d, LPCSTR s) { return strcat(d, s); }
int WINAPI lstrlenA(LPCSTR s) { return (int)strlen(s); }
int WINAPI lstrlenW(LPCWSTR s) { int n = 0; while (s && s[n]) ++n; return n; }
LPWSTR WINAPI lstrcpyW(LPWSTR d, LPCWSTR s)
{
    int i = 0;
    while (s[i]) { d[i] = s[i]; ++i; }
    d[i] = 0;
    return d;
}

void WINAPI OutputDebugStringA(LPCSTR s) { Stage4Log("DBG %s", s); }

PVOID WINAPI AddVectoredExceptionHandler(ULONG, PVECTORED_EXCEPTION_HANDLER) { return 0; }
ULONG WINAPI RemoveVectoredExceptionHandler(PVOID) { return 0; }
LPTOP_LEVEL_EXCEPTION_FILTER WINAPI SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER f) { return f; }
BOOL WINAPI IsDebuggerPresent(void) { return FALSE; }

}
