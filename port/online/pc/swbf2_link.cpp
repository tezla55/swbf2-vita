
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
#include <bcrypt.h>
#include <vector>
#define R0_LINK
#include "gog_test.cpp"
#define R0_LINK_PORT 36560
typedef unsigned char u8;

static bool Exists(const S& p) { return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static S Text(const S& p) { S r; FILE* f = fopen(p.c_str(), "rb"); if (!f) return r; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) r.append(b, n); fclose(f); return r; }
static bool IsGame(const S& d) { return Exists(d + "\\BattlefrontII.exe") && Exists(d + "\\steam_api.dll"); }
static S Reg(HKEY k, const char* sub, const char* name) { char b[MAX_PATH]; DWORD n = sizeof b; return RegGetValueA(k, sub, name, RRF_RT_REG_SZ, 0, b, &n) == ERROR_SUCCESS ? S(b) : S(); }

static std::vector<S> Vdf(const S& t, const char* key)
{
    std::vector<S> r; const S k = S("\"") + key + "\"";
    for (size_t p = 0; (p = t.find(k, p)) != S::npos;)
    {
        p += k.size(); size_t a = t.find_first_not_of(" \t", p); if (a == S::npos || t[a] != '"') continue;
        S v; for (++a; a < t.size() && t[a] != '"'; ++a) { if (t[a] == '\\' && a + 1 < t.size()) ++a; v += t[a]; }
        r.push_back(v); p = a;
    }
    return r;
}
static S FindGame()
{
    char b[MAX_PATH]; GetModuleFileNameA(0, b, sizeof b); S here = b; here.resize(here.rfind('\\')); if (IsGame(here)) return here;
    S steam = Reg(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath"); if (steam.empty()) steam = Reg(HKEY_LOCAL_MACHINE, "Software\\Valve\\Steam", "InstallPath");
    if (steam.empty()) return "";
    std::vector<S> lib = Vdf(Text(steam + "\\steamapps\\libraryfolders.vdf"), "path"); lib.insert(lib.begin(), steam);
    for (const S& l : lib)
    {
        std::vector<S> d = Vdf(Text(l + "\\steamapps\\appmanifest_6060.acf"), "installdir"); if (d.empty()) continue;
        const S g = l + "\\steamapps\\common\\" + d[0]; if (IsGame(g + "\\GameData")) return g + "\\GameData"; if (IsGame(g)) return g;
    }
    return "";
}

static bool Sha(const u8* p, unsigned n, u8* out)
{
    BCRYPT_ALG_HANDLE a; BCRYPT_HASH_HANDLE h; if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, 0, 0)) return false;
    bool ok = !BCryptCreateHash(a, &h, 0, 0, 0, 0, 0); if (ok) { ok = !BCryptHashData(h, (u8*)p, n, 0) && !BCryptFinishHash(h, out, 32, 0); BCryptDestroyHash(h); }
    BCryptCloseAlgorithmProvider(a, 0); return ok;
}
static bool Seal(const u8* mod, const S& t, S& out)
{
    HCRYPTPROV p; HCRYPTKEY k; if (!CryptAcquireContextA(&p, 0, 0, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return false;
    struct { BLOBHEADER h; RSAPUBKEY r; u8 m[256]; } b; b.h.bType = PUBLICKEYBLOB; b.h.bVersion = CUR_BLOB_VERSION; b.h.reserved = 0; b.h.aiKeyAlg = CALG_RSA_KEYX;
    b.r.magic = 0x31415352; b.r.bitlen = 2048; b.r.pubexp = 65537; for (int i = 0; i < 256; ++i) b.m[i] = mod[255 - i];
    bool ok = CryptImportKey(p, (BYTE*)&b, sizeof b, 0, 0, &k);
    if (ok)
    {
        for (size_t at = 0; ok && at < t.size(); at += 200)
        {
            u8 o[256]; DWORD n = t.size() - at < 200 ? t.size() - at : 200; memcpy(o, t.data() + at, n);
            ok = CryptEncrypt(k, 0, TRUE, CRYPT_OAEP, o, &n, sizeof o) && n == 256; if (ok) for (int i = 255; i >= 0; --i) out += (char)o[i];
            SecureZeroMemory(o, sizeof o);
        }
        CryptDestroyKey(k);
    }
    CryptReleaseContext(p, 0); return ok;
}

static SOCKET g_s; static const char* g_only;
static void SendTo(const S& m, unsigned long ip) { sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(R0_LINK_PORT); a.sin_addr.s_addr = ip; sendto(g_s, m.data(), m.size(), 0, (sockaddr*)&a, sizeof a); }
static void Call(const S& m)
{
    if (g_only) { SendTo(m, inet_addr(g_only)); return; }
    static u8 b[32768]; ULONG n = sizeof b; if (GetIpAddrTable((MIB_IPADDRTABLE*)b, &n, FALSE)) { SendTo(m, INADDR_BROADCAST); return; }
    const MIB_IPADDRTABLE* t = (const MIB_IPADDRTABLE*)b;
    for (DWORD i = 0; i < t->dwNumEntries; ++i) { const DWORD a = t->table[i].dwAddr, k = t->table[i].dwMask; if (a && k && k != 0xFFFFFFFF && (a & 0xFF) != 127) SendTo(m, a | ~k); }
}
static int Recv(u8* b, int cap, unsigned long& ip, int ms)
{
    fd_set f; FD_ZERO(&f); FD_SET(g_s, &f); timeval t = { ms / 1000, ms % 1000 * 1000 }; if (select(0, &f, 0, 0, &t) <= 0) return -1;
    sockaddr_in a; int al = sizeof a; const int n = recvfrom(g_s, (char*)b, cap, 0, (sockaddr*)&a, &al); if (n >= 0) { if (a.sin_port != htons(R0_LINK_PORT)) return -1; ip = a.sin_addr.s_addr; } return n;
}
static S Msg(char t, const void* p, size_t n) { S r = "R0LK1"; r += t; r.append((const char*)p, n); return r; }

static int Ask(const S& m, unsigned long ip, const char* want, int seconds)
{
    for (int i = 0; i < seconds * 2; ++i) { SendTo(m, ip); const DWORD t0 = GetTickCount(); while (GetTickCount() - t0 < 500) { u8 b[600]; unsigned long from; if (Recv(b, sizeof b, from, 100) >= 6 && from == ip && !memcmp(b, "R0LK1", 5) && strchr(want, b[5])) return b[5]; } }
    return 0;
}

static volatile LONG g_typed;
static DWORD WINAPI Reader(void*) { char b[64]; while (fgets(b, sizeof b, stdin)) InterlockedExchange(&g_typed, b[0] == '\n' || b[0] == '\r' ? 13 : b[0] | 32); return 0; }
static int Typed() { return InterlockedExchange(&g_typed, 0); }

static int Stop(int rc) { printf("\nPress Enter to close.\n"); fflush(stdout); while (!Typed()) Sleep(50); return rc; }
static int ToFile(const S& rt)
{
    FILE* f = fopen("gog_login.txt", "wb"); if (!f || fwrite(rt.data(), 1, rt.size(), f) != rt.size() || fclose(f)) { printf("Could not write gog_login.txt in this folder.\n"); return Stop(3); }
    printf("Saved gog_login.txt in this folder. Copy it to ux0:data/swbf2/ on the Vita, then delete it here:\nanyone who has it can play online as you.\n"); return Stop(0);
}
static int Give(const S& rt)
{
    WSADATA w; WSAStartup(0x202, &w); g_s = socket(AF_INET, SOCK_DGRAM, 0); BOOL on = TRUE; setsockopt(g_s, SOL_SOCKET, SO_BROADCAST, (char*)&on, sizeof on);
    printf("On the Vita, open Multiplayer > Internet and stay on that page. Both must be in the same network.\nLooking for the Vita... (type F and Enter to save the login as a file instead)\n"); fflush(stdout); CreateThread(0, 0, Reader, 0, 0, 0);
    std::vector<unsigned long> no; int calls = 0;
    for (;;)
    {
        u8 secret[16], promise[32]; if (BCryptGenRandom(0, secret, 16, BCRYPT_USE_SYSTEM_PREFERRED_RNG) || !Sha(secret, 16, promise)) { printf("Windows gave no random numbers.\n"); return Stop(5); }
        u8 b[600]; unsigned long ip = 0; bool got = false;
        while (!got)
        {
            Call(Msg('?', promise, 32)); if (++calls == 20) printf("No Vita yet. Is its Internet page open, and does the page ask for swbf2-link? If your router keeps\ndevices apart (guest Wi-Fi), type F and Enter.\n"), fflush(stdout);
            const DWORD t0 = GetTickCount();
            while (!got && GetTickCount() - t0 < 1000)
            {
                if (Recv(b, sizeof b, ip, 100) == 270 && !memcmp(b, "R0LK1!", 6) && !memcmp(b + 6, promise, 8)) { got = true; for (unsigned long x : no) if (x == ip) got = false; }
                if (Typed() == 'f') return ToFile(rt);
            }
        }
        u8 m[272], h[32]; memcpy(m, b + 14, 256); memcpy(m + 256, secret, 16); if (!Sha(m, 272, h)) return Stop(5);
        if (!Ask(Msg('n', secret, 16), ip, "s", 10)) continue;
        const unsigned c = (((unsigned)h[0] << 24) | h[1] << 16 | h[2] << 8 | h[3]) % 1000000u;
        printf("\nFound a Vita. Code: %03u %03u\nIf the Vita shows the same code, press Enter. If not, type N and Enter.\n", c / 1000, c % 1000);
        fflush(stdout); int k; DWORD t0 = GetTickCount(); Typed();
        while ((k = Typed()) != 13 && k != 'n') { if (GetTickCount() - t0 > 2000) { t0 = GetTickCount(); SendTo(Msg('n', secret, 16), ip); } Sleep(50); }
        if (k == 'n') { no.push_back(ip); printf("Not sent. Looking for another Vita...\n"); continue; }
        S x; if (!Seal(m, rt, x) || x.size() > 5 * 256) { printf("Could not encrypt the login on this PC.\n"); return Stop(5); }
        const char n = (char)(x.size() / 256); const S t = Msg('t', &n, 1) + x; const int r = Ask(t, ip, "kx", 15);
        if (r == 'k') { printf("\nDone. The Vita is linked and signs in by itself now.\n"); return Stop(0); }
        printf(r ? "\nThe Vita could not use what arrived. Trying again...\n" : "\nThe Vita stopped answering. Trying again...\n");
    }
}
int main(int argc, char** argv)
{
    printf("Star Wars Battlefront II (Vita): link to Internet games\n\nThis gets a login for the game's online list with the Steam account on this PC, as the game does, and gives it\nto your Vita. No password is needed. Keep Steam open.\n\n"); fflush(stdout);
    g_only = argc > 1 ? argv[1] : 0;
#ifndef FAKE
    const S g = FindGame(); if (g.empty()) { printf("Battlefront II (Classic, 2005) from Steam was not found on this PC. Install it in Steam, or put this program in the\nfolder that holds BattlefrontII.exe.\n"); return End(1); }
    SetDllDirectoryA(g.c_str());
#endif
    u8 t[1024]; int n = Ticket(t, sizeof t); if (!n) return End(1);
    S r; int c = Http(kAuth, L"GET", S("/token?client_id=" GOG_ID "&client_secret=" GOG_SECRET "&grant_type=steam_ticket&steam_ticket=") + Hex(t, n), "", "", "", r);
    const S rt = Field(r, "refresh_token");
    if (rt.empty())
    {
        if (c < 0) { printf("GOG could not be reached (error %d). Check the internet connection and try again.\n", -c); return End(2); }
        printf("GOG sign-in: refused, code %d, error \"%s\"\n", c, Field(r, "error").c_str());
        if (r.find("registration_token") != S::npos) printf("GOG does not know this Steam account yet. Start the game once, open its Internet game list, then run this again.\n");
        return End(2);
    }
    printf("Signed in with Steam.\n\n"); return Give(rt);
}
