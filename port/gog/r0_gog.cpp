
#include "r0_gog.h"
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <deque>
#include "RakPeerInterface.h"
#include "RakNetStatistics.h"
#include "RakPeer.h"
#include "MessageIdentifiers.h"
#include "BitStream.h"
#include "GetTime.h"
#include "UDPProxyClient.h"
using namespace RakNet;
typedef std::string S; typedef unsigned char u8;
void (*GogSaveToken)(const char*); void (*GogLog)(const char*);
static void Log(const char* f, ...) { if (!GogLog) return; char b[400]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); GogLog(b); }
#ifdef R0_GOG_TEST
bool GogTest = true;
#else
bool GogTest = false;
#endif
#define kAuth (GogTest ? "auth.gog.zzz" : "auth.gog.com")
#define kMp (GogTest ? "multiplayer.gog.zzz" : "multiplayer.gog.com")

struct J { char t; S s; std::vector<S> k; std::vector<J> v; J() : t(0) {}
    const J& operator[](const char* n) const { static const J none; for (size_t i = 0; i < k.size(); ++i) if (k[i] == n) return v[i]; return none; }
    GogId id() const { return strtoull(s.c_str(), 0, 10); } };
static void Ws(const char*& p, const char* e) { while (p < e && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p; }
static bool Str(const char*& p, const char* e, S& o)
{
    if (p >= e || *p != '"') return false;
    for (++p; p < e && *p != '"'; ++p)
    {
        if (*p != '\\') { o += *p; continue; }
        if (++p >= e) return false;
        switch (*p) { case 'n': o += '\n'; break; case 't': o += '\t'; break; case 'r': o += '\r'; break; case 'b': case 'f': break;
        case 'u': { if (e - p < 5) return false; unsigned c = strtoul(S(p + 1, 4).c_str(), 0, 16); p += 4;
            if (c < 0x80) o += (char)c; else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); } else { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); } } break;
        default: o += *p; }
    }
    if (p >= e) return false; ++p; return true;
}
static bool Val(const char*& p, const char* e, J& o, int depth)
{
    Ws(p, e); if (p >= e || depth > 12) return false;
    if (*p == '"') { o.t = 's'; return Str(p, e, o.s); }
    if (*p == '{' || *p == '[')
    {
        const bool obj = *p == '{'; const char end = obj ? '}' : ']'; o.t = obj ? 'o' : 'a'; ++p; Ws(p, e);
        if (p < e && *p == end) { ++p; return true; }
        for (;;)
        {
            if (obj) { S k; Ws(p, e); if (!Str(p, e, k)) return false; Ws(p, e); if (p >= e || *p != ':') return false; ++p; o.k.push_back(k); }
            o.v.push_back(J()); if (!Val(p, e, o.v.back(), depth + 1)) return false;
            Ws(p, e); if (p >= e) return false;
            if (*p == ',') { ++p; continue; }
            if (*p != end) return false; ++p; return true;
        }
    }
    o.t = 'n'; while (p < e && !strchr(",}] \t\r\n", *p)) o.s += *p++;
    return !o.s.empty();
}
static bool Parse(const S& s, J& o) { const char* p = s.data(); return Val(p, p + s.size(), o, 0); }

static void Var(S& o, unsigned long long v) { while (v > 127) { o += (char)(v & 127 | 128); v >>= 7; } o += (char)v; }
static void PutI(S& o, int f, unsigned v) { Var(o, f << 3); Var(o, v); }
static void PutQ(S& o, int f, GogId v) { Var(o, f << 3 | 1); for (int i = 0; i < 8; ++i) o += (char)(v >> i * 8); }
static void PutB(S& o, int f, const void* p, int n) { Var(o, f << 3 | 2); Var(o, n); o.append((const char*)p, n); }
struct PF { int f; GogId v; const u8* p; int n; };
static bool RdVar(const u8*& p, const u8* e, GogId& v) { v = 0; for (int s = 0; p < e && s < 64; s += 7) { const u8 c = *p++; v |= (GogId)(c & 127) << s; if (c < 128) return true; } return false; }
static bool Next(const u8*& p, const u8* e, PF& o)
{
    GogId t; o.p = 0; o.n = 0; o.v = 0; if (p >= e || !RdVar(p, e, t)) return false; o.f = (int)(t >> 3);
    switch (t & 7) { case 0: return RdVar(p, e, o.v);
    case 1: if (e - p < 8) return false; for (int i = 0; i < 8; ++i) o.v |= (GogId)p[i] << i * 8; p += 8; return true;
    case 2: { GogId n; if (!RdVar(p, e, n) || n > (GogId)(e - p)) return false; o.p = p; o.n = (int)n; p += n; return true; }
    case 5: if (e - p < 4) return false; for (int i = 0; i < 4; ++i) o.v |= (GogId)p[i] << i * 8; p += 4; return true; }
    return false;
}

