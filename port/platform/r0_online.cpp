
#include <psp2/net/net.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/rng.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern "C" void Stage4Log(const char* fmt, ...);
extern "C" unsigned R0LanAddr(void);
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32;

#ifndef R0_ONLINE_SERVER
#define R0_ONLINE_SERVER ""
#endif
#define R0_ONLINE_FILE "ux0:data/swbf2/r0_online.txt"

static inline u32 bs32(u32 v) { return __builtin_bswap32(v); }
static inline u16 bs16(u16 v) { return __builtin_bswap16(v); }
static inline u32 rd32(const u8* p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
static inline void wr32(u8* p, u32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static u32 Now(void) { return (u32)(sceKernelGetProcessTimeWide() / 1000); }

static volatile int g_mode;
static volatile int g_state;
static int s_noDirect;
static int g_fd = -1; static SceUID g_mtx = -1, g_thr = -1;
static u32 g_srvIp; static u16 g_srvPort;
static u8 g_cookie[8], g_tok[8]; static u32 g_id, g_tHello, g_tHeard, g_tCookie;
static u32 g_nTx, g_nRx, g_nRelTx, g_nRelRx, g_nDrop;

struct Peer { u32 id, ip[2]; u16 port[2]; u8 key[8]; u32 epIp; u16 epPort; u8 direct, known; u32 tUse, tAsk, tPunch, tHeard; int nPunch; };
static Peer g_peer[80];
struct Pkt { u32 ip; u16 sport, dport, len; u8 d[1024]; };
static Pkt g_q[96]; static u32 g_qHead, g_qTail;
static struct { u32 id, t; } g_asker[32];
static u32 g_tFind;

struct Lock { Lock() { sceKernelLockMutex(g_mtx, 1, NULL); } ~Lock() { sceKernelUnlockMutex(g_mtx, 1); } };

static int TxTo(u32 ip, u16 port, const void* b, int n)
{
    SceNetSockaddrIn a; memset(&a, 0, sizeof a);
    a.sin_len = sizeof a; a.sin_family = SCE_NET_AF_INET; a.sin_port = port; a.sin_addr.s_addr = ip;
    return g_fd < 0 ? -1 : sceNetSendto(g_fd, b, n, 0, (SceNetSockaddr*)&a, sizeof a);
}
static int ToServer(char t, const void* b, int n)
{
    u8 m[1200]; if (n > (int)sizeof m - 13) return -1;
    memcpy(m, "R0L1", 4); m[4] = t; memcpy(m + 5, g_cookie, 8); if (n) memcpy(m + 13, b, n);
    return TxTo(g_srvIp, g_srvPort, m, n + 13);
}
static Peer* Find(u32 id, bool add)
{
    Peer* old = &g_peer[0];
    for (Peer& p : g_peer) { if (p.id == id) return &p; if (p.tUse < old->tUse) old = &p; }
    if (!add) return 0;
    memset(old, 0, sizeof *old); old->id = id; old->tUse = Now(); return old;
}
static u32 Vip(u32 id) { return bs32(0xC6120000u + id); }
extern "C" int R0OnlineIsVip(u32 ipNet) { return (bs32(ipNet) & 0xFFFE0000u) == 0xC6120000u; }
static void Inject(u32 id, u16 sport, u16 dport, const u8* b, int n)
{
    if (n < 1 || n > (int)sizeof g_q[0].d) return;
    if (g_qHead - g_qTail >= 96) { ++g_nDrop; ++g_qTail; }
    Pkt& p = g_q[g_qHead % 96]; p.ip = Vip(id); p.sport = sport; p.dport = dport; p.len = (u16)n; memcpy(p.d, b, n); ++g_qHead;
}
static void Punch(Peer& p, char t, u32 ip, u16 port)
{
    u8 m[17]; memcpy(m, "R0L1", 4); m[4] = t; wr32(m + 5, g_id); memcpy(m + 9, p.key, 8);
    if (ip && port) TxTo(ip, port, m, sizeof m);
}
static void Hello(void)
{
    u8 b[19]; b[0] = g_mode == 2; const u32 ip = R0LanAddr(); memcpy(b + 1, &ip, 4);
    SceNetSockaddrIn a; unsigned l = sizeof a; memset(&a, 0, sizeof a); sceNetGetsockname(g_fd, (SceNetSockaddr*)&a, &l);
    memcpy(b + 5, &a.sin_port, 2); wr32(b + 7, g_id); memcpy(b + 11, g_tok, 8); ToServer('r', b, 19);
}
static void Handle(const u8* m, int n, u32 ip, u16 port, u32 now)
{
    if (n < 5 || memcmp(m, "R0L1", 4)) return;
    const u8* b = m + 5; n -= 5;
    if (ip == g_srvIp && port == g_srvPort)
    {
        g_tHeard = now;
        switch (m[4])
        {
        case 'C': if (n >= 8) { memcpy(g_cookie, b, 8); g_tCookie = now; Hello(); } return;
        case 'R': if (n >= 10) { if (g_id != rd32(b)) Stage4Log("R0ONLINE registered as %u (mode %d)", rd32(b), g_mode); g_id = rd32(b); g_state = 2; } return;
        case 'Q': if (n >= 9 && g_mode == 2)
        {
            const u32 id = rd32(b); int s = 0;
            for (int i = 0; i < 32; ++i) { if (g_asker[i].id == id) { s = i; break; } if (g_asker[i].t < g_asker[s].t) s = i; }
            g_asker[s].id = id; g_asker[s].t = now; Inject(id, 3656, 3656, b + 4, n - 4);
        } return;
        case 'A': if (n >= 9 && g_mode == 1) Inject(rd32(b), 3656, 3656, b + 4, n - 4); return;
        case 'P': if (n >= 24)
        {
            Peer* p = Find(rd32(b), true);
            if (!p->known) Stage4Log("R0ONLINE introduced to %u", p->id);
            p->known = 1; memcpy(p->key, b + 4, 8);
            memcpy(&p->ip[0], b + 12, 4); memcpy(&p->port[0], b + 16, 2); memcpy(&p->ip[1], b + 18, 4); memcpy(&p->port[1], b + 22, 2);
            p->nPunch = 0; p->tPunch = 0; p->tUse = now;
        } return;
        case 'U': if (n >= 4) if (Peer* p = Find(rd32(b), false)) p->known = p->direct ? 1 : 0; return;
        case 'F': if (n > 8)
        {
            Peer* p = Find(rd32(b), false); if (!p || !p->known) return;
            p->tUse = now; ++g_nRelRx; Inject(p->id, (u16)(b[4] << 8 | b[5]), (u16)(b[6] << 8 | b[7]), b + 8, n - 8);
        } return;
        }
        return;
    }
    if (n < 4 || s_noDirect) return;
    Peer* p = Find(rd32(b), false); if (!p || !p->known) return;
    if ((m[4] == 'h' || m[4] == 'H') && n >= 12 && !memcmp(b + 4, p->key, 8))
    {
        p->tHeard = now;
        if (m[4] == 'h') { Punch(*p, 'H', ip, port); return; }
        if (!p->direct) Stage4Log("R0ONLINE direct path to %u after %d tries", p->id, p->nPunch);
        p->epIp = ip; p->epPort = port; p->direct = 1;
    }
    else if (m[4] == 'd' && n > 8 && p->epIp == ip && p->epPort == port)
    {
        p->tUse = p->tHeard = now; ++g_nRx; Inject(p->id, (u16)(b[4] << 8 | b[5]), (u16)(b[6] << 8 | b[7]), b + 8, n - 8);
    }
}
static bool Resolve(void)
{
    char s[128] = R0_ONLINE_SERVER; FILE* f = fopen(R0_ONLINE_FILE, "r");
    if (f) { if (!fgets(s, sizeof s, f)) s[0] = 0; fclose(f); }
    s[strcspn(s, " \r\n")] = 0; int port = 3655; if (char* c = strchr(s, ':')) { *c = 0; port = atoi(c + 1); }
    if (!s[0]) { g_state = 3; return false; }
    g_srvPort = bs16((u16)port); u32 ip = 0;
    if (sceNetInetPton(SCE_NET_AF_INET, s, &ip) != 1)
    {
        const int r = sceNetResolverCreate("r0online", NULL, 0); SceNetInAddr a; a.s_addr = 0;
        const int rc = r < 0 ? r : sceNetResolverStartNtoa(r, s, &a, 2000000, 2, 0);
        if (r >= 0) sceNetResolverDestroy(r);
        if (rc < 0) { Stage4Log("R0ONLINE server name not found (0x%08X)", (unsigned)rc); return false; }
        ip = a.s_addr;
    }
    g_srvIp = ip; return ip != 0;
}
static int Thread(SceSize, void*)
{
    static u8 m[2048]; u32 tRes = 0, tStat = 0; int tries = 0;
    for (;;)
    {
        u32 now = Now();
        if (!g_mode)
        {
            if (g_fd >= 0)
            {
                Lock l; if (g_id) ToServer('x', 0, 0);
                sceNetSocketClose(g_fd); g_fd = -1; g_id = 0; g_srvIp = 0; g_qTail = g_qHead; memset(g_peer, 0, sizeof g_peer); memset(g_asker, 0, sizeof g_asker);
            }
            sceKernelDelayThread(100000); tRes = 0; continue;
        }
        if (g_fd < 0)
        {
            if (tRes && now - tRes < 5000) { sceKernelDelayThread(100000); continue; }
            tRes = now;
            if (!R0LanAddr() || !Resolve()) continue;
            const int fd = sceNetSocket("r0online", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, SCE_NET_IPPROTO_UDP);
            if (fd < 0) continue;
            SceNetSockaddrIn a; memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = SCE_NET_AF_INET;
            int v = 50000, sz = 0x10000; sceNetBind(fd, (SceNetSockaddr*)&a, sizeof a);
            sceNetSetsockopt(fd, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVTIMEO, &v, sizeof v);
            sceNetSetsockopt(fd, SCE_NET_SOL_SOCKET, SCE_NET_SO_RCVBUF, &sz, sizeof sz);
            Lock l; g_fd = fd; g_id = 0; sceKernelGetRandomNumber(g_tok, 8); g_tCookie = 0; g_tHello = now - 60000; g_tHeard = now;
        }
        SceNetSockaddrIn from; unsigned fl = sizeof from;
        const int n = sceNetRecvfrom(g_fd, m, sizeof m, 0, (SceNetSockaddr*)&from, &fl);
        now = Now();
        if (n < 0) { const int e = *sceNetErrnoLoc(); if (e != SCE_NET_EAGAIN && e != SCE_NET_EWOULDBLOCK) sceKernelDelayThread(50000); }
        Lock l;
        if (n > 0) Handle(m, n, from.sin_addr.s_addr, from.sin_port, now);

        const u32 wait = g_state == 2 ? 10000 : 1000;
        if (now - g_tHello > wait)
        {
            g_tHello = now;
            if (!g_tCookie || now - g_tCookie > 300000 || now - g_tHeard > 25000) { u8 z[24]; memset(z, 0, 24); ToServer('c', z, 24); } else Hello();
            if (now - g_tHeard > 35000 && g_state == 2) { g_state = 1; Stage4Log("R0ONLINE list server silent"); }
            if (g_state != 2 && (++tries % 20) == 0) { u32 o = g_srvIp; if (!Resolve()) g_srvIp = o; }
        }
        for (Peer& p : g_peer) if (p.known && !s_noDirect && now - p.tUse < 60000)
        {
            if (p.direct && now - p.tHeard > 8000) { p.direct = 0; p.nPunch = 0; Stage4Log("R0ONLINE direct path to %u lost, through the server", p.id); }
            const u32 gap = p.direct ? 2000 : p.nPunch < 15 ? 200 : 5000;
            if (now - p.tPunch < gap) continue;
            p.tPunch = now; if (!p.direct) ++p.nPunch;
            if (p.direct) Punch(p, 'h', p.epIp, p.epPort); else for (int i = 0; i < 2; ++i) Punch(p, 'h', p.ip[i], p.port[i]);
        }
        if (now - tStat > 30000) { tStat = now; Stage4Log("R0ONLINE state=%d direct tx=%u rx=%u server tx=%u rx=%u dropped=%u", g_state, g_nTx, g_nRx, g_nRelTx, g_nRelRx, g_nDrop); }
    }
    return 0;
}

extern "C" void R0OnlineNoDirect(int v) { s_noDirect = v; }
extern "C" int R0OnlineMode(void) { return g_mode; }
extern "C" int R0OnlineState(void) { return g_state; }
extern "C" void R0OnlineSetMode(int mode)
{
    if (mode == g_mode) return;
    if (g_thr < 0)
    {
        if (!mode) return;
        g_mtx = sceKernelCreateMutex("r0online", 0, 0, NULL);
        g_thr = sceKernelCreateThread("r0_online", Thread, 0x10000100 - 10, 0x4000, 0, 0, NULL);
        if (g_thr < 0) { Stage4Log("R0ONLINE no thread 0x%08X", (unsigned)g_thr); return; }
        g_state = 1; g_mode = mode; sceKernelStartThread(g_thr, 0, NULL);
    }
    else { Lock l; g_mode = mode; g_state = mode ? 1 : 0; g_tHello = Now() - 60000; }
    Stage4Log("R0ONLINE mode %d", mode);
}

extern "C" void R0OnlineFind(const char* b, int n)
{
    if (g_mtx < 0) return; Lock l; const u32 now = Now();
    if (g_state != 2 || n > 64 || now - g_tFind < 1000) return;
    g_tFind = now; ToServer('q', b, n);
}

extern "C" void R0OnlineFound(const char* b, int n)
{
    if (g_mtx < 0 || n > 290) return; Lock l; const u32 now = Now(); u8 m[300];
    for (auto& a : g_asker) if (a.id && now - a.t < 1500) { wr32(m, a.id); memcpy(m + 4, b, n); ToServer('a', m, n + 4); a.id = 0; }
}

extern "C" int R0OnlineSend(u32 ipNet, u16 sport, u16 dport, const char* b, int n)
{
    if (g_mtx < 0 || n > 1024) return -1; Lock l; const u32 now = Now(), id = bs32(ipNet) - 0xC6120000u;
    if (g_fd < 0 || !g_id) return n;
    Peer* p = Find(id, true); p->tUse = now;
    if (!p->known && now - p->tAsk > 500) { p->tAsk = now; u8 k[4]; wr32(k, id); ToServer('p', k, 4); }
    u8 m[1040]; const u8 h[4] = { (u8)(sport >> 8), (u8)sport, (u8)(dport >> 8), (u8)dport };
    if (p->direct)
    {
        memcpy(m, "R0L1d", 5); wr32(m + 5, g_id); memcpy(m + 9, h, 4); memcpy(m + 13, b, n); ++g_nTx; TxTo(p->epIp, p->epPort, m, n + 13);
    }
    else { wr32(m, id); memcpy(m + 4, h, 4); memcpy(m + 8, b, n); ++g_nRelTx; ToServer('f', m, n + 8); }
    return n;
}

extern "C" int R0OnlineRecv(u16 port, char* b, int cap, u32* ipNet, u16* sport)
{
    if (g_mtx < 0 || g_qHead == g_qTail) return -1; Lock l;
    for (u32 i = g_qTail; i != g_qHead; ++i)
    {
        Pkt& p = g_q[i % 96]; if (p.dport != port || !p.len) continue;
        const int n = p.len < cap ? p.len : cap; memcpy(b, p.d, n); *ipNet = p.ip; *sport = p.sport; p.len = 0;
        while (g_qTail != g_qHead && !g_q[g_qTail % 96].len) ++g_qTail;
        return n;
    }
    return -1;
}
