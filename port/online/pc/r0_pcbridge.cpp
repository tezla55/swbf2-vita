
#define _WIN32_WINNT 0x0501
#define FD_SETSIZE 256
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef R0_ONLINE_SERVER
#define R0_ONLINE_SERVER ""
#endif
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;

static SOCKET g_srv, g_bcRx, g_bcTx; static u32 g_srvIp; static u16 g_srvPort, g_bcTxPort;
static u8 g_cookie[8], g_tok[8]; static u32 g_id, g_own[16]; static int g_nOwn, g_state;
static DWORD g_tCookie, g_tHello, g_tHeard, g_tFind, g_tPoll, g_tHosting; static u16 g_hostPort; static char g_hostName[65];
static bool g_noDirect, g_verbose; static unsigned g_nDirect, g_nRelay, g_nIn;

struct Peer { u32 id; bool known, direct; u8 key[8]; u32 ip[2]; u16 port[2]; u32 epIp; u16 epPort; int nPunch; DWORD tPunch, tHeard, tUse, tAsk; };
static Peer g_peer[64];

struct Link { SOCKET s; u32 id; u16 far_; bool host; u16 here; u32 locIp; u16 locPort; DWORD t; char name[65]; };
static Link g_link[96];
struct Ask { u32 id; u8 ch[4]; DWORD t; }; static Ask g_ask[64]; static int g_askN; static u8 g_pollCh[4];

static u32 rd32(const u8* p) { return (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static void wr32(u8* p, u32 v) { p[0] = (u8)(v >> 24); p[1] = (u8)(v >> 16); p[2] = (u8)(v >> 8); p[3] = (u8)v; }
static void Say(const char* f, ...)
{
    SYSTEMTIME t; GetLocalTime(&t); printf("%02d:%02d:%02d  ", t.wHour, t.wMinute, t.wSecond);
    va_list a; va_start(a, f); vprintf(f, a); va_end(a); printf("\n"); fflush(stdout);
}
static void Tx(SOCKET s, u32 ip, u16 port, const void* b, int n)
{
    sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_addr.s_addr = ip; a.sin_port = port;
    sendto(s, (const char*)b, n, 0, (sockaddr*)&a, sizeof a);
}
static void ToServer(char t, const void* b, int n)
{
    u8 m[1400]; if (n > 1380) return; memcpy(m, "R0L1", 4); m[4] = t; memcpy(m + 5, g_cookie, 8); if (n) memcpy(m + 13, b, n);
    Tx(g_srv, g_srvIp, g_srvPort, m, n + 13);
}
static bool Own(u32 ip) { if ((ip & 0xff) == 127) return true; for (int i = 0; i < g_nOwn; ++i) if (g_own[i] == ip) return true; return false; }
static void OwnRefresh(void)
{
    char h[256]; g_nOwn = 0; if (gethostname(h, sizeof h)) return; hostent* e = gethostbyname(h);
    for (int i = 0; e && e->h_addr_list[i] && g_nOwn < 16; ++i) memcpy(&g_own[g_nOwn++], e->h_addr_list[i], 4);
}
static Peer* Find(u32 id, bool make)
{
    Peer* o = &g_peer[0]; const DWORD now = GetTickCount();
    for (Peer& p : g_peer) { if (p.id == id) return &p; if (now - p.tUse > now - o->tUse) o = &p; }
    if (!make) return 0; memset(o, 0, sizeof *o); o->id = id; o->tUse = now; return o;
}
static void Punch(Peer& p, char t, u32 ip, u16 port)
{
    u8 m[17]; memcpy(m, "R0L1", 4); m[4] = t; wr32(m + 5, g_id); memcpy(m + 9, p.key, 8); if (ip && port) Tx(g_srv, ip, port, m, 17);
}
static void Tunnel(u32 id, u16 sport, u16 dport, const u8* b, int n)
{
    if (!g_id || n > 1024) return; const DWORD now = GetTickCount(); Peer* p = Find(id, true); p->tUse = now;
    if (!p->known && now - p->tAsk > 500) { p->tAsk = now; u8 k[4]; wr32(k, id); ToServer('p', k, 4); }
    u8 m[1060]; const u8 h[4] = { (u8)(sport >> 8), (u8)sport, (u8)(dport >> 8), (u8)dport };
    if (p->direct) { memcpy(m, "R0L1d", 5); wr32(m + 5, g_id); memcpy(m + 9, h, 4); memcpy(m + 13, b, n); Tx(g_srv, p->epIp, p->epPort, m, n + 13); ++g_nDirect; }
    else { wr32(m, id); memcpy(m + 4, h, 4); memcpy(m + 8, b, n); ToServer('f', m, n + 8); ++g_nRelay; }
}
static SOCKET Udp(u32 ip, u16 port, bool reuse, u16* got)
{
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP); BOOL on = TRUE; u_long nb = 1; int sz = 0x20000;
    if (reuse) setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (char*)&on, sizeof on);
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, (char*)&on, sizeof on); setsockopt(s, SOL_SOCKET, SO_RCVBUF, (char*)&sz, sizeof sz);
    sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_addr.s_addr = ip; a.sin_port = port;
    if (bind(s, (sockaddr*)&a, sizeof a)) { closesocket(s); return INVALID_SOCKET; }
    ioctlsocket(s, FIONBIO, &nb); int l = sizeof a; getsockname(s, (sockaddr*)&a, &l); if (got) *got = a.sin_port; return s;
}
static Link* GetLink(u32 id, u16 farPort, bool host, const char* name)
{
    Link* o = 0; const DWORD now = GetTickCount();
    for (Link& k : g_link) { if (k.s && k.id == id && k.far_ == farPort && k.host == host) { k.t = now; return &k; } if (!k.s) { if (!o || o->s) o = &k; } else if (!o) o = &k; else if (o->s && now - k.t > now - o->t) o = &k; }
    if (o->s) { if (now - o->t < 60000) return 0; closesocket(o->s); }
    memset(o, 0, sizeof *o); SOCKET s = Udp(INADDR_ANY, 0, false, &o->here); if (s == INVALID_SOCKET) return 0;
    o->s = s; o->id = id; o->far_ = farPort; o->host = host; o->t = now; lstrcpynA(o->name, name ? name : "", sizeof o->name);
    return o;
}