static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
#ifdef __vita__
extern "C" int R0SysNewSet(int);
#else
static int R0SysNewSet(int) { return 0; }
#endif
struct Lock { int old; Lock() { pthread_mutex_lock(&g_mx); old = R0SysNewSet(1); } ~Lock() { R0SysNewSet(old); pthread_mutex_unlock(&g_mx); } };
static S g_cid, g_secret, g_access, g_session, g_refresh, g_ticket; static TimeMS g_until; static GogId g_self; static bool g_threadUp;
static bool g_doSign, g_doList, g_doLeave, g_mustSign; static GogId g_doJoin;
static const int g_sys1 = R0SysNewSet(1);
static std::vector<GogLobby> g_lob; static GogLobby g_cur; static std::deque<GogEvent> g_ev;
struct Msg { int ch; GogId from; S d; }; static std::deque<Msg> g_in;
static const int g_sys0 = R0SysNewSet(0);
struct Peer { GogId mid, uid; SystemAddress a; bool up; }; static std::vector<Peer> g_peer;
static RakPeerInterface* g_rak; static UDPProxyClient* g_px; static SystemAddress g_srv; static int g_stage; static GogId g_lobby, g_mid, g_ownerMid; static TimeMS g_tStage; static int g_relayTry; static TimeMS g_tRelay;
static const GogId M56 = ((GogId)1 << 56) - 1;
static GogId Lob(GogId v) { return v & M56 | (GogId)1 << 56; } static GogId Usr(GogId v) { return v & M56 | (GogId)2 << 56; }
static S Num(GogId v) { char b[24]; int i = 23; b[i] = 0; v &= M56; do b[--i] = (char)('0' + v % 10); while (v /= 10); return b + i; }
static void Ev(int t, GogId id = 0, int r = 0) { GogEvent e = { t, id, r }; g_ev.push_back(e); }
static void Stage(int s) { g_stage = s; g_tStage = GetTimeMS(); }

static int g_signCode;
static bool SignIn()
{
    S q, r; { Lock l; q = "/token?client_id=" + g_cid + "&client_secret=" + g_secret;
        if (!g_refresh.empty()) q += "&grant_type=refresh_token&refresh_token=" + g_refresh;
        else { q += "&grant_type=steam_ticket&steam_ticket="; char b[4]; for (size_t i = 0; i < g_ticket.size(); ++i) { sprintf(b, "%%%02X", (u8)g_ticket[i]); q += b; } } }
    const int c = GogHttp(kAuth, "GET", q, "", "", "", r); g_signCode = c; J j; Parse(r, j);
    if (c != 200 || j["access_token"].s.empty()) { Log("sign-in refused: code %d, %.60s %.160s", c, j["error"].s.c_str(), j["error_description"].s.c_str()); return false; }
    S rt; { Lock l; g_access = j["access_token"].s; g_session = j["session_id"].s; g_self = Usr(j["user_id"].id()); if (!j["refresh_token"].s.empty()) g_refresh = j["refresh_token"].s; rt = g_refresh;
        int s = atoi(j["expires_in"].s.c_str()); g_until = GetTimeMS() + (s > 600 ? s - 300 : 300) * 1000u; }
    if (GogSaveToken && !rt.empty()) GogSaveToken(rt.c_str());
    Log("signed in"); return true;
}
static int Web(const char* verb, const S& path, const S& body, J& j)
{
    for (int k = 0;; ++k)
    {
        S a, s, r; bool old; { Lock l; a = g_access; s = g_session; old = (int)(GetTimeMS() - g_until) >= 0; }
        if (old && k == 0) { if (!SignIn()) return 401; continue; }
        const int c = GogHttp(kMp, verb, path, a, s, body, r); j = J(); Parse(r, j);
        if (c == 401 && k == 0) { if (!SignIn()) return c; continue; }
        if (c < 200 || c > 299) Log("%s %.40s: code %d %.200s", verb, path.c_str(), c, r.c_str());
        return c;
    }
}
static void ToLobby(const J& i, GogLobby& L)
{
    L.id = Lob(i["id"].id()); L.owner = Usr(i["owner_member"]["user_id"].id()); L.members = (int)i["members"].v.size(); L.maxMembers = atoi(i["member_max_count"].s.c_str());
    L.joinable = i["joinable"].s == "true"; const J& m = i["matchmaking"]; L.data.clear();
    for (size_t k = 0; k < m.k.size(); ++k) L.data.push_back(std::make_pair(m.k[k], m.v[k].s));
}
static void List()
{
    std::vector<GogLobby> o; S page; int c = 0;
    for (int n = 0; n < 5; ++n)
    {
        J j; c = Web("POST", "/lobbies/matchmaking" + (page.empty() ? S() : "?page_token=" + page), "{\"allow_full\":true,\"filters\":[]}", j); if (c != 200) break;
        const J& a = j["items"]; for (size_t i = 0; i < a.v.size(); ++i) { GogLobby L; ToLobby(a.v[i], L); if (L.id != Lob(0)) o.push_back(L); }
        page = j["page_token"].t == 's' ? j["page_token"].s : S(); if (page.empty() || a.v.empty() || (int)o.size() >= atoi(j["total_count"].s.c_str())) break;
    }
    Lock l; if (c != 200 && o.empty()) { Ev(GOG_LIST_FAILED, 0, c); return; }
    g_lob.swap(o); Log("list: %d games", (int)g_lob.size()); Ev(GOG_LIST, 0, (int)g_lob.size());
}

