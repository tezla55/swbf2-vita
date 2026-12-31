
#include <windows.h>
#include <winhttp.h>
#include <stdio.h>
#include <string>
#include "gog_client_id.h"
typedef std::string S;
#ifdef FAKE
static const wchar_t *kAuth = L"auth.gog.zzz", *kMp = L"multiplayer.gog.zzz";
#else
static const wchar_t *kAuth = L"auth.gog.com", *kMp = L"multiplayer.gog.com";
#endif
static int End(int rc) { printf("\nPress Enter to close.\n"); fflush(stdout); getchar(); return rc; }
static S Hex(const unsigned char* p, unsigned n) { S r; char b[4]; while (n--) { sprintf(b, "%%%02X", *p++); r += b; } return r; }
static int Http(const wchar_t* host, const wchar_t* verb, const S& path, const S& bearer, const S& session, const S& body, S& out)
{
    int code = 0; out.clear();
    HINTERNET s = WinHttpOpen(L"GOGGalaxySDK/1.112.1.0 (Windows_32bit) GOGGalaxyMultiplayerProtocol/1", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, 0, 0, 0);
    DWORD tls = 0x800; WinHttpSetOption(s, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls);
    WinHttpSetTimeouts(s, 10000, 10000, 15000, 15000);
    HINTERNET c = WinHttpConnect(s, host, 443, 0);
    std::wstring wp(path.begin(), path.end());
    HINTERNET r = WinHttpOpenRequest(c, verb, wp.c_str(), 0, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE | WINHTTP_FLAG_ESCAPE_DISABLE);
#ifdef FAKE
    DWORD ig = 0x3300; WinHttpSetOption(r, WINHTTP_OPTION_SECURITY_FLAGS, &ig, sizeof ig);
#endif
    S h = "Content-Type: application/json\r\nAccept: application/json\r\n";
    if (!bearer.empty()) h += "Authorization: Bearer " + bearer + "\r\n";
    if (!session.empty()) h += "X-Session: " + session + "\r\n";
    std::wstring wh(h.begin(), h.end());
    if (WinHttpSendRequest(r, wh.c_str(), (DWORD)-1, (void*)body.data(), body.size(), body.size(), 0) && WinHttpReceiveResponse(r, 0)) {
        DWORD n = sizeof code; WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &code, &n, 0);
        char b[4096]; while (WinHttpReadData(r, b, sizeof b, &n) && n) out.append(b, n);
    } else code = -(int)GetLastError();
    WinHttpCloseHandle(r); WinHttpCloseHandle(c); WinHttpCloseHandle(s); return code;
}
static S Field(const S& j, const char* k)
{
    size_t p = j.find(S("\"") + k + "\""); if (p == S::npos) return "";
    p = j.find(':', p); if (p == S::npos) return ""; p = j.find_first_not_of(" \t\r\n", p + 1); if (p == S::npos) return "";
    if (j[p] == '"') { size_t e = j.find('"', p + 1); return j.substr(p + 1, e - p - 1); }
    return j.substr(p, j.find_first_of(",}] \r\n", p) - p);
}
static int Ticket(unsigned char* t, unsigned max)
{
#ifdef FAKE
    memset(t, 'A', 8); return 8;
#endif
    SetEnvironmentVariableA("SteamAppId", "6060"); SetEnvironmentVariableA("SteamGameId", "6060");
    HMODULE m = LoadLibraryA("steam_api.dll");
    if (!m) { printf("steam_api.dll is not here. Install the game in Steam again.\n"); return 0; }
#define F(ret, name, args) ret(__cdecl* name) args = (ret(__cdecl*) args)GetProcAddress(m, #name); if (!name) { printf("steam_api.dll has no %s\n", #name); return 0; }
    F(bool, SteamAPI_Init, ()) F(void, SteamAPI_RunCallbacks, ()) F(int, SteamAPI_GetHSteamUser, ()) F(int, SteamAPI_GetHSteamPipe, ()) F(void*, SteamClient, ())
    F(void*, SteamAPI_ISteamClient_GetISteamUser, (void*, int, int, const char*))
    F(bool, SteamAPI_ISteamUser_BLoggedOn, (void*))
    F(unsigned __int64, SteamAPI_ISteamUser_RequestEncryptedAppTicket, (void*, void*, int))
    F(bool, SteamAPI_ISteamUser_GetEncryptedAppTicket, (void*, void*, int, unsigned*))
#undef F
    if (!SteamAPI_Init()) { printf("Steam did not answer. Start Steam, sign in with the account that owns the game, and try again.\n"); return 0; }
    void* cl = SteamClient(); void* u = cl ? SteamAPI_ISteamClient_GetISteamUser(cl, SteamAPI_GetHSteamUser(), SteamAPI_GetHSteamPipe(), STEAMUSER_VER) : 0;
    if (!u || !SteamAPI_ISteamUser_BLoggedOn(u)) { printf("Steam is not signed in or is offline.\n"); return 0; }
    SteamAPI_ISteamUser_RequestEncryptedAppTicket(u, 0, 0);
    for (int i = 0; i < 150; i++) { SteamAPI_RunCallbacks(); unsigned n = 0; if (SteamAPI_ISteamUser_GetEncryptedAppTicket(u, t, max, &n) && n) return n; Sleep(100); }
    printf("Steam gave no ticket within 15 seconds.\n"); return 0;
}
#ifndef R0_LINK
int main()
{
    printf("Battlefront II: GOG test\n\nThis signs in to GOG with your Steam copy, as the game does, and reads the game list once.\n\n");
    unsigned char t[1024]; int n = Ticket(t, sizeof t); if (!n) return End(1);
    printf("Steam: ok (ticket of %d bytes)\n", n);
    S r; int c = Http(kAuth, L"GET", S("/token?client_id=" GOG_ID "&client_secret=" GOG_SECRET "&grant_type=steam_ticket&steam_ticket=") + Hex(t, n), "", "", "", r);
    S at = Field(r, "access_token"), se = Field(r, "session_id");
    if (at.empty()) {
        printf("GOG sign-in: refused, code %d, error \"%s\" %s\n", c, Field(r, "error").c_str(), Field(r, "error_description").c_str());
        if (r.find("registration_token") != S::npos) printf("GOG does not know this Steam account yet. Start the game once, open its Internet game list, then run this again.\n");
        return End(2);
    }
    printf("GOG sign-in: ok (login lasts %s seconds, renewable: %s)\n", Field(r, "expires_in").c_str(), Field(r, "refresh_token").empty() ? "no" : "yes");
    c = Http(kMp, L"POST", "/lobbies/matchmaking", at, se, "{\"allow_full\":true,\"filters\":[]}", r);
    printf("Game list: code %d, %u bytes\n", c, (unsigned)r.size());
    if (c == 200) { FILE* f = fopen("gog_games.json", "wb"); if (f) { fwrite(r.data(), 1, r.size(), f); fclose(f); printf("Saved as gog_games.json in this folder.\n"); } }
    else printf("%.300s\n", r.c_str());
    return End(c == 200 ? 0 : 3);
}
#endif
