
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <psp2/io/stat.h>
#include <psp2/apputil.h>
#include <psp2/system_param.h>

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" void R0VitaPath(const char* in, char* out, unsigned n);
extern "C" int R0CiPath(const char* path, char* out, unsigned n);

#define R0_LANG_FILE "ux0:data/swbf2/r0_lang.txt"
enum { kLangN = 9 };
static const char* const kLang[kLangN] = { "english", "spanish", "italian", "french", "german", "japanese",
                                           "uk_english", "thai", "polish" };
static int s_old = 0;
static int s_choice = -2;
static int s_active = 0;
static int s_testSys = -1;

extern "C" void R0SetLangOld(int v) { s_old = v; Stage4Log("R0LANG token langold=%d", v); }
extern "C" void R0SetLangSys(int v) { s_testSys = v; }
extern "C" int R0LangOff(void) { return s_old; }
extern "C" const char* R0LangName(int i) { return i >= 0 && i < kLangN ? kLang[i] : 0; }
static int LangIndex(const char* s)
{
    for (int i = 0; i < kLangN; ++i) if (!strcmp(s, kLang[i])) return i;
    return -1;
}

extern "C" unsigned R0LangScan(const char* winPath)
{
    HANDLE h = CreateFileA(winPath, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return 0;
    unsigned mask = 0;
    DWORD got = 0;
    unsigned char hd[8];
    const DWORD size = GetFileSize(h, 0);
    DWORD o = 8;
    for (int guard = 0; guard < 4096 && o + 8 <= size; ++guard)
    {
        SetFilePointer(h, (LONG)o, 0, FILE_BEGIN);
        if (!ReadFile(h, hd, 8, &got, 0) || got != 8) break;
        unsigned len;
        memcpy(&len, hd + 4, 4);
        if (len > size - o - 8) break;
        if (!memcmp(hd, "Locl", 4) && len >= 12)
        {
            char nm[40] = "";
            if (ReadFile(h, hd, 8, &got, 0) && got == 8 && !memcmp(hd, "NAME", 4))
            {
                unsigned n;
                memcpy(&n, hd + 4, 4);
                if (n > sizeof(nm) - 1) n = sizeof(nm) - 1;
                if (ReadFile(h, nm, n, &got, 0)) { nm[got < sizeof(nm) ? got : sizeof(nm) - 1] = 0; }
                for (char* c = nm; *c; ++c) *c = (char)tolower((unsigned char)*c);
                const int i = LangIndex(nm);
                if (i >= 0) mask |= 1u << i;
            }
        }
        o = (o + 8 + len + 3) & ~3u;
    }
    CloseHandle(h);
    return mask;
}

extern "C" unsigned R0LangAvail(void)
{
    static unsigned s_mask = 0;
    static bool s_done = false;
    if (!s_done)
    {
        s_done = true;
        s_mask = R0LangScan("data\\_lvl_pc\\core.lvl") | 1u;
        Stage4Log("R0LANG text tables in core.lvl: mask 0x%x", s_mask);
    }
    return s_mask;
}

extern "C" int R0LangStored(void)
{
    if (s_choice == -2)
    {
        s_choice = -1;
        if (FILE* f = fopen(R0_LANG_FILE, "r"))
        {
            char line[64] = "", v[32] = "";
            while (fgets(line, sizeof line, f))
                if (sscanf(line, "language %31s", v) == 1) s_choice = LangIndex(v);
            fclose(f);
            Stage4Log("R0LANG stored \"%s\" = %d", v, s_choice);
        }
    }
    return s_choice;
}

extern "C" int R0LangChoice(void)
{
    if (s_old) return 0;
    const int c = R0LangStored();
    if (c <= 0) return 0;
    if (!(R0LangAvail() & (1u << c))) { Stage4Log("R0LANG %s has no text in core.lvl: English", kLang[c]); return 0; }
    return c;
}
extern "C" int R0LangGetActive(void) { return s_active; }
extern "C" void R0LangActive(int id) { s_active = id; Stage4Log("R0LANG language %d %s", id, R0LangName(id) ? R0LangName(id) : "?"); }

extern "C" int R0WriteInPlace(const char* path, const char* text, unsigned size);
extern "C" int R0LangStore(int id)
{
    if (id < 0 || id >= kLangN || !(R0LangAvail() & (1u << id))) return 0;
    s_choice = id;
    int ok = 0;
    char line[64];
    snprintf(line, sizeof(line), "language %s\n", kLang[id]);
    ok = R0WriteInPlace(R0_LANG_FILE, line, 64) == 64;
    Stage4Log("R0LANG choose %s saved=%d", kLang[id], ok);
    return 1;
}

extern "C" int R0LangSystem(void)
{
    if (s_testSys >= 0) return s_testSys;
    static int s_sys = -2;
    if (s_sys != -2) return s_sys;
    s_sys = -1;
    SceAppUtilInitParam ip;
    SceAppUtilBootParam bp;
    memset(&ip, 0, sizeof ip);
    memset(&bp, 0, sizeof bp);
    sceAppUtilInit(&ip, &bp);
    int v = -1;
    const int rc = sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &v);
    if (rc >= 0)
        switch (v)
        {
        case SCE_SYSTEM_PARAM_LANG_ENGLISH_US: s_sys = 0; break;
        case SCE_SYSTEM_PARAM_LANG_ENGLISH_GB: s_sys = 6; break;
        case SCE_SYSTEM_PARAM_LANG_SPANISH: s_sys = 1; break;
        case SCE_SYSTEM_PARAM_LANG_ITALIAN: s_sys = 2; break;
        case SCE_SYSTEM_PARAM_LANG_FRENCH: s_sys = 3; break;
        case SCE_SYSTEM_PARAM_LANG_GERMAN: s_sys = 4; break;
        }
    Stage4Log("R0LANG system language rc=0x%x value %d -> %d", rc, v, s_sys);
    return s_sys;
}

