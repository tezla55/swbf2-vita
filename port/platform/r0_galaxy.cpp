
#include <stdio.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>
#include "Steam/galaxy_api.h"
#include "../gog/r0_gog.h"
extern "C" void Stage4Log(const char* fmt, ...);
#define R0_GOG_FILE "ux0:data/swbf2/gog_login.txt"
static int g_lists;
static int g_state;
static int g_err_;
static std::string g_name;
static bool StoreToken(const char* t)
{

    FILE* f = fopen(R0_GOG_FILE ".new", "w"); if (!f) return false; const size_t n = strlen(t); const bool ok = fwrite(t, 1, n, f) == n; if (fclose(f) || !ok) return false;
    remove(R0_GOG_FILE); rename(R0_GOG_FILE ".new", R0_GOG_FILE); return true;
}
static void SaveToken(const char* t) { StoreToken(t); }
extern "C" bool R0GogStoreLogin(const char* t) { return StoreToken(t); }
static bool LoadToken(std::string& o)
{
    char b[2048]; for (const char* p : { R0_GOG_FILE, R0_GOG_FILE ".new" }) { FILE* f = fopen(p, "r"); if (!f) continue; const size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0; b[strcspn(b, " \r\n\t")] = 0; if (b[0]) { o = b; return true; } }
    return false;
}
static void LogLine(const char* s) { Stage4Log("R0GOG %s", s); }

