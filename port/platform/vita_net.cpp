
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>

#ifdef s_addr
#undef s_addr
#endif

extern "C" void Stage4Log(const char* fmt, ...);

static int g_lanOn = 1;
extern "C" int R0LanEnabled(void) { return g_lanOn; }
extern "C" void R0SetLan(int v) { g_lanOn = v; }

static int s_netUp = 0;
static int s_netRc = 0;
static int s_wsaErr = 0;

static void SetWsa(int e) { s_wsaErr = e ? e : 10093; }

static int MapErrno(int e)
{
    switch (e)
    {
    case 0: return 0;
    case SCE_NET_EWOULDBLOCK: return WSAEWOULDBLOCK;
    case 4: return 10004;
    case 9: return WSAEBADF;
    case 12: return WSAENOBUFS;
    case 22: return WSAEINVAL;
    case 32: return WSAECONNRESET;
    case 98: return WSAEADDRINUSE;
    case 99: return WSAEADDRNOTAVAIL;
    case 100: return WSAENETDOWN;
    case 101: return WSAENETUNREACH;
    case 103: return WSAECONNABORTED;
    case 104: return WSAECONNRESET;
    case 107: return WSAENOTCONN;
    case 111: return WSAECONNREFUSED;
    case 113: return WSAEHOSTUNREACH;
    default: return WSAENETDOWN;
    }
}

static int EnsureNet(void)
{
    if (s_netUp)
        return 1;
    if (s_netRc != 0)
        return 0;
    int mrc = sceSysmoduleLoadModule(SCE_SYSMODULE_NET);

    static char s_pool[512 * 1024] __attribute__((aligned(64)));
    SceNetInitParam p;
    memset(&p, 0, sizeof(p));
    p.memory = s_pool;
    p.size = (int)sizeof(s_pool);
    p.flags = 0;
    int rc = sceNetInit(&p);

    if (rc == 0 || (unsigned)rc == (unsigned)SCE_NET_ERROR_EBUSY)
    {
        s_netUp = 1;
        Stage4Log("R0LAN init: sysmodule=0x%08X sceNetInit=0x%08X pool=%d KB%s", (unsigned)mrc,
                  (unsigned)rc, (int)(sizeof(s_pool) / 1024),
                  (unsigned)rc == (unsigned)SCE_NET_ERROR_EBUSY ? " (already up: status stream)" : "");
        return 1;
    }
    s_netRc = rc;
    Stage4Log("R0LAN init FAILED: sysmodule=0x%08X sceNetInit=0x%08X", (unsigned)mrc, (unsigned)rc);
    return 0;
}

static int ToSce(const struct sockaddr* sa, int len, SceNetSockaddrIn* out, unsigned* outLen)
{
    if (!sa || len < (int)sizeof(struct sockaddr_in))
        return 0;
    const struct sockaddr_in* in = (const struct sockaddr_in*)sa;
    memset(out, 0, sizeof(*out));
    out->sin_len = sizeof(SceNetSockaddrIn);
    out->sin_family = (unsigned char)(in->sin_family == AF_INET ? SCE_NET_AF_INET : in->sin_family);
    out->sin_port = in->sin_port;
    *(unsigned*)&out->sin_addr = *(const unsigned*)&in->sin_addr;
    *outLen = sizeof(SceNetSockaddrIn);
    return 1;
}

static void FromSce(const SceNetSockaddrIn* in, struct sockaddr* sa, int* len)
{
    if (!sa || !len)
        return;
    if (*len < (int)sizeof(struct sockaddr_in))
    {
        *len = 0;
        return;
    }
    struct sockaddr_in* out = (struct sockaddr_in*)sa;
    memset(out, 0, sizeof(*out));
    out->sin_family = AF_INET;
    out->sin_port = in->sin_port;
    *(unsigned*)&out->sin_addr = *(const unsigned*)&in->sin_addr;
    *len = (int)sizeof(struct sockaddr_in);
}

static void Hex(char* dst, size_t cap, const unsigned char* p, int n)
{
    size_t o = 0;
    if (n > 32) n = 32;
    for (int i = 0; i < n && o + 3 < cap; ++i)
        o += (size_t)snprintf(dst + o, cap - o, "%02x", p[i]);
    dst[o] = 0;
}

