
#include <psp2/net/net.h>
#include <psp2/kernel/threadmgr.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <openssl/bn.h>
#include <openssl/err.h>
#include <openssl/rand.h>
#include <openssl/rsa.h>
#include <openssl/sha.h>
extern "C" void Stage4Log(const char* fmt, ...);
extern "C" unsigned R0LanAddr(void);
extern "C" void R0SslRandom(void);
extern "C" bool R0GogStoreLogin(const char* t);
#define R0_LINK_PORT 36560
typedef unsigned char u8;
static volatile int g_want, g_run, g_phase, g_code = -1;

static bool Open(RSA* k, const u8* p, int n, char* out, int cap)
{
    int at = 0;
    for (int i = 0; i < n; ++i)
    {
        u8 b[256]; const int r = RSA_private_decrypt(256, p + i * 256, b, k, RSA_PKCS1_OAEP_PADDING);
        if (r <= 0 || at + r >= cap) return false;
        memcpy(out + at, b, r); at += r;
    }
    out[at] = 0;
    for (int i = 0; i < at; ++i) if (out[i] <= ' ' || out[i] > '~') return false;
    return at > 0;
}
static void Serve(int fd, RSA* k)
{
    u8 mod[256], promise[32] = { 0 }; bool have = false; int quiet = 0;
    BN_bn2binpad(RSA_get0_n(k), mod, 256);
    SceNetSockaddrIn who; memset(&who, 0, sizeof who);
    while (g_want)
    {
        u8 b[1400]; SceNetSockaddrIn a; unsigned al = sizeof a;
        const int n = sceNetRecvfrom(fd, b, sizeof b, SCE_NET_MSG_DONTWAIT, (SceNetSockaddr*)&a, &al);
        if (n < 0)
        {
            sceKernelDelayThread(30000);
            if (have && ++quiet > 700) { have = false; g_code = -1; if (g_phase == 3) g_phase = 2; }
            continue;
        }
        if (n < 6 || memcmp(b, "R0LK1", 5)) continue;
        const bool same = have && a.sin_addr.s_addr == who.sin_addr.s_addr && a.sin_port == who.sin_port;
        u8 r[5 + 1 + 8 + 256]; memcpy(r, "R0LK1", 5); int rn = 0;
        if (b[5] == '?' && n == 38)
        {
            if (have && !same) continue;
            if (!have || memcmp(promise, b + 6, 32)) { memcpy(promise, b + 6, 32); who = a; have = true; g_code = -1; g_phase = 2; }
            r[5] = '!'; memcpy(r + 6, promise, 8); memcpy(r + 14, mod, 256); rn = 270;
        }
        else if (!same) continue;
        else if (b[5] == 'n' && n == 22)
        {
            u8 h[32], m[272]; SHA256(b + 6, 16, h); if (memcmp(h, promise, 32)) continue;
            memcpy(m, mod, 256); memcpy(m + 256, b + 6, 16); SHA256(m, 272, h);
            g_code = (int)(((unsigned)h[0] << 24 | h[1] << 16 | h[2] << 8 | h[3]) % 1000000u);
            if (g_phase == 2) { g_phase = 3; Stage4Log("R0LINK a PC asks, code on the screen"); }
            r[5] = 's'; rn = 6;
        }
        else if (b[5] == 't' && n >= 7 && b[6] >= 1 && b[6] <= 5 && n == 7 + b[6] * 256 && g_phase >= 3)
        {
            if (g_phase == 3)
            {
                char t[1100]; const bool ok = Open(k, b + 7, b[6], t, sizeof t) && R0GogStoreLogin(t); memset(t, 0, sizeof t);
                Stage4Log("R0LINK login %s", ok ? "received and saved" : "NOT usable"); if (ok) g_phase = 4;
            }
            r[5] = g_phase == 4 ? 'k' : 'x'; rn = 6;
        }
        else continue;
        quiet = 0; sceNetSendto(fd, r, rn, 0, (SceNetSockaddr*)&a, sizeof a);
    }
}
static void* Work(void*)
{
    int fd = -1; RSA* k = 0; BIGNUM* e = 0;
    if (R0LanAddr())
    {
        SceNetSockaddrIn a; memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = SCE_NET_AF_INET; a.sin_port = __builtin_bswap16(R0_LINK_PORT);
        fd = sceNetSocket("r0_link", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0); int on = 1;
        if (fd >= 0) sceNetSetsockopt(fd, SCE_NET_SOL_SOCKET, SCE_NET_SO_REUSEADDR, &on, sizeof on);
        if (fd >= 0 && sceNetBind(fd, (SceNetSockaddr*)&a, sizeof a) < 0) { sceNetSocketClose(fd); fd = -1; }
    }
    R0SslRandom();
    int step = 0;
    if (fd >= 0 && (step = 1, RAND_status() == 1) && (step = 2, k = RSA_new()) && (step = 3, e = BN_new()) && (step = 4, BN_set_word(e, RSA_F4)) && (step = 5, RSA_generate_key_ex(k, 2048, e, 0) == 1))
    {
        g_phase = 2; Stage4Log("R0LINK waiting for a PC"); Serve(fd, k);
    }
    else { g_phase = 5; Stage4Log("R0LINK cannot run: step %d, socket %d, ssl error 0x%lX", step, fd, ERR_peek_error()); while (g_want) sceKernelDelayThread(100000); }
    if (k) RSA_free(k); if (e) BN_free(e); if (fd >= 0) sceNetSocketClose(fd);
    g_code = -1; g_phase = 0; __sync_synchronize(); g_run = 0; return 0;
}
extern "C" void R0LinkOpen(int on)
{
    g_want = on; if (!on || g_run) return;
    g_run = 1; g_phase = 1; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 128 * 1024); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    pthread_t t; if (pthread_create(&t, &a, Work, 0)) { g_run = 0; g_phase = 5; } pthread_attr_destroy(&a);
}
extern "C" int R0LinkPhase(void) { return g_phase; }
extern "C" int R0LinkCode(void) { return g_code; }