extern "C" void R0SslRandom(void);
extern "C" int R0SysNewSet(int);
struct Sys { int old; explicit Sys(int n = 1) { old = R0SysNewSet(n); } ~Sys() { R0SysNewSet(old); } };
namespace galaxy { namespace api {
struct Reg : IListenerRegistrar
{
    std::map<int, std::vector<IGalaxyListener*> > m;
    void Register(ListenerType t, IGalaxyListener* l) { Sys k; m[t].push_back(l); }
    void Unregister(ListenerType t, IGalaxyListener* l) { Sys k; auto& v = m[t]; for (size_t i = 0; i < v.size(); ++i) if (v[i] == l) { v.erase(v.begin() + i); return; } }
    template <class T, class F> void Each(ListenerType t, F f) { std::vector<IGalaxyListener*> v; { Sys k; v = m[t]; } Sys game(0); for (IGalaxyListener* l : v) f(static_cast<T*>(l)); }
};
static Reg g_reg;
struct User : IUser
{
    bool SignedIn() { return g_state == 2; } GalaxyID GetGalaxyID() { return GalaxyID(GogSelf()); }
    void SignInWithServerKey(const char*) {} void SignInWithXboxOne(unsigned) {} void SignInWithPS4(const char*, const char*, const char*, unsigned) {} void SignInWithGalaxyCheckConnectivity(bool) {}
    void SignInWithSteam(const char*, int, const char* name) { Sys k; g_name = name ? name : ""; std::string t; if (!LoadToken(t)) { g_state = 3; m_fail = true; return; } g_state = 1; GogSignInRefresh(t.c_str()); }
    bool m_fail = false;
};
static User g_user;
struct Friends : IFriends
{
    void RequestUserInformation(GalaxyID, bool) {} const char* GetPersonaName() { return g_name.c_str(); } void GetPersonaNameCopy(char* b, unsigned n) { snprintf(b, n, "%s", g_name.c_str()); } int GetPersonaState() { return 1; }
    const char* GetFriendPersonaName(GalaxyID) { return ""; } void GetFriendPersonaNameCopy(GalaxyID, char* b, unsigned n) { if (n) *b = 0; } int GetFriendPersonaState(GalaxyID) { return 0; } const char* GetFriendAvatarUrl(GalaxyID, int) { return ""; }
    void GetFriendAvatarUrlCopy(GalaxyID, int, char* b, unsigned n) { if (n) *b = 0; } unsigned GetFriendAvatarImageID(GalaxyID, int) { return 0; } void GetFriendAvatarImageRGBA(GalaxyID, int, void*, unsigned) {} bool IsFriendAvatarImageRGBAAvailable(GalaxyID, int) { return false; }
    void RequestFriendList() {} bool IsFriend(GalaxyID) { return false; } unsigned GetFriendCount() { return 0; } GalaxyID GetFriendByIndex(unsigned) { return GalaxyID(); } void SendFriendInvitation(GalaxyID) {} void RequestFriendInvitationList() {}
    unsigned GetFriendInvitationCount() { return 0; } void GetFriendInvitationByIndex(unsigned, GalaxyID&, unsigned&) {} void RespondToFriendInvitation(GalaxyID, bool) {} void DeleteFriend(GalaxyID) {} void SetRichPresence(const char*, const char*) {} void DeleteRichPresence(const char*) {}
};
static Friends g_friends;
struct Stats : IStats { void RequestUserStatsAndAchievements(GalaxyID) {} }; static Stats g_stats;
struct Match : IMatchmaking
{
    std::vector<GogLobby> list; std::vector<std::pair<std::string, std::string> > no; std::vector<GogId> ask; bool noCreate = false; GogLobby cur; GogId curId = 0;
    const GogLobby* Get(GogId id) { if (curId && id == curId) return &cur; for (auto& l : list) if (l.id == id) return &l; return 0; }
    const char* Key(const GogLobby* l, const char* k) { if (l) for (auto& d : l->data) if (d.first == k) return d.second.c_str(); return ""; }
    void CreateLobby(int, unsigned, bool, int) { noCreate = true; }
    bool RequestLobbyList(bool) { GogRequestList(); return true; }
    void AddRequestLobbyListStringFilter(const char* k, const char* v, int) { Sys sys; no.clear(); no.push_back(std::make_pair(std::string(k), std::string(v))); }
    void AddRequestLobbyListNumericalFilter(const char*, int, int) {} void AddRequestLobbyListNearValueFilter(const char*, int) {}
    GalaxyID GetLobbyByIndex(unsigned i) { return GalaxyID(i < list.size() ? list[i].id : 0); }
    void JoinLobby(GalaxyID l) { GogJoin(l.value); } void LeaveLobby(GalaxyID) { GogLeave(); }
    void SetMaxNumLobbyMembers(GalaxyID, unsigned) {} unsigned GetMaxNumLobbyMembers(GalaxyID i) { const GogLobby* l = Get(i.value); return l ? l->maxMembers : 0; } unsigned GetNumLobbyMembers(GalaxyID i) { const GogLobby* l = Get(i.value); return l ? l->members : 0; }
    GalaxyID GetLobbyMemberByIndex(GalaxyID i, unsigned n) { return n == 0 ? GetLobbyOwner(i) : GalaxyID(); } void SetLobbyType(GalaxyID, int) {} int GetLobbyType(GalaxyID) { return 2; } bool SetLobbyJoinable(GalaxyID, bool) { return false; }
    bool IsLobbyJoinable(GalaxyID i) { const GogLobby* l = Get(i.value); return l && l->joinable; } void RequestLobbyData(GalaxyID i) { Sys k; ask.push_back(i.value); }
    const char* GetLobbyData(GalaxyID i, const char* k) { return Key(Get(i.value), k); } void GetLobbyDataCopy(GalaxyID i, const char* k, char* b, unsigned n) { snprintf(b, n, "%s", GetLobbyData(i, k)); } bool SetLobbyData(GalaxyID, const char*, const char*) { return false; }
    unsigned GetLobbyDataCount(GalaxyID i) { const GogLobby* l = Get(i.value); return l ? l->data.size() : 0; }
    bool GetLobbyDataByIndex(GalaxyID i, unsigned n, char* k, unsigned kn, char* v, unsigned vn) { const GogLobby* l = Get(i.value); if (!l || n >= l->data.size()) return false; snprintf(k, kn, "%s", l->data[n].first.c_str()); snprintf(v, vn, "%s", l->data[n].second.c_str()); return true; }
    void DeleteLobbyData(GalaxyID, const char*) {} const char* GetLobbyMemberData(GalaxyID, GalaxyID, const char*) { return ""; } void GetLobbyMemberDataCopy(GalaxyID, GalaxyID, const char*, char* b, unsigned n) { if (n) *b = 0; } void SetLobbyMemberData(GalaxyID, const char*, const char*) {}
    unsigned GetLobbyMemberDataCount(GalaxyID, GalaxyID) { return 0; } bool GetLobbyMemberDataByIndex(GalaxyID, GalaxyID, unsigned, char*, unsigned, char*, unsigned) { return false; } void DeleteLobbyMemberData(GalaxyID, const char*) {}
    GalaxyID GetLobbyOwner(GalaxyID i) { const GogLobby* l = Get(i.value); return GalaxyID(l ? l->owner : 0); }
};
static Match g_match;
struct Net : INetworking
{
    const int base; explicit Net(int b) : base(b) {}
    bool SendP2PPacket(GalaxyID to, const void* p, unsigned n, int type, int ch) { return GogSend(to.value, p, (int)n, type, ch); }
    bool PeekP2PPacket(void* p, unsigned cap, unsigned* n, GalaxyID& f, int ch) { return Read(p, cap, n, f, ch, false); }
    bool IsP2PPacketAvailable(unsigned* n, int ch) { const int s = GogRecvSize(ch | base); if (s < 0) return false; *n = (unsigned)s; return true; }
    bool ReadP2PPacket(void* p, unsigned cap, unsigned* n, GalaxyID& f, int ch) { return Read(p, cap, n, f, ch, true); }
    void PopP2PPacket(int ch) { GogRecv(ch | base, 0, 0, 0, true); }
    int GetPingWith(GalaxyID i) { if (i.value >> 56 == 1) { if (i.value != g_match.curId) return -1; i.value = g_match.cur.owner; } return GogPing(i.value); }
    bool Read(void* p, unsigned cap, unsigned* n, GalaxyID& f, int ch, bool take) { GogId from = 0; const int r = GogRecv(ch | base, p, (int)cap, &from, take); if (r < 0) return false; *n = (unsigned)r; f.value = from; return true; }
};
static Net g_net(0), g_hostNet(128);
static void Dispatch()
{
    Sys sys;
    if (g_user.m_fail) { g_user.m_fail = false; g_reg.Each<IAuthListener>(AUTH, [](IAuthListener* l) { l->OnAuthFailure(0); }); }
    if (g_match.noCreate) { g_match.noCreate = false; g_reg.Each<ILobbyCreatedListener>(LOBBY_CREATED, [](ILobbyCreatedListener* l) { l->OnLobbyCreated(GalaxyID(), 1); }); }
    GogEvent e;
    while (GogPoll(e)) switch (e.type)
    {
    case GOG_SIGNED_IN: g_state = 2; g_reg.Each<IAuthListener>(AUTH, [](IAuthListener* l) { l->OnAuthSuccess(); }); break;
    case GOG_SIGN_IN_FAILED: g_err_ = e.result; g_state = e.result == -60 ? 7 : e.result == -5 || e.result == -6 || e.result == -7 || e.result == -28 || e.result == -35 || e.result == -52 || e.result == -55 || e.result == -56 || e.result >= 500 ? 5 : e.result <= 0 ? 6 : 4; g_reg.Each<IAuthListener>(AUTH, [](IAuthListener* l) { l->OnAuthFailure(0); }); break;
    case GOG_LIST: case GOG_LIST_FAILED:
    {
        g_lists = (abs(g_lists) + 1) * (e.type == GOG_LIST ? 1 : -1);
        g_match.ask.clear(); if (e.type == GOG_LIST) { std::vector<GogLobby> all = GogLobbies(), k; for (auto& L : all) { bool out = !L.joinable; for (auto& f : g_match.no) if (f.second == g_match.Key(&L, f.first.c_str())) out = true; if (!out) k.push_back(L); } g_match.list.swap(k); }
        const unsigned n = g_match.list.size(); Stage4Log("R0GOG %u games open of %u", n, (unsigned)GogLobbies().size()); const bool bad = e.type == GOG_LIST_FAILED; g_reg.Each<ILobbyListListener>(LOBBY_LIST, [=](ILobbyListListener* l) { l->OnLobbyList(bad ? 0 : n, bad); });
    } break;
    case GOG_ENTERED:
    {
        if (!GogFindLobby(e.id, g_match.cur)) g_match.cur = GogLobby(); g_match.curId = e.id; const GalaxyID id(e.id);
        g_reg.Each<ILobbyEnteredListener>(LOBBY_ENTERED, [&](ILobbyEnteredListener* l) { l->OnLobbyEntered(id, 0); });
    } break;
    case GOG_JOIN_FAILED: { const GalaxyID id(e.id); g_reg.Each<ILobbyEnteredListener>(LOBBY_ENTERED, [&](ILobbyEnteredListener* l) { l->OnLobbyEntered(id, 3); }); } break;
    case GOG_LEFT: { const GalaxyID id(e.id); g_match.curId = 0; g_reg.Each<ILobbyLeftListener>(LOBBY_LEFT, [&](ILobbyLeftListener* l) { l->OnLobbyLeft(id, e.result != 0); }); } break;
    case GOG_DATA: { GogLobby c; if (e.id == g_match.curId && GogFindLobby(e.id, c)) g_match.cur = c; } break;
    }
    if (!g_match.ask.empty()) { std::vector<GogId> a; a.swap(g_match.ask); for (GogId i : a) { const GalaxyID id(i), none; g_reg.Each<ILobbyDataListener>(LOBBY_DATA, [&](ILobbyDataListener* l) { l->OnLobbyDataUpdated(id, none); }); } }
}
struct Galaxy : IGalaxy
{
    void Init(const char* id, const char* secret, const char*, bool) { R0SslRandom(); GogLog = LogLine; GogSaveToken = SaveToken; GogInit(id, secret); } void Init(const char* a, const char* b, bool c) { Init(a, b, ".", c); } void Init(const InitOptions&) {}
    void Shutdown() {} IUser* User() { return &g_user; } IFriends* Friends() { return &g_friends; } void* Chat() { return 0; } IMatchmaking* Matchmaking() { return &g_match; } INetworking* Networking() { return &g_net; } INetworking* ServerNetworking() { return &g_hostNet; }
    IStats* Stats() { return &g_stats; } void* Utils() { return 0; } void* Apps() { return 0; } void* Storage() { return 0; } void* CustomNetworking() { return 0; } IListenerRegistrar* GetListenerRegistrar() { return &g_reg; } void* GetLogger() { return 0; }
    void ProcessData() { Dispatch(); }
};
static Galaxy g_galaxy; static bool g_made;
struct NoError : IErrorManager { IError* GetLastError() { return 0; } }; static NoError g_err;
IGalaxy* GalaxyFactory::GetInstance() { return g_made ? &g_galaxy : 0; }
IErrorManager* GalaxyFactory::GetErrorManager() { return &g_err; }
void GalaxyFactory::ResetInstance() { g_made = false; }
IGalaxy* GalaxyFactory::CreateInstance() { g_made = true; return &g_galaxy; }
}}
extern "C" int R0GogLists(void) { return g_lists; }
extern "C" int R0GogState(void) { return g_state; }
extern "C" int R0GogError(void) { return g_err_; }
extern "C" int R0GogJoinStage(void) { return GogStage(); }

extern "C" bool R0GogOwnGame(const char* name) { const GogId me = GogSelf(); for (auto& l : galaxy::api::g_match.list) if (me && l.owner == me && !strcmp(galaxy::api::g_match.Key(&l, "fgd_str_host_name"), name)) return true; return false; }