struct Relay : UDPProxyClientResultHandler
{
    void Go(const char* ip, unsigned short port, RakNetGUID who) { if (g_stage != 4) return; Log("relay ready"); if (g_rak->Connect(ip, port, 0, 0) == CONNECTION_ATTEMPT_STARTED) Stage(5); }
    void Bad(const char* w) { Log("relay: %s", w); g_tRelay = GetTimeMS(); }
    void OnForwardingSuccess(const char* ip, unsigned short p, SystemAddress, SystemAddress, SystemAddress, RakNetGUID g, UDPProxyClient*) { Go(ip, p, g); }
    void OnForwardingInProgress(const char* ip, unsigned short p, SystemAddress, SystemAddress, SystemAddress, RakNetGUID g, UDPProxyClient*) { Go(ip, p, g); }
    void OnForwardingNotification(const char*, unsigned short, SystemAddress, SystemAddress, SystemAddress, RakNetGUID, UDPProxyClient*) { Log("relay opened by another player"); }
    void OnNoServersOnline(SystemAddress, SystemAddress, SystemAddress, RakNetGUID, UDPProxyClient*) { Bad("no servers"); }
    void OnRecipientNotConnected(SystemAddress, SystemAddress, SystemAddress, RakNetGUID, UDPProxyClient*) { Bad("host not known"); }
    void OnAllServersBusy(SystemAddress, SystemAddress, SystemAddress, RakNetGUID, UDPProxyClient*) { Bad("all busy"); }

};
static Relay g_rh;
static void ToSrv(int type, const S& b) { S m; m += (char)0x87; m += (char)type; m += b; g_rak->Send(m.data(), m.size(), IMMEDIATE_PRIORITY, RELIABLE_ORDERED, 0, g_srv, false); }
static Peer* ByMid(GogId m) { for (Peer& p : g_peer) if (p.mid == m) return &p; return 0; }
static Peer* ByUid(GogId u) { Peer* r = 0; for (Peer& p : g_peer) if (p.uid == u && (!r || (p.up && !r->up))) r = &p; return r; }
static void AddPeer(const u8* p, int n)
{
    Peer q; q.mid = q.uid = 0; q.up = false; const u8* e = p + n; PF f; while (Next(p, e, f)) { if (f.f == 1) q.mid = f.v; if (f.f == 2) q.uid = f.v; }
    if (!q.mid || q.mid == g_mid) return; if (Peer* o = ByMid(q.mid)) { o->uid = q.uid; return; } g_peer.push_back(q);
}
static void Prop(const u8* p, int n)
{
    S k, v; const u8* e = p + n; PF f; while (Next(p, e, f)) { if (f.f == 1) k.assign((const char*)f.p, f.n); if (f.f == 2) v.assign((const char*)f.p, f.n); }
    if (k.empty()) return; for (auto& d : g_cur.data) if (d.first == k) { d.second = v; return; } g_cur.data.push_back(std::make_pair(k, v));
}
static void Close(bool say)
{
    if (g_rak)
    {
        if (say && g_stage >= 3) { S b; PutQ(b, 1, g_lobby); ToSrv(11, b); usleep(50000); }
        g_rak->Shutdown(300, 0, HIGH_PRIORITY); g_rak->DetachPlugin(g_px); UDPProxyClient::DestroyInstance(g_px); RakPeerInterface::DestroyInstance(g_rak); g_rak = 0; g_px = 0;
    }
    g_peer.clear(); g_in.clear(); g_lobby = g_mid = g_ownerMid = 0; g_relayTry = 0; Stage(0);
}
static void Link(const char* w)
{
    Peer* q = ByMid(g_ownerMid); RakNetStatistics st; if (!g_rak || !q || !g_rak->GetStatistics(q->a, &st)) return;
    Log("link %s: +%u s, bytes in %u out %u, resent %u, waiting %u, ping %d", w, (unsigned)(GetTimeMS() - g_tStage) / 1000, (unsigned)st.runningTotal[ACTUAL_BYTES_RECEIVED], (unsigned)st.runningTotal[ACTUAL_BYTES_SENT],
        (unsigned)st.runningTotal[USER_MESSAGE_BYTES_RESENT], (unsigned)st.messagesInResendBuffer, g_rak->GetLastPing(q->a));
}
static void Fail(const char* why, int code) { const GogId l = g_lobby; const bool in = g_stage == 6; Log("%s (stage %d, code %d)", why, g_stage, code); Close(!in); if (in) Ev(GOG_LEFT, l, code); else Ev(GOG_JOIN_FAILED, l, code); }
int GogRelayMs;
static void AskRelay() { ++g_relayTry; g_tRelay = GetTimeMS(); Stage(4); if (!g_px->RequestForwarding(g_srv, UNASSIGNED_SYSTEM_ADDRESS, RakNetGUID(g_ownerMid), GogRelayMs ? GogRelayMs : 7000)) Log("relay request not sent"); }
static void FromServer(int type, const u8* p, int n)
{
    const u8* e = p + n; PF f;
    if (type == 4)
    {
        int res = -1; while (Next(p, e, f)) { if (f.f == 2) res = (int)f.v; if (f.f == 3 && f.p) AddPeer(f.p, f.n); if (f.f == 6) g_ownerMid = f.v; }
        if (res != 1) { Fail("GOG refused the join", res); return; }
        Log("in the lobby, %d others", (int)g_peer.size()); if (!g_ownerMid || !ByMid(g_ownerMid)) { Fail("the lobby has no host", 0); return; }
        AskRelay();
    }
    else if (type == 5) { while (Next(p, e, f)) if (f.f == 4 && f.p) Prop(f.p, f.n); }
    else if (type == 6) { while (Next(p, e, f)) if (f.f == 2 && f.p) AddPeer(f.p, f.n); }
    else if (type == 13) { while (Next(p, e, f)) if (f.f == 3 && f.p) Prop(f.p, f.n); if (g_stage == 6) Ev(GOG_DATA, g_lobby); }
    else if (type == 12) { Fail("the lobby was closed", 12); }
    else if (type == 7) { GogId m = 0; while (Next(p, e, f)) if (f.f == 2) m = f.v; if (m && m == g_ownerMid) Fail("the host left", 7); else for (size_t i = 0; i < g_peer.size(); ++i) if (g_peer[i].mid == m) { g_peer.erase(g_peer.begin() + i); break; } }
    else Log("lobby server message %d, %d bytes", type, n);
}
static void FromPeer(Peer& q, const u8* p, int n)
{
    if (n < 2 || p[1] != 3) return; const u8* e = p + n; p += 2; Msg m; m.ch = 0; m.from = q.uid; PF f;
    while (Next(p, e, f)) { if (f.f == 1 && f.p) m.d.assign((const char*)f.p, f.n); if (f.f == 2) m.ch = (int)f.v; }
    if (m.d.empty()) return; if (g_in.size() >= 512) g_in.pop_front(); g_in.push_back(m);
}
static void Net()
{
    if (!g_rak) return;
    for (Packet* k; g_rak && (k = g_rak->Receive()) != 0;)
    {
        const bool srv = k->systemAddress == g_srv; const int id = k->data[0]; RakPeerInterface* const r = g_rak;
        switch (id)
        {
        case ID_CONNECTION_REQUEST_ACCEPTED: case ID_NEW_INCOMING_CONNECTION:
            if (g_stage == 2 && id == ID_CONNECTION_REQUEST_ACCEPTED)
            {
                g_srv = k->systemAddress; Log("lobby server connected"); S b; PutB(b, 1, "1.112.1.0", 9); PutB(b, 2, g_cid.data(), g_cid.size()); ToSrv(16, b);
                b.clear(); PutQ(b, 1, g_lobby); PutI(b, 2, 5); PutI(b, 3, 0); ToSrv(3, b); Stage(3);
            }
            else if (Peer* q = ByMid(k->guid.g))
            {
                q->a = k->systemAddress; q->up = true; S b; b += (char)0x88; b += (char)2; PutQ(b, 1, g_lobby); g_rak->Send(b.data(), b.size(), IMMEDIATE_PRIORITY, RELIABLE_ORDERED, 0, q->a, false);
                b.clear(); PutQ(b, 2, q->mid); PutI(b, 3, 0); ToSrv(10, b);
                if (q->mid == g_ownerMid && g_stage < 6) { Log("connected to the host"); Stage(6); Ev(GOG_ENTERED, g_lobby); }
            }
            break;
        case ID_CONNECTION_ATTEMPT_FAILED: case ID_NO_FREE_INCOMING_CONNECTIONS: case ID_ALREADY_CONNECTED: case ID_INCOMPATIBLE_PROTOCOL_VERSION: case ID_CONNECTION_BANNED: case ID_INVALID_PASSWORD:
            if (g_stage == 2) Fail("the lobby server did not answer", id);
            else if (g_stage == 5) { Log("no answer from the host through the relay (%d)", id); if (g_relayTry < 3) AskRelay(); else Fail("no way to the host", id); }
            break;
        case ID_DISCONNECTION_NOTIFICATION: case ID_CONNECTION_LOST:
            if (srv) { if (g_stage < 6) Fail("the lobby server hung up", id); else Log("lobby server gone, match goes on"); }
            else for (Peer& q : g_peer) if (q.up && q.a == k->systemAddress) { q.up = false; if (q.mid == g_ownerMid) { Fail(id == ID_CONNECTION_LOST ? "connection to the host lost" : "the host closed the connection", id); } break; }
            break;
        case 0x87: if (srv && k->length >= 2) FromServer(k->data[1], k->data + 2, k->length - 2); break;
        case 0x88: for (Peer& q : g_peer) if (q.up && q.a == k->systemAddress) { FromPeer(q, k->data, k->length); break; } break;
        }
        if (r == g_rak) r->DeallocatePacket(k); else break;
    }
    if (!g_rak) return; const TimeMS now = GetTimeMS(), in = now - g_tStage;

    static TimeMS s_ln; if (g_stage == 6 && now - s_ln > (in < 90000 ? 3000u : 60000u)) { s_ln = now; Link("ok"); }
    static TimeMS s_ka; if (g_stage == 6 && !GogRelayMs && now - s_ka > 2000) { s_ka = now; for (Peer& q : g_peer) if (q.up) g_rak->Ping(q.a); }
    if (g_stage == 4 && now - g_tRelay > 4000) { if (g_relayTry < 3) AskRelay(); else Fail("no relay", 0); }
    else if (g_stage == 5 && in > 15000) Fail("the host did not answer", 0);
    else if ((g_stage == 2 || g_stage == 3) && in > 12000) Fail("the lobby server did not answer", 0);
}
static void Join(GogId lobby)
{
    { Lock l; Close(true); g_lobby = lobby; Stage(1); }
    J j; int c = Web("POST", "/lobbies/" + Num(lobby) + "/members", "{}", j); const GogId mid = j["id"].id();
    if (c < 200 || c > 299 || !mid) { Lock l; Fail("GOG did not add us to the lobby", c); return; }
    J b; c = Web("GET", "/lobbies/" + Num(lobby), "", b); S at = b["server_address"].s; const size_t d = at.rfind(':');
    if (c != 200 || d == S::npos) { Lock l; Fail("no lobby server address", c); return; }
    Lock l; ToLobby(b, g_cur); g_mid = mid; g_rak = RakPeerInterface::GetInstance(); ((RakPeer*)g_rak)->SetMyGUID(RakNetGUID(mid)); g_px = UDPProxyClient::GetInstance(); g_px->SetResultHandler(&g_rh); g_rak->AttachPlugin(g_px);
    SocketDescriptor sd(0, 0); const int s = g_rak->Startup(70, &sd, 1); if (s != RAKNET_STARTED) { Fail("no network", s); return; }
    g_rak->SetMaximumIncomingConnections(64); g_rak->SetOccasionalPing(true); g_srv = UNASSIGNED_SYSTEM_ADDRESS; Stage(2);
    const int a = g_rak->Connect(at.substr(0, d).c_str(), (unsigned short)atoi(at.c_str() + d + 1), 0, 0); if (a != CONNECTION_ATTEMPT_STARTED) Fail("no way to the lobby server", a);
}
static void* Work(void*)
{
    for (;;)
    {
        bool sign, list, leave; GogId join; { Lock l; sign = g_doSign; list = g_doList; leave = g_doLeave; join = g_doJoin; g_doSign = g_doList = g_doLeave = false; g_doJoin = 0; }
        if (sign) { const bool ok = SignIn(); Lock l; Ev(ok ? GOG_SIGNED_IN : GOG_SIGN_IN_FAILED, g_self, g_signCode); }
        if (leave) { Lock l; const GogId w = g_lobby; Close(true); if (w) Ev(GOG_LEFT, w, 0); }
        if (list) List();
        if (join) Join(join);
        { Lock l; Net(); }
        usleep(g_stage ? 2000 : 20000);
    }
    return 0;
}
static void Up() { if (g_threadUp) return; g_threadUp = true; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 256 * 1024); pthread_t t; pthread_create(&t, &a, Work, 0); pthread_attr_destroy(&a); }
void GogInit(const char* c, const char* s) { Lock l; g_cid = c; g_secret = s; }
void GogSignInSteam(const void* t, int n) { Lock l; g_ticket.assign((const char*)t, n); g_refresh.clear(); g_doSign = true; Up(); }
void GogSignInRefresh(const char* t) { Lock l; g_refresh = t; g_doSign = true; Up(); }
bool GogSignedIn() { Lock l; return !g_access.empty(); }
GogId GogSelf() { Lock l; return g_self; }
void GogRequestList() { Lock l; g_doList = true; Up(); }
std::vector<GogLobby> GogLobbies() { Lock l; return g_lob; }
bool GogFindLobby(GogId id, GogLobby& o) { Lock l; if (g_stage == 6 && g_cur.id == id) { o = g_cur; return true; } for (auto& L : g_lob) if (L.id == id) { o = L; return true; } return false; }
void GogJoin(GogId id) { Lock l; g_doJoin = id; g_doLeave = false; Up(); }
void GogLeave() { Lock l; g_doLeave = true; g_doJoin = 0; }
bool GogPoll(GogEvent& e) { Lock l; if (g_ev.empty()) return false; e = g_ev.front(); g_ev.pop_front(); return true; }
int GogStage() { return g_stage; }
bool GogSend(GogId to, const void* p, int n, int type, int ch)
{
    Lock l; if (!g_rak || n <= 0) return false; Peer* q = ByUid(to);
    if (to >> 56 == 1 && to == g_lobby) { q = ByMid(g_ownerMid); ch |= 128; }
    if (!q || !q->up) return false; S b; b += (char)0x88; b += (char)3; PutB(b, 1, p, n); PutI(b, 2, ch);
    return g_rak->Send(b.data(), b.size(), type >= 2 ? IMMEDIATE_PRIORITY : HIGH_PRIORITY, type & 1 ? RELIABLE_ORDERED : UNRELIABLE_SEQUENCED, 0, q->a, false) != 0;
}
int GogRecvSize(int ch) { Lock l; for (auto& m : g_in) if (m.ch == ch) return (int)m.d.size(); return -1; }
int GogRecv(int ch, void* p, int cap, GogId* from, bool take)
{
    Lock l; for (size_t i = 0; i < g_in.size(); ++i) if (g_in[i].ch == ch)
    { const int n = (int)g_in[i].d.size() < cap ? (int)g_in[i].d.size() : cap; if (p) memcpy(p, g_in[i].d.data(), n); if (from) *from = g_in[i].from; if (take) g_in.erase(g_in.begin() + i); return n; }
    return -1;
}
int GogPing(GogId u) { Lock l; Peer* q = g_rak ? ByUid(u) : 0; return q && q->up ? g_rak->GetAveragePing(q->a) : -1; }