static const char* IpStr(unsigned addr)
{
    static char s[16];
    sceNetInetNtop(SCE_NET_AF_INET, &addr, s, sizeof(s));
    return s;
}

static int g_tx, g_rx, g_logcap = 400;

#include <psp2/kernel/processmgr.h>
static unsigned g_nsTx, g_nsRx, g_nsTxB, g_nsRxB, g_nsTxErr, g_nsRxErr, g_nsRxMax, g_nsTxMax;
static SceUInt64 g_nsT0;
static void NetStat()
{
    SceUInt64 now = sceKernelGetProcessTimeWide();
    if (!g_nsT0) { g_nsT0 = now; return; }
    if (now - g_nsT0 < 10000000ull) return;
    Stage4Log("R0NETSTAT %.1fs tx=%u (%u B, max %u, err %u) rx=%u (%u B, max %u, err %u)",
              (double)(now - g_nsT0) / 1e6, g_nsTx, g_nsTxB, g_nsTxMax, g_nsTxErr, g_nsRx, g_nsRxB, g_nsRxMax, g_nsRxErr);
    g_nsT0 = now; g_nsTx = g_nsRx = g_nsTxB = g_nsRxB = g_nsTxErr = g_nsRxErr = g_nsRxMax = g_nsTxMax = 0;
}

static int g_bcSendFd = -1, g_bcRecvFd = -1;
static unsigned short g_bcPort;
static struct { int fd; unsigned short port; } g_bound[8];
static unsigned g_joinIP;
static struct { unsigned ip; unsigned short port; SceUInt64 t; } g_remote[4];
static unsigned g_myIP;
static int g_joinIpTest;
extern "C" void R0SetJoinIpTest(int v) { g_joinIpTest = v; }
extern "C" void R0SetJoinIP(unsigned ipNet) { g_joinIP = ipNet; Stage4Log("R0JOINIP set %s", ipNet ? IpStr(ipNet) : "(LAN only)"); }
extern "C" int R0SetJoinIPStr(const char* s)
{
    unsigned ip = 0;
    if (s && s[0] && sceNetInetPton(SCE_NET_AF_INET, s, &ip) != 1) return 0;
    R0SetJoinIP(ip);
    return 1;
}
static void JoinIpBound(int fd, unsigned short port)
{
    for (int i = 0; i < 8; ++i) if ((g_bound[i].port && g_bound[i].fd == fd) || !g_bound[i].port) { g_bound[i].fd = fd; g_bound[i].port = port; break; }
    if (g_bcPort && port == g_bcPort) g_bcRecvFd = fd;
}
static void JoinIpBroadcast(int fd, unsigned short port)
{
    g_bcSendFd = fd; g_bcPort = port; g_bcRecvFd = -1;
    for (int i = 0; i < 8; ++i) if (g_bound[i].port && g_bound[i].port == port) g_bcRecvFd = g_bound[i].fd;
}
static void JoinIpClosed(int fd)
{
    for (int i = 0; i < 8; ++i) if (g_bound[i].port && g_bound[i].fd == fd) g_bound[i].port = 0;
    if (fd == g_bcSendFd) g_bcSendFd = -1;
    if (fd == g_bcRecvFd) g_bcRecvFd = -1;
}
static void JoinIpUnicast(unsigned ip, unsigned short port, const char* buf, int len, const char* what)
{
    SceNetSockaddrIn to;
    memset(&to, 0, sizeof(to));
    to.sin_len = sizeof(to); to.sin_family = SCE_NET_AF_INET; to.sin_port = port; to.sin_addr.s_addr = ip;
    const int rc = sceNetSendto(g_bcRecvFd, buf, (unsigned)len, 0, (SceNetSockaddr*)&to, sizeof(to));
    static unsigned s_n = 0;
    if (s_n++ < 20 || rc < 0) Stage4Log("R0JOINIP %s -> %s:%u len=%d rc=%d", what, IpStr(ip), (unsigned)ntohs(port), len, rc);
}

static void JoinIpOnSend(int fd, const char* buf, int len)
{
    if (fd != g_bcSendFd || g_bcRecvFd < 0 || len < 1) return;
    if (buf[0] == 0x00 && g_joinIP) JoinIpUnicast(g_joinIP, g_bcPort, buf, len, "query");
    if (buf[0] == 0x01)
    {
        const SceUInt64 now = sceKernelGetProcessTimeWide();
        for (int i = 0; i < 4; ++i)
            if (g_remote[i].ip && now - g_remote[i].t < 15000000ull) JoinIpUnicast(g_remote[i].ip, g_remote[i].port, buf, len, "answer");
    }
}