static bool Exists(char* path, size_t n)
{
    SceIoStat st;
    if (sceIoGetstat(path, &st) >= 0) return true;
    char fixed[512];
    if (R0CiPath(path, fixed, sizeof fixed) && sceIoGetstat(fixed, &st) >= 0)
    {
        snprintf(path, n, "%s", fixed);
        return true;
    }
    return false;
}

extern "C" void R0LangPath(char* path, unsigned n)
{
    if (s_old || s_active == 0) return;
    static const char kRoot[] = "ux0:data/swbf2/GameData/data/_lvl_pc/";
    const size_t r = sizeof(kRoot) - 1;
    if (strncasecmp(path, kRoot, r)) return;
    char* rest = path + r;
    if (!strncasecmp(rest, "sound/", 6))
    {
        const char* dir = s_active == 3 ? "fr" : s_active == 4 ? "de" : 0;
        const char* file = rest + 6;
        const size_t fl = strlen(file);
        if (!dir || strchr(file, '/') || fl < 5 || strcasecmp(file + fl - 4, ".lvl")) return;
        char q[512];
        snprintf(q, sizeof q, "%.*s%s/%s", (int)(file - path), path, dir, file);
        if (Exists(q, sizeof q)) { Stage4Log("R0LANG voice %s", q); snprintf(path, n, "%s", q); }
    }
    else if (!strncasecmp(rest, "movies/", 7))
    {
        char* file = rest + 7;
        const size_t fl = strlen(file);
        if (fl < 7 || strcasecmp(file + fl - 4, ".mvs")) return;
        char* tail = file + fl - 6;
        if (strncasecmp(tail, "fr", 2) && strncasecmp(tail, "gr", 2) && strncasecmp(tail, "it", 2) && strncasecmp(tail, "sp", 2)) return;
        char q[512];
        snprintf(q, sizeof q, "%s", path);
        if (Exists(q, sizeof q)) { snprintf(path, n, "%s", q); return; }
        snprintf(q, sizeof q, "%.*s.mvs", (int)(tail - path), path);
        if (Exists(q, sizeof q)) { Stage4Log("R0LANG no %s: %s", path, q); snprintf(path, n, "%s", q); }
    }
}

extern "C" unsigned R0LangVoices(void)
{
    unsigned m = 1u | (1u << 6);
    char fr[] = "ux0:data/swbf2/GameData/data/_lvl_pc/sound/fr/global.lvl", de[] = "ux0:data/swbf2/GameData/data/_lvl_pc/sound/de/global.lvl";
    static int s_fr = -1, s_de = -1;
    if (s_fr < 0) { s_fr = Exists(fr, sizeof fr); s_de = Exists(de, sizeof de); }
    if (s_fr) m |= 1u << 3;
    if (s_de) m |= 1u << 4;
    return m;
}
