
#include "r0_gog.h"
typedef std::string S;
#define AGENT "GOGGalaxySDK/1.112.1.0 (Windows_32bit) GOGGalaxyMultiplayerProtocol/1"
#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
int GogHttp(const char* host, const char* verb, const S& path, const S& bearer, const S& session, const S& body, S& out)
{
    int code = 0; out.clear(); std::wstring wh(host, host + strlen(host)), wv(verb, verb + strlen(verb)), wp(path.begin(), path.end());
    HINTERNET s = WinHttpOpen(L"" AGENT, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, 0, 0, 0); DWORD tls = 0x800; WinHttpSetOption(s, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls);
    WinHttpSetTimeouts(s, 10000, 10000, 15000, 15000); HINTERNET c = WinHttpConnect(s, wh.c_str(), 443, 0);
    HINTERNET r = WinHttpOpenRequest(c, wv.c_str(), wp.c_str(), 0, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE | WINHTTP_FLAG_ESCAPE_DISABLE);
    DWORD ig = 0x3300; if (GogTest) WinHttpSetOption(r, WINHTTP_OPTION_SECURITY_FLAGS, &ig, sizeof ig);
    S h = "Content-Type: application/json\r\nAccept: application/json\r\n"; if (!bearer.empty()) h += "Authorization: Bearer " + bearer + "\r\n"; if (!session.empty()) h += "X-Session: " + session + "\r\n";
    std::wstring w(h.begin(), h.end());
    if (WinHttpSendRequest(r, w.c_str(), (DWORD)-1, (void*)body.data(), body.size(), body.size(), 0) && WinHttpReceiveResponse(r, 0))
    {
        DWORD n = sizeof code; WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &code, &n, 0);
        char b[4096]; while (WinHttpReadData(r, b, sizeof b, &n) && n) out.append(b, n);
    }
    else code = -(int)GetLastError();
    WinHttpCloseHandle(r); WinHttpCloseHandle(c); WinHttpCloseHandle(s); return code;
}
#else
#include <curl/curl.h>
#ifdef __vita__
#include <openssl/err.h>
extern "C" int g_r0Sems, g_r0SemFail, g_r0SslLocks;
#endif
#include <string.h>
#include <time.h>
#include <stdio.h>
static size_t Put(char* p, size_t a, size_t b, void* o) { ((S*)o)->append(p, a * b); return a * b; }
int GogHttp(const char* host, const char* verb, const S& path, const S& bearer, const S& session, const S& body, S& out)
{
    static bool up; if (!up) { up = true; curl_global_init(CURL_GLOBAL_DEFAULT); }
    out.clear(); CURL* c = curl_easy_init(); if (!c) return -1000; S url = S("https://") + host + path; curl_slist* h = 0;
    h = curl_slist_append(h, "Content-Type: application/json"); h = curl_slist_append(h, "Accept: application/json");
    if (!bearer.empty()) h = curl_slist_append(h, ("Authorization: Bearer " + bearer).c_str());
    if (!session.empty()) h = curl_slist_append(h, ("X-Session: " + session).c_str());
    curl_easy_setopt(c, CURLOPT_URL, url.c_str()); curl_easy_setopt(c, CURLOPT_HTTPHEADER, h); curl_easy_setopt(c, CURLOPT_USERAGENT, AGENT); curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 10L); curl_easy_setopt(c, CURLOPT_TIMEOUT, 20L); curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, Put); curl_easy_setopt(c, CURLOPT_WRITEDATA, &out);
    if (*verb == 'P') { curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)body.size()); curl_easy_setopt(c, CURLOPT_COPYPOSTFIELDS, body.c_str()); }
    if (GogTest) { curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 0L); curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 0L); }
#ifdef __vita__
    curl_easy_setopt(c, CURLOPT_CAINFO, "app0:cacert.pem");
#endif
    char why[CURL_ERROR_SIZE] = ""; curl_easy_setopt(c, CURLOPT_ERRORBUFFER, why);
#ifdef __vita__
    ERR_clear_error();
#endif
    const CURLcode rc = curl_easy_perform(c); long code = 0;
#ifdef __vita__
    { static int said; if (GogLog && (rc != CURLE_OK || !said++)) { char e[160] = "none", b[320]; const unsigned long n = ERR_peek_error(); if (n) ERR_error_string_n(n, e, sizeof e);
        snprintf(b, sizeof b, "web %d, ssl error %s, semaphores %d refused %d, ssl locks %d", (int)rc, e, g_r0Sems, g_r0SemFail, g_r0SslLocks); GogLog(b); } }
#endif
    if (rc != CURLE_OK && GogLog) { char b[CURL_ERROR_SIZE + 96]; const time_t t = time(0); char w[32] = ""; strftime(w, sizeof w, "%Y-%m-%d %H:%M", gmtime(&t)); snprintf(b, sizeof b, "%s not reached: %d %s (clock %s UTC)", host, (int)rc, why, w); GogLog(b); }
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
    curl_slist_free_all(h); curl_easy_cleanup(c); return rc == CURLE_OK ? (int)code : -(int)rc;
}
#endif
#ifdef __vita__
#include <errno.h>
#include <sys/socket.h>

extern "C" int __wrap_inet_pton(int af, const char* s, void* out)
{
    if (af != AF_INET) { if (af == AF_INET6) return 0; errno = EAFNOSUPPORT; return -1; }
    unsigned char b[4];
    for (int i = 0; i < 4; ++i)
    {
        int v = 0, n = 0; while (*s >= '0' && *s <= '9') { if (n && !v) return 0; v = v * 10 + (*s++ - '0'); if (++n > 3 || v > 255) return 0; }
        if (!n || (i < 3 ? *s++ != '.' : *s != 0)) return 0;
        b[i] = (unsigned char)v;
    }
    memcpy(out, b, 4); return 1;
}
#endif