static void JoinIpOnRecv(int fd, const char* buf, int len, const SceNetSockaddrIn* from)
{
    if (fd != g_bcRecvFd || len < 1 || buf[0] != 0x00) return;
    const unsigned ip = from->sin_addr.s_addr;
    if (!g_joinIpTest && (!g_myIP || ip == g_myIP || (ip & 0x00ffffffu) == (g_myIP & 0x00ffffffu))) return;
    const SceUInt64 now = sceKernelGetProcessTimeWide();
    int slot = 0;
    for (int i = 0; i < 4; ++i)
    {
        if (g_remote[i].ip == ip && g_remote[i].port == from->sin_port) { slot = i; break; }
        if (g_remote[i].t < g_remote[slot].t) slot = i;
    }
    if (g_remote[slot].ip != ip) Stage4Log("R0JOINIP internet query from %s:%u", IpStr(ip), (unsigned)ntohs(from->sin_port));
    g_remote[slot].ip = ip; g_remote[slot].port = from->sin_port; g_remote[slot].t = now;
}

extern "C" int R0OnlineMode(void);
extern "C" int R0OnlineIsVip(unsigned ipNet);
extern "C" void R0OnlineFind(const char* b, int n);
extern "C" void R0OnlineFound(const char* b, int n);
extern "C" int R0OnlineSend(unsigned ipNet, unsigned short sport, unsigned short dport, const char* b, int n);
extern "C" int R0OnlineRecv(unsigned short port, char* b, int cap, unsigned* ipNet, unsigned short* sport);
static unsigned short BoundPort(int fd)
{
    for (int i = 0; i < 8; ++i) if (g_bound[i].port && g_bound[i].fd == fd) return __builtin_bswap16(g_bound[i].port);
    return 0;
}

