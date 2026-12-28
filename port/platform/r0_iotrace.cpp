
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/io/dirent.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <stdio.h>
#include <string.h>
extern "C" void Stage4Log(const char* fmt, ...);
namespace {
const int kFd = 64;
struct FdName { int fd; char name[72]; };
FdName s_fd[kFd];
int s_open = 0;
void Tail(char* out, size_t n, const char* p) { const size_t l = strlen(p); snprintf(out, n, "%s", l >= n ? p + (l - n + 1) : p); }
void Remember(int fd, const char* p)
{
    if (fd < 0) return;
    int f = -1;
    for (int i = 0; i < kFd; ++i) { if (s_fd[i].fd == fd) { f = i; break; } if (f < 0 && s_fd[i].fd == 0) f = i; }
    if (f >= 0) { Tail(s_fd[f].name, sizeof(s_fd[f].name), p); s_fd[f].fd = fd; }
}
const char* NameOf(int fd) { for (int i = 0; i < kFd; ++i) if (s_fd[i].fd == fd) return s_fd[i].name; return "?"; }
struct T
{
    const char* op; const char* name; long long n; SceUInt64 t0; int others;
    T(const char* o, const char* nm, long long c) : op(o), name(nm), n(c), t0(sceKernelGetProcessTimeWide()), others(__atomic_fetch_add(&s_open, 1, __ATOMIC_RELAXED)) {}
    ~T()
    {
        const SceUInt64 d = sceKernelGetProcessTimeWide() - t0;
        __atomic_fetch_sub(&s_open, 1, __ATOMIC_RELAXED);
        if (d < 200000) return;
        SceKernelThreadInfo ti; memset(&ti, 0, sizeof(ti)); ti.size = sizeof(ti);
        sceKernelGetThreadInfo(sceKernelGetThreadId(), &ti);
        Stage4Log("R0IO %s %s n=%lld start=%u ms took=%u ms others=%d thread=%s", op, name, n, (unsigned)(t0 / 1000), (unsigned)(d / 1000), others, ti.name);
    }
};
}
extern "C" {
SceUID __real_sceIoOpen(const char*, int, SceMode); int __real_sceIoClose(SceUID);
SceSSize __real_sceIoRead(SceUID, void*, SceSize); SceSSize __real_sceIoWrite(SceUID, const void*, SceSize);
SceOff __real_sceIoLseek(SceUID, SceOff, int); long __real_sceIoLseek32(SceUID, long, int);
int __real_sceIoRemove(const char*); int __real_sceIoRename(const char*, const char*);
SceUID __real_sceIoDopen(const char*); int __real_sceIoGetstat(const char*, SceIoStat*);
SceUID __wrap_sceIoOpen(const char* p, int fl, SceMode m) { SceUID r; { char nm[96]; char a[72]; Tail(a, sizeof(a), p); snprintf(nm, sizeof(nm), "%s fl=%x", a, fl); T t("open", nm, 0); r = __real_sceIoOpen(p, fl, m); } Remember(r, p); return r; }
int __wrap_sceIoClose(SceUID f)
{
    char nm[72]; snprintf(nm, sizeof(nm), "%s", NameOf(f));
    for (int i = 0; i < kFd; ++i) if (s_fd[i].fd == f) s_fd[i].fd = 0;
    T t("close", nm, 0); return __real_sceIoClose(f);
}
SceSSize __wrap_sceIoRead(SceUID f, void* b, SceSize n) { T t("read", NameOf(f), n); return __real_sceIoRead(f, b, n); }
SceSSize __wrap_sceIoWrite(SceUID f, const void* b, SceSize n) { T t("write", NameOf(f), n); return __real_sceIoWrite(f, b, n); }
SceOff __wrap_sceIoLseek(SceUID f, SceOff o, int w) { T t("seek", NameOf(f), o); return __real_sceIoLseek(f, o, w); }
long __wrap_sceIoLseek32(SceUID f, long o, int w) { T t("seek32", NameOf(f), o); return __real_sceIoLseek32(f, o, w); }
int __wrap_sceIoRemove(const char* p) { T t("remove", p, 0); return __real_sceIoRemove(p); }
int __wrap_sceIoRename(const char* a, const char* b) { T t("rename", a, 0); return __real_sceIoRename(a, b); }
SceUID __wrap_sceIoDopen(const char* p) { T t("dopen", p, 0); return __real_sceIoDopen(p); }
int __wrap_sceIoGetstat(const char* p, SceIoStat* s) { T t("getstat", p, 0); return __real_sceIoGetstat(p, s); }
}