static u32 Bits(const u8* b, int n, int& pos, int c) { u32 v = 0; for (int i = 0; i < c; ++i, ++pos) if (pos < n * 8 && (b[pos >> 3] >> (pos & 7) & 1)) v |= 1u << i; return v; }
static void PutBits(u8* b, int pos, int c, u32 v) { for (int i = 0; i < c; ++i, ++pos) { b[pos >> 3] &= (u8)~(1 << (pos & 7)); if (v >> i & 1) b[pos >> 3] |= (u8)(1 << (pos & 7)); } }

static int Found(const u8* b, int n, char* name, u32* port)
{
    if (n < 20 || b[0] != 1) return 0;
    int p = 40; Bits(b, n, p, 32 - 0); p = 40 + 32; if (Bits(b, n, p, 12) != 1) return 0; Bits(b, n, p, 2);
    for (int k = 0; k < 2; ++k)
    {
        const int l = (int)Bits(b, n, p, 8); if (l > 63) return 0;
        for (int i = 0; i < l; ++i) { const u32 c = Bits(b, n, p, 8); if (!k) name[i] = c >= 32 && c < 127 ? (char)c : '?'; }
        if (!k) name[l] = 0;
    }
    p += 64; const int at = p; *port = Bits(b, n, p, 16); return p <= n * 8 && *port ? at : 0;
}
static void Broadcast(const u8* b, int n) { Tx(g_bcTx, INADDR_BROADCAST, htons(3656), b, n); }
static void Hello(void)
{
    u8 b[19]; sockaddr_in a; int l = sizeof a; getsockname(g_srv, (sockaddr*)&a, &l);
    b[0] = g_hostPort != 0; u32 ip = g_nOwn ? g_own[0] : 0; memcpy(b + 1, &ip, 4); memcpy(b + 5, &a.sin_port, 2); wr32(b + 7, g_id); memcpy(b + 11, g_tok, 8); ToServer('r', b, 19);
}
static void In(u32 id, u16 sport, u16 dport, const u8* b, int n)
{
    ++g_nIn;
    for (Link& k : g_link) if (k.s && !k.host && k.id == id && k.far_ == sport)
    { if (k.locPort && k.locPort == dport) { k.t = GetTickCount(); Tx(k.s, k.locIp, htons(k.locPort), b, n); } return; }
    if (!g_hostPort || dport != g_hostPort || !g_nOwn) return;
    const bool isNew = [&] { for (Link& k : g_link) if (k.s && k.host && k.id == id && k.far_ == sport) return false; return true; }();
    Link* k = GetLink(id, sport, true, 0); if (!k) return;
    if (isNew) Say("A player is joining your game over the internet.");
    k->locPort = dport; Tx(k->s, g_own[0], htons(dport), b, n);
}
static void FromNet(const u8* m, int n, u32 ip, u16 port, DWORD now)
{
    if (n < 5 || memcmp(m, "R0L1", 4)) return; const u8* b = m + 5; n -= 5;
    if (ip == g_srvIp && port == g_srvPort)
    {
        g_tHeard = now;
        switch (m[4])
        {
        case 'C': if (n >= 8) { memcpy(g_cookie, b, 8); g_tCookie = now; Hello(); } return;
        case 'R': if (n >= 10) { g_id = rd32(b); if (g_state != 2) Say("Connected to the online list."); g_state = 2; } return;
        case 'Q': if (n >= 9 && g_hostPort && n - 4 <= 64)
        {
            Ask& a = g_ask[g_askN++ & 63]; a.id = rd32(b); memcpy(a.ch, b + 9, 4); a.t = now; Broadcast(b + 4, n - 4);
        } return;
        case 'A': if (n >= 24 && n - 4 <= 290)
        {
            u8 f[300]; char name[65] = ""; u32 fp = 0; memcpy(f, b + 4, n - 4); const int at = Found(f, n - 4, name, &fp); if (!at) return;
            const u32 id = rd32(b); bool isNew = true; for (Link& k : g_link) if (k.s && !k.host && k.id == id && k.far_ == fp) isNew = false;
            Link* k = GetLink(id, (u16)fp, false, name); if (!k) return;
            if (isNew) Say("Online game \"%s\" is in the game's LAN list now.", name);
            PutBits(f, at, 16, ntohs(k->here)); Broadcast(f, n - 4);
        } return;
        case 'P': if (n >= 24)
        {
            Peer* p = Find(rd32(b), true); p->known = true; memcpy(p->key, b + 4, 8);
            memcpy(&p->ip[0], b + 12, 4); memcpy(&p->port[0], b + 16, 2); memcpy(&p->ip[1], b + 18, 4); memcpy(&p->port[1], b + 22, 2);
            p->nPunch = 0; p->tPunch = 0; p->tUse = now;
        } return;
        case 'U': if (n >= 4) if (Peer* p = Find(rd32(b), false)) p->known = p->direct; return;
        case 'F': if (n > 8) { Peer* p = Find(rd32(b), false); if (!p || !p->known) return; p->tUse = now; In(p->id, (u16)(b[4] << 8 | b[5]), (u16)(b[6] << 8 | b[7]), b + 8, n - 8); } return;
        }
        return;
    }
    if (n < 4 || g_noDirect) return; Peer* p = Find(rd32(b), false); if (!p || !p->known) return;
    if ((m[4] == 'h' || m[4] == 'H') && n >= 12 && !memcmp(b + 4, p->key, 8))
    {
        p->tHeard = now; if (m[4] == 'h') { Punch(*p, 'H', ip, port); return; }
        if (!p->direct) Say("Direct connection to player %u.", p->id);
        p->epIp = ip; p->epPort = port; p->direct = true;
    }
    else if (m[4] == 'd' && n > 8 && p->epIp == ip && p->epPort == port)
    { p->tUse = p->tHeard = now; In(p->id, (u16)(b[4] << 8 | b[5]), (u16)(b[6] << 8 | b[7]), b + 8, n - 8); }
}
static void FromLan(const u8* m, int n, u32 ip, u16 port, DWORD now)
{
    if (n < 9 || !Own(ip) || port == g_bcTxPort) return;
    if (m[0] == 0 && n <= 64) { if (g_state == 2 && now - g_tFind > 1000) { g_tFind = now; ToServer('q', m, n); } return; }
    char name[65]; u32 fp = 0; if (!Found(m, n, name, &fp)) return;
    for (Link& k : g_link) if (k.s && ntohs(k.here) == fp) return;
    if (g_hostPort && g_hostPort != fp && now - g_tHosting < 10000) return;
    if (!g_hostPort || g_hostPort != fp || strcmp(name, g_hostName))
    { g_hostPort = (u16)fp; lstrcpynA(g_hostName, name, sizeof g_hostName); Say("Your LAN game \"%s\" is on the online list now.", name); Hello(); }
    g_tHosting = now;
    if (n > 290) return;
    for (Ask& a : g_ask) if (a.id && now - a.t < 2000 && !memcmp(a.ch, m + 5, 4)) { u8 b[300]; wr32(b, a.id); memcpy(b + 4, m, n); ToServer('a', b, n + 4); a.id = 0; }
}
int main(int argc, char** argv)
{
    char srv[256] = R0_ONLINE_SERVER; WSADATA w; WSAStartup(0x0202, &w); SetConsoleTitleA("Battlefront II online bridge");
    char f[MAX_PATH]; GetModuleFileNameA(0, f, sizeof f); if (char* c = strrchr(f, '\\')) c[1] = 0; lstrcatA(f, "server.txt");
    if (FILE* h = fopen(f, "r")) { if (!fgets(srv, sizeof srv, h)) srv[0] = 0; fclose(h); }
    for (int i = 1; i < argc; ++i) if (!strcmp(argv[i], "/relay")) g_noDirect = true; else if (!strcmp(argv[i], "/log")) g_verbose = true; else lstrcpynA(srv, argv[i], sizeof srv);
    srv[strcspn(srv, " \r\n")] = 0; int port = 3655; if (char* c = strchr(srv, ':')) { *c = 0; port = atoi(c + 1); }
    printf("Battlefront II online bridge\n\n  To join: open Multiplayer in the game, set the network to LAN, and look at the server list.\n"
           "  To host: create a game with the network set to LAN. It is put on the online list.\n  Keep this window open while you play.\n\n");
    if (!srv[0]) { Say("No online server is set. Put its address in server.txt next to this program."); system("pause"); return 1; }
    g_srvPort = htons((u16)port); OwnRefresh(); g_srv = Udp(INADDR_ANY, 0, false, 0); g_bcTx = Udp(INADDR_ANY, 0, false, &g_bcTxPort); g_bcRx = Udp(INADDR_ANY, htons(3656), true, 0);
    if (g_bcRx == INVALID_SOCKET || g_srv == INVALID_SOCKET || g_bcTx == INVALID_SOCKET) { Say("Another program holds the game's network port (error %d).", WSAGetLastError()); system("pause"); return 1; }
    LARGE_INTEGER q; QueryPerformanceCounter(&q); srand((unsigned)q.QuadPart ^ GetCurrentProcessId());
    for (int i = 0; i < 8; ++i) { g_tok[i] = (u8)(rand() >> 4); g_pollCh[i & 3] = (u8)(rand() >> 5); }
    DWORD tRes = 0, tOwn = GetTickCount(), tStat = tOwn; g_tHeard = tOwn; bool first = true;
    for (;;)
    {
        DWORD now = GetTickCount();
        if (!g_srvIp && (first || now - tRes > 5000))
        {
            first = false; tRes = now; g_srvIp = inet_addr(srv); if (g_srvIp == INADDR_NONE) { hostent* e = gethostbyname(srv); g_srvIp = 0; if (e) memcpy(&g_srvIp, e->h_addr_list[0], 4); }
            if (!g_srvIp) Say("The online server was not found, trying again."); else { g_tHeard = now; g_tHello = now - 60000; g_tCookie = 0; }
        }
        if (g_srvIp && now - g_tHello > (g_state == 2 ? 10000u : 1000u))
        {
            g_tHello = now;
            if (!g_tCookie || now - g_tCookie > 300000 || now - g_tHeard > 25000) { u8 z[24] = { 0 }; ToServer('c', z, 24); } else Hello();
            if (now - g_tHeard > 35000) { if (g_state == 2) Say("The online server does not answer, trying again."); g_state = 1; g_srvIp = 0; }
        }
        if (now - tOwn > 15000) { tOwn = now; OwnRefresh(); }
        if (now - g_tPoll > 3000)
        {
            g_tPoll = now; u8 m[13] = { 0, 0xff, 0xff, 0, 0 }; memcpy(m + 5, g_pollCh, 4); int bit = 72; memset(m + 9, 0, 4); PutBits(m, bit, 12, 1); PutBits(m, bit + 12, 2, 1); Broadcast(m, 13);
            if (g_hostPort && now - g_tHosting > 90000) { Say("Your game is off the online list."); g_hostPort = 0; Hello(); }
        }
        for (Peer& p : g_peer) if (p.known && !g_noDirect && now - p.tUse < 60000)
        {
            if (p.direct && now - p.tHeard > 8000) { p.direct = false; p.nPunch = 0; Say("Direct connection to player %u lost, going through the server.", p.id); }
            const DWORD gap = p.direct ? 2000 : p.nPunch < 15 ? 200 : 5000; if (now - p.tPunch < gap) continue;
            p.tPunch = now; if (!p.direct) ++p.nPunch;
            if (p.direct) Punch(p, 'h', p.epIp, p.epPort); else for (int i = 0; i < 2; ++i) Punch(p, 'h', p.ip[i], p.port[i]);
        }
        if (g_verbose && now - tStat > 10000) { tStat = now; Say("state %d id %u out direct %u relay %u in %u", g_state, g_id, g_nDirect, g_nRelay, g_nIn); }
        fd_set r; FD_ZERO(&r); FD_SET(g_srv, &r); FD_SET(g_bcRx, &r); for (Link& k : g_link) if (k.s) FD_SET(k.s, &r);
        timeval tv = { 0, 50000 }; if (select(0, &r, 0, 0, &tv) <= 0) continue;
        u8 m[2048]; sockaddr_in a; int l, n; now = GetTickCount();
        for (int g = 0; g < 64 && (l = sizeof a, n = recvfrom(g_srv, (char*)m, sizeof m, 0, (sockaddr*)&a, &l)) >= 0; ++g) FromNet(m, n, a.sin_addr.s_addr, a.sin_port, now);
        for (int g = 0; g < 64 && (l = sizeof a, n = recvfrom(g_bcRx, (char*)m, sizeof m, 0, (sockaddr*)&a, &l)) >= 0; ++g) FromLan(m, n, a.sin_addr.s_addr, a.sin_port, now);
        for (Link& k : g_link) if (k.s && FD_ISSET(k.s, &r))
            for (int g = 0; g < 64 && (l = sizeof a, n = recvfrom(k.s, (char*)m, sizeof m, 0, (sockaddr*)&a, &l)) >= 0; ++g)
            {
                if (!Own(a.sin_addr.s_addr)) continue; k.t = now;
                if (k.host) { if (ntohs(a.sin_port) == k.locPort) Tunnel(k.id, k.locPort, k.far_, m, n); }
                else { k.locIp = a.sin_addr.s_addr; k.locPort = ntohs(a.sin_port); Tunnel(k.id, k.locPort, k.far_, m, n); }
            }
    }
}