extern "C" {

int WINAPI WSAStartup(WORD, LPWSADATA d)
{
    if (d) memset(d, 0, sizeof(*d));
    if (!g_lanOn) return 0;
    if (!EnsureNet()) { SetWsa(WSAEPROTONOSUPPORT); return WSAEPROTONOSUPPORT; }
    return 0;
}
int WINAPI WSACleanup(void) { return 0; }
int WINAPI WSAGetLastError(void) { return g_lanOn ? s_wsaErr : 10093; }

SOCKET WINAPI socket(int af, int type, int proto)
{
    if (!g_lanOn) return (SOCKET)(uintptr_t)-1;
    if (!EnsureNet()) { SetWsa(WSAENETDOWN); return (SOCKET)(uintptr_t)-1; }
    int fd = sceNetSocket("r0game", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, SCE_NET_IPPROTO_UDP);
    if (fd < 0)
    {
        int e = *sceNetErrnoLoc();
        SetWsa(MapErrno(e));
        Stage4Log("R0LAN socket FAILED errno=%d (af=%d type=%d proto=%d)", e, af, type, proto);
        return (SOCKET)(uintptr_t)-1;
    }
    Stage4Log("R0LAN socket fd=%d (UDP)", fd);
    return (SOCKET)(uintptr_t)fd;
}

int WINAPI bind(SOCKET s, const struct sockaddr* sa, int len)
{
    if (!g_lanOn) return -1;
    SceNetSockaddrIn in;
    unsigned inLen = 0;
    if (!ToSce(sa, len, &in, &inLen)) { SetWsa(WSAEINVAL); return -1; }
    static int s_bindFails = 0;
    int rc = (int)s < 0 ? -1 : sceNetBind((int)s, (SceNetSockaddr*)&in, inLen);

    if (rc < 0 && ++s_bindFails >= 32)
    {
        Stage4Log("R0LAN bind fd=%d: 32 ports refused, giving up (no network?)", (int)s);
        s_bindFails = 0;
        return 0;
    }
    if (rc >= 0) s_bindFails = 0;
    if (rc < 0)
    {
        int e = *sceNetErrnoLoc();
        SetWsa(MapErrno(e));
        Stage4Log("R0LAN bind fd=%d port=%u FAILED rc=0x%08X errno=%d", (int)s,
                  (unsigned)in.sin_port, (unsigned)rc, e);
        return -1;
    }
    JoinIpBound((int)s, in.sin_port);
    Stage4Log("R0LAN bind fd=%d port=%u ok (local ip=%s)", (int)s, (unsigned)in.sin_port,
              IpStr(in.sin_addr.s_addr));
    return 0;
}

int WINAPI connect(SOCKET s, const struct sockaddr* sa, int len)
{
    if (!g_lanOn) return -1;
    SceNetSockaddrIn in;
    unsigned inLen = 0;
    if (!ToSce(sa, len, &in, &inLen)) { SetWsa(WSAEINVAL); return -1; }
    int rc = sceNetConnect((int)s, (SceNetSockaddr*)&in, inLen);
    if (rc < 0)
    {
        int e = *sceNetErrnoLoc();
        SetWsa(MapErrno(e));
        Stage4Log("R0LAN connect fd=%d -> %s:%u FAILED rc=0x%08X errno=%d", (int)s,
                  IpStr(in.sin_addr.s_addr), (unsigned)in.sin_port, (unsigned)rc, e);
        return -1;
    }
    if (in.sin_addr.s_addr == 0xffffffffu) JoinIpBroadcast((int)s, in.sin_port);
    Stage4Log("R0LAN connect fd=%d -> %s:%u ok", (int)s, IpStr(in.sin_addr.s_addr),
              (unsigned)in.sin_port);
    return 0;
}

int WINAPI closesocket(SOCKET s)
{
    if (!g_lanOn) return 0;
    if ((int)s >= 0) sceNetSocketClose((int)s);
    JoinIpClosed((int)s);
    Stage4Log("R0LAN close fd=%d (tx=%d rx=%d packets)", (int)s, g_tx, g_rx);
    return 0;
}

int WINAPI send(SOCKET s, const char* buf, int len, int flags)
{
    if (!g_lanOn) return -1;
    if (R0OnlineMode() && (int)s == g_bcSendFd && len > 0)
    {
        if (R0OnlineMode() == 1) { if (buf[0] == 0x00) R0OnlineFind(buf, len); return len; }
        if (buf[0] == 0x01) R0OnlineFound(buf, len);
    }

    if (g_joinIpTest && (int)s == g_bcSendFd) { JoinIpOnSend((int)s, buf, len); return len; }
    int rc = sceNetSend((int)s, buf, (unsigned)len, flags);
    NetStat();
    if (rc < 0)
    {
        int e = *sceNetErrnoLoc();
        SetWsa(MapErrno(e));
        ++g_nsTxErr;
        return -1;
    }
    ++g_nsTx; g_nsTxB += rc; if ((unsigned)rc > g_nsTxMax) g_nsTxMax = rc;
    JoinIpOnSend((int)s, buf, len);
    ++g_tx;
    if (g_tx <= 8 || g_tx % 25 == 0)
    {
        char hx[80];
        Hex(hx, sizeof(hx), (const unsigned char*)buf, len);
        Stage4Log("R0LAN TX fd=%d len=%d [%s]", (int)s, len, hx);
    }
    return rc;
}

int WINAPI sendto(SOCKET s, const char* buf, int len, int flags, const struct sockaddr* to, int tolen)
{
    if (!g_lanOn) return -1;
    SceNetSockaddrIn in;
    unsigned inLen = 0;
    if (!ToSce(to, tolen, &in, &inLen)) { SetWsa(WSAEINVAL); return -1; }
    if (R0OnlineIsVip(in.sin_addr.s_addr)) return R0OnlineSend(in.sin_addr.s_addr, BoundPort((int)s), __builtin_bswap16(in.sin_port), buf, len);
    int rc = sceNetSendto((int)s, buf, (unsigned)len, flags, (SceNetSockaddr*)&in, inLen);
    NetStat();
    if (rc >= 0) { ++g_nsTx; g_nsTxB += rc; if ((unsigned)rc > g_nsTxMax) g_nsTxMax = rc; }
    if (rc < 0)
    {
        int e = *sceNetErrnoLoc();
        SetWsa(MapErrno(e));
        ++g_nsTxErr;
        Stage4Log("R0LAN sendto fd=%d -> %s:%u len=%d FAILED errno=%d", (int)s,
                  IpStr(in.sin_addr.s_addr), (unsigned)in.sin_port, len, e);
        return -1;
    }
    ++g_tx;
    if (g_tx <= 12 || g_tx % 25 == 0)
    {
        char hx[80];
        Hex(hx, sizeof(hx), (const unsigned char*)buf, len);
        Stage4Log("R0LAN TX fd=%d -> %s:%u len=%d [%s]", (int)s, IpStr(in.sin_addr.s_addr),
                  (unsigned)in.sin_port, len, hx);
    }
    return rc;
}

int WINAPI recvfrom(SOCKET s, char* buf, int len, int flags, struct sockaddr* from, int* fromlen)
{
    if (!g_lanOn) return -1;
    SceNetSockaddrIn in;
    unsigned inLen = sizeof(in);
    memset(&in, 0, sizeof(in));
    if (R0OnlineMode())
    {
        unsigned ip; unsigned short sport;
        const int n = R0OnlineRecv(BoundPort((int)s), buf, len, &ip, &sport);
        if (n >= 0)
        {
            in.sin_len = sizeof(in); in.sin_family = SCE_NET_AF_INET; in.sin_port = __builtin_bswap16(sport); in.sin_addr.s_addr = ip;
            FromSce(&in, from, fromlen); ++g_nsRx; g_nsRxB += n; return n;
        }
        if (R0OnlineMode() == 1 && (int)s == g_bcRecvFd) { SetWsa(WSAEWOULDBLOCK); return -1; }
    }
    int rc = sceNetRecvfrom((int)s, buf, (unsigned)len, flags, (SceNetSockaddr*)&in, &inLen);
    NetStat();
    if (rc < 0)
    {
        int e = *sceNetErrnoLoc();
        SetWsa(MapErrno(e));
        if (e != SCE_NET_EAGAIN && e != SCE_NET_EWOULDBLOCK) ++g_nsRxErr;
        return -1;
    }
    ++g_nsRx; g_nsRxB += rc; if ((unsigned)rc > g_nsRxMax) g_nsRxMax = rc;
    static int s_trunc = 0;
    if (rc >= len && s_trunc++ < 10) Stage4Log("R0LAN RX fd=%d packet filled the %d-byte buffer (truncated?)", (int)s, len);
    JoinIpOnRecv((int)s, buf, rc, &in);
    FromSce(&in, from, fromlen);
    ++g_rx;
    if (g_rx <= 12 || g_rx % 25 == 0)
    {
        char hx[80];
        Hex(hx, sizeof(hx), (const unsigned char*)buf, rc);
        Stage4Log("R0LAN RX fd=%d <- %s:%u len=%d [%s]", (int)s, IpStr(in.sin_addr.s_addr),
                  (unsigned)in.sin_port, rc, hx);
    }
    return rc;
}

int WINAPI setsockopt(SOCKET s, int level, int opt, const char* val, int len)
{
    if (!g_lanOn) return -1;
    int sceLevel = SCE_NET_SOL_SOCKET, sceOpt = 0;
    if (level == SOL_SOCKET)
    {
        switch (opt)
        {
        case SO_BROADCAST: sceOpt = SCE_NET_SO_BROADCAST; break;
        case SO_REUSEADDR: sceOpt = SCE_NET_SO_REUSEADDR; break;
        case SO_RCVBUF: sceOpt = SCE_NET_SO_RCVBUF; break;
        case SO_SNDBUF: sceOpt = SCE_NET_SO_SNDBUF; break;
        default:
            Stage4Log("R0LAN setsockopt fd=%d level=%d opt=0x%X: not mapped, reported ok", (int)s,
                      level, opt);
            return 0;
        }
    }
    else
    {
        Stage4Log("R0LAN setsockopt fd=%d level=%d opt=0x%X: only SOL_SOCKET is mapped", (int)s,
                  level, opt);
        return 0;
    }
    int rc = sceNetSetsockopt((int)s, sceLevel, sceOpt, val, (unsigned)len);
    if (rc < 0)
    {
        int e = *sceNetErrnoLoc();
        SetWsa(MapErrno(e));
        Stage4Log("R0LAN setsockopt fd=%d opt=0x%X value=%d FAILED errno=%d", (int)s, opt, val ? *(const int*)val : 0, e);
        return -1;
    }
    Stage4Log("R0LAN setsockopt fd=%d opt=0x%X (sce 0x%X) value=%d ok", (int)s, opt, sceOpt,
              val && len >= (int)sizeof(int) ? *(const int*)val : 0);
    return 0;
}

int WINAPI ioctlsocket(SOCKET s, long cmd, u_long* argp)
{
    if (!g_lanOn) return -1;
    if (cmd != FIONBIO)
    {
        Stage4Log("R0LAN ioctlsocket fd=%d cmd=0x%lX: only FIONBIO is mapped", (int)s, (unsigned long)cmd);
        return 0;
    }
    int nb = (argp && *argp) ? 1 : 0;
    int rc = sceNetSetsockopt((int)s, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &nb, sizeof(nb));
    if (rc < 0)
    {
        int e = *sceNetErrnoLoc();
        SetWsa(MapErrno(e));
        Stage4Log("R0LAN nonblocking fd=%d FAILED errno=%d", (int)s, e);
        return -1;
    }
    Stage4Log("R0LAN nonblocking fd=%d = %d ok", (int)s, nb);
    return 0;
}

static unsigned LocalIP(void)
{
    static unsigned s_ip = 0;
    static int s_ctl = 0;
    if (!s_ctl)
    {
        const int rc = sceNetCtlInit();
        s_ctl = (rc >= 0 || (unsigned)rc == 0x80412102u) ? 1 : 0;
        if (!s_ctl) Stage4Log("R0LAN netctl init 0x%08X", (unsigned)rc);
    }
    SceNetCtlInfo info;
    memset(&info, 0, sizeof(info));
    const int rc = sceNetCtlInetGetInfo(SCE_NETCTL_INFO_GET_IP_ADDRESS, &info);
    unsigned ip = 0;
    if (rc >= 0) sceNetInetPton(SCE_NET_AF_INET, info.ip_address, &ip);
    if (ip != s_ip || !ip) Stage4Log("R0LAN local ip: netctl=0x%08X -> %s", (unsigned)rc, IpStr(ip));
    s_ip = ip;
    g_myIP = ip;
    return ip;
}

unsigned R0LanAddr(void) { return g_lanOn ? (EnsureNet(), LocalIP()) : 0; }

struct hostent* WINAPI gethostbyname(const char* name)
{
    if (!g_lanOn) return 0;
    static struct hostent he;
    static struct in_addr addr;
    static char* list[2];
    char dot[16];
    if (!name || !name[0]) return 0;
    if (!strcmp(name, "localhost")) strcpy(dot, "127.0.0.1");
    else if (!strcmp(name, "vita")) return gethostbyname(IpStr(LocalIP()));
    else strncpy(dot, name, sizeof(dot) - 1), dot[sizeof(dot) - 1] = 0;
    if (sceNetInetPton(SCE_NET_AF_INET, dot, &addr) != 1)
    {
        Stage4Log("R0LAN gethostbyname \"%s\": not a dotted quad (no resolver on this build)", name);
        return 0;
    }
    list[0] = (char*)&addr; list[1] = 0;
    memset(&he, 0, sizeof(he));
    he.h_name = (char*)name;
    he.h_addrtype = AF_INET;
    he.h_length = 4;
    he.h_addr_list = list;
    Stage4Log("R0LAN gethostbyname \"%s\" -> %s", name, dot);
    return &he;
}

int WINAPI gethostname(char* n, size_t l)
{
    if (!g_lanOn) { if (n && l) n[0] = 0; return -1; }
    if (n && l) { strncpy(n, "vita", l - 1); n[l - 1] = 0; }
    return 0;
}

u_short WINAPI htons(u_short v) { return (u_short)((v >> 8) | (v << 8)); }
u_long WINAPI ntohl(u_long v) { return ((v & 0xff) << 24) | ((v & 0xff00) << 8) | ((v >> 8) & 0xff00) | ((v >> 24) & 0xff); }
u_short WINAPI ntohs(u_short v) { return (u_short)((v >> 8) | (v << 8)); }

char* WINAPI inet_ntoa(struct in_addr a)
{
    static char s[16] = "0.0.0.0";
    if (!g_lanOn) return s;
    unsigned addr = *(const unsigned*)&a;
    sceNetInetNtop(SCE_NET_AF_INET, &addr, s, sizeof(s));
    return s;
}

}
