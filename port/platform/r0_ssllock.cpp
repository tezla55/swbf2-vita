
#include <psp2/kernel/threadmgr.h>
#include <pthread.h>
#include <stdlib.h>
extern "C" void Stage4Log(const char* fmt, ...);
extern "C" { int g_r0OldLocks = 0, g_r0SemCap = 0; int g_r0SslLocks = 0, g_r0Sems = 0, g_r0SemFail = 0; }
struct R0SslLock { volatile int n; pthread_rwlock_t old; bool isOld; };
extern "C" {
void* CRYPTO_THREAD_lock_new(void)
{
    R0SslLock* l = (R0SslLock*)calloc(1, sizeof(R0SslLock)); if (!l) return 0;
    if (g_r0OldLocks) { l->isOld = true; if (pthread_rwlock_init(&l->old, 0)) { free(l); return 0; } }
    __sync_fetch_and_add(&g_r0SslLocks, 1); return l;
}
int CRYPTO_THREAD_read_lock(void* p)
{
    R0SslLock* l = (R0SslLock*)p; if (l->isOld) return pthread_rwlock_rdlock(&l->old) == 0;
    for (;;) { const int n = l->n; if (n >= 0 && __sync_bool_compare_and_swap(&l->n, n, n + 1)) return 1; if (n < 0) sceKernelDelayThread(100); }
}
int CRYPTO_THREAD_write_lock(void* p)
{
    R0SslLock* l = (R0SslLock*)p; if (l->isOld) return pthread_rwlock_wrlock(&l->old) == 0;
    while (!__sync_bool_compare_and_swap(&l->n, 0, -1)) sceKernelDelayThread(100); return 1;
}
int CRYPTO_THREAD_unlock(void* p)
{
    R0SslLock* l = (R0SslLock*)p; if (l->isOld) return pthread_rwlock_unlock(&l->old) == 0;
    if (l->n < 0) __sync_lock_release(&l->n); else __sync_fetch_and_sub(&l->n, 1); return 1;
}
void CRYPTO_THREAD_lock_free(void* p)
{
    R0SslLock* l = (R0SslLock*)p; if (!l) return; if (l->isOld) pthread_rwlock_destroy(&l->old); free(l); __sync_fetch_and_sub(&g_r0SslLocks, 1);
}
SceUID __real_sceKernelCreateSema(const char*, SceUInt, int, int, SceKernelSemaOptParam*); int __real_sceKernelDeleteSema(SceUID);
SceUID __wrap_sceKernelCreateSema(const char* n, SceUInt a, int i, int m, SceKernelSemaOptParam* o)
{
    const SceUID r = g_r0SemCap && g_r0Sems >= g_r0SemCap ? (SceUID)0x80020190 : __real_sceKernelCreateSema(n, a, i, m, o);
    if (r >= 0) __sync_fetch_and_add(&g_r0Sems, 1); else if (__sync_fetch_and_add(&g_r0SemFail, 1) == 0) Stage4Log("R0SEMA first refusal 0x%08X at %d semaphores, %d ssl locks", r, g_r0Sems, g_r0SslLocks);
    return r;
}
int __wrap_sceKernelDeleteSema(SceUID s) { const int r = __real_sceKernelDeleteSema(s); if (r >= 0) __sync_fetch_and_sub(&g_r0Sems, 1); return r; }
}

#include <psp2/kernel/rng.h>
#include <openssl/rand.h>
#include <openssl/ssl.h>
extern "C" int curl_global_init(long);
static int R0RandBytes(unsigned char* p, int n) { while (n > 0) { const int k = n < 64 ? n : 64; if (sceKernelGetRandomNumber(p, k) < 0) return 0; p += k; n -= k; } return 1; }
static int R0RandReady(void) { return 1; }
extern "C" void R0SslRandom(void)
{
    static bool done; if (done) return; done = true;
    const int a = OPENSSL_init_ssl(0, 0), b = curl_global_init(3); Stage4Log("R0SSL ready: %d, %d", a, b);
    unsigned char t[32]; if (!R0RandBytes(t, sizeof t)) { Stage4Log("R0SSL the kernel gives no random numbers"); return; }
    static RAND_METHOD m; m.bytes = R0RandBytes; m.pseudorand = R0RandBytes; m.status = R0RandReady; const int ok = RAND_set_rand_method(&m); Stage4Log("R0SSL random numbers from the kernel: %d", ok);
}
