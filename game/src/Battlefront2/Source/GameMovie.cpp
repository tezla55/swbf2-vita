extern "C" {
void Stage2Log(const char* fmt, ...);
double Stage2NowMs(void);
void Stage4Boot(const char* stage, int line);
}
#include "GameMovie.h"

extern "C" {
int R0IgMovieOn(void);
extern unsigned g_r0MovieSerial;
extern int g_r0MovieFill;
int R0MovieOpen(const char* path, const char* name);
int R0MovieIsPlaying(void);
void R0MovieClose(void);
void R0MovieDraw(void);
float R0MovieTime(void);
int R0MovieOpenBg(const char* path, const char* name);
int R0MovieShown(void);
void R0MoviePrepare(const char* path, const char* name, int soon);
int R0MovieTakeNext(void);
double R0MovieRemaining(void);
void R0VitaPath(const char* in, char* out, unsigned n);
void R0CallTraceStop(void);
unsigned char* R0TgaLoadSmall(const char* path, int maxW, int maxH, int* pw, int* ph);
int R0BgJobStart(void (*job)(void));
void R0BgJobWait(void);
extern int g_r0MovieBg;
}
extern bool g_InGameMoviePlayerUpdateEnable;
static bool s_r0Ig = false;

extern int g_InGameMoviePlayerState;
extern int g_InGameMoviePlayerFrame;
extern unsigned __int64 g_InGameMovieStartTime;
static char s_r0CrawlFile[128];
static bool s_r0Crawl = false;
static unsigned s_r0CrawlFrames = 0;
static double s_r0CrawlStartMs = 0.0;
static bool R0CrawlOld()
{
    static int s_old = -1;
    if (s_old < 0)
    {
        FILE* f = fopen("ux0:data/swbf2/crawlold.txt", "rb");
        if (f) fclose(f);
        s_old = f ? 1 : 0;
        Stage2Log("R0CRAWL campaign crawl through the port movie player: %s", s_old ? "OFF (crawlold.txt)" : "on");
    }
    return s_old != 0;
}
static bool R0IsCrawlFile(const char* p)
{
    for (; p && *p; ++p)
        if (_strnicmp(p, "crawl", 5) == 0) return true;
    return false;
}

static bool R0ShellClipsOld()
{
    static int s_old = -1;
    if (s_old < 0)
    {
        FILE* f = fopen("ux0:data/swbf2/shellclipsold.txt", "rb");
        if (f) fclose(f);
        s_old = f ? 1 : 0;
        Stage2Log("R0SHELLCLIP planet clips and Space Overview: %s", s_old ? "OFF (shellclipsold.txt)" : "on");
    }
    return s_old != 0;
}
static bool R0IsShellClipFile(const char* p)
{
    for (; p && *p; ++p)
        if (_strnicmp(p, "shell", 5) == 0 || _strnicmp(p, "training", 8) == 0) return true;
    return false;
}

static const char* R0ShellClip(const char* pszName)
{
    if (!pszName) return 0;
    if (_strnicmp(pszName, "crawl", 5) == 0) return pszName;
    if (R0ShellClipsOld()) return 0;
    if (_stricmp(pszName, "training") == 0) return "training1";
    const size_t uiLen = strlen(pszName);
    return uiLen > 5 && _stricmp(pszName + uiLen - 5, "tran1") == 0 ? pszName : 0;
}

#include <math.h>
#include <string.h>
#include <stdio.h>

#include "RedEngineFL/Memory/RedMemory.h"
#include "RedEngineFL/movie/RedMovie.h"
#include "RedEngineFL/Interface/RedFont.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Util/RedLocalizeDB.h"
#include "SoundFL/source/sndbus.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "GameMemory.h"
#include "LoadUtil.h"
#include "GameState.h"
#include "CameraManager.h"
#include "Character.h"
#include "HUDManager.h"
#include "Battlefront2/Platform/Pc/pcSpawnDisplay.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "RedEngineFL/Interface/RedInterfaceScreen.h"
#include "SoundFL/source/sndqueue.h"
#include "GameSoundEngine.h"
#include "PebbleFL/Common/PblTime.h"

#include "PebbleFL/Common/PblMath.h"
#include "RedEngineFL/Interface/Red3DModelElement.h"
#include "RedEngineFL/Interface/RedBitmapElement.h"
#include "RedEngineFL/Interface/RedBorderElement.h"
#include "RedEngineFL/Interface/RedHotSpot.h"
#include "RedEngineFL/Interface/RedIFScreen.h"
#include "FLJoystick.h"
#include "RedEngineFL/input/RedKeyboard.h"

static const float g_MovieStopDelayTime = 2.0f;

#define R0_MENUBG_FILE "ux0:data/swbf2/r0_menubg.txt"
#define R0_CONSOLE_DIR "ux0:data/swbf2/console_files/"
enum { R0_BG_STILL = 0, R0_BG_PC = 1, R0_BG_CONSOLE = 2 };
static int s_r0BgMode = -1;
static bool s_r0Bg = false;
static bool s_r0BgSeen = false;
static bool s_r0BgHold = false;
static bool s_r0BgPrep = false;
static bool s_r0ShellOpen = false;
static char s_r0BgWant[32];
static int s_r0BgWarm = 0;
static double s_r0BgWarmMs = 0.0, s_r0BgLastMs = 0.0, s_r0BgStartMs = 0.0;
static unsigned s_r0BgClips = 0;

static const char* const s_r0ConsoleMain[] = { "shell_main1", "shell_main2" };
static const char* const s_r0ConsoleSub[] = { "shell_suball1", "shell_suball2", "shell_subimp1", "shell_subimp2",
                                              "shell_subrep1", "shell_subrep2", "shell_subcis1", "shell_subcis2" };
static bool R0ConsoleClip(const char* pszClip)
{
    char szPath[128];
    snprintf(szPath, sizeof(szPath), R0_CONSOLE_DIR "%s.bik", pszClip);
    FILE* f = fopen(szPath, "rb");
    if (!f) return false;
    char hd[4] = "";
    const bool bOk = fread(hd, 1, 4, f) == 4 && memcmp(hd, "BIK", 3) == 0;
    fclose(f);
    if (!bOk) Stage2Log("R0MENUBG %s is not a Bink 1 file (%.3s), not used", szPath, hd);
    return bOk;
}

static const char* const s_r0ConsoleInstant[] = { "iface_instant_action_wide", "iface_instant_action" };
static const char* R0ConsoleInstantFile()
{
    static char s_path[128];
    static int s_have = -1;
    for (int i = 0; s_have < 0 && i < 2; ++i)
    {
        snprintf(s_path, sizeof(s_path), R0_CONSOLE_DIR "%s.tga", s_r0ConsoleInstant[i]);
        FILE* f = fopen(s_path, "rb");
        if (f) { fclose(f); s_have = 1; }
    }
    if (s_have < 0) s_have = 0;
    return s_have ? s_path : 0;
}
static bool R0ConsoleHere()
{
    static int s_have = -1;
    if (s_have < 0)
    {
        s_have = 0;
        for (const char* c : s_r0ConsoleMain) s_have += R0ConsoleClip(c) ? 1 : 0;
        for (const char* c : s_r0ConsoleSub) s_have += R0ConsoleClip(c) ? 1 : 0;
        const char* pszInstant = R0ConsoleInstantFile();
        Stage2Log("R0MENUBG console files: %d of 10 movies, Instant Action picture %s", s_have, pszInstant ? pszInstant : "none");
        s_have += pszInstant ? 1 : 0;
    }
    return s_have > 0;
}
extern "C" int R0MenuBgConsole(void) { return R0ConsoleHere() ? 1 : 0; }
extern "C" int R0MenuBgGet(void)
{
    if (s_r0BgMode < 0)
    {
        s_r0BgMode = R0_BG_STILL;
        int v = 0;
        FILE* f = fopen(R0_MENUBG_FILE, "r");
        if (f)
        {
            if (fscanf(f, "menubg %d", &v) == 1 && v >= R0_BG_STILL && v <= R0_BG_CONSOLE) s_r0BgMode = v;
            fclose(f);
        }
        Stage2Log("R0MENUBG %s: %d", f ? "loaded" : "default", s_r0BgMode);
    }

    return s_r0BgMode == R0_BG_CONSOLE && !R0ConsoleHere() ? R0_BG_STILL : s_r0BgMode;
}

struct R0BgList { const char* file; char clip[40][16]; int n, pos; };
static R0BgList s_r0PcList, s_r0MainList, s_r0SubList2;
static void R0ListShuffle(R0BgList& l)
{
    for (int k = l.n - 1; k > 0; --k)
    {
        const int j = rand() % (k + 1);
        char t[16]; memcpy(t, l.clip[k], 16); memcpy(l.clip[k], l.clip[j], 16); memcpy(l.clip[j], t, 16);
    }
    l.pos = 0;
}
static void R0ListAdd(R0BgList& l, const char* pszClip) { if (l.n < 40) snprintf(l.clip[l.n++], 16, "%s", pszClip); }

static bool R0HasScenes(const char* pszFile)
{
    char szFull[260], szVita[300];
    LoadUtil::MakeFullName(pszFile, LoadUtil::FILE_TYPE_NONE, szFull, 128, false);
    R0VitaPath(szFull, szVita, sizeof(szVita));
    unsigned int dir[512];
    FILE* f = fopen(szVita, "rb");
    if (!f) return false;
    const int n = (int)fread(dir, 4, 512, f);
    fclose(f);
    for (int i = 0; i < n; ++i) if (dir[i] == 0xbac76daau) return true;
    return false;
}
static R0BgList& R0BgCurrentList()
{
    if (R0MenuBgGet() == R0_BG_CONSOLE)
    {
        if (!s_r0MainList.n && !s_r0SubList2.n)
        {
            for (const char* c : s_r0ConsoleMain) if (R0ConsoleClip(c)) R0ListAdd(s_r0MainList, c);
            for (const char* c : s_r0ConsoleSub) if (R0ConsoleClip(c)) R0ListAdd(s_r0SubList2, c);
            R0ListShuffle(s_r0MainList); R0ListShuffle(s_r0SubList2);
        }
        const bool bMain = _stricmp(s_r0BgWant, "shell_main") == 0;
        R0BgList& l = bMain ? s_r0MainList : s_r0SubList2;
        return l.n ? l : bMain ? s_r0SubList2 : s_r0MainList;
    }
    R0BgList& l = s_r0PcList;
    if (!l.n)
    {

        l.file = R0HasScenes("movies\\shelluk.mvs") ? "movies\\shelluk.mvs" : "movies\\shell.mvs";
        if (R0HasScenes(l.file))
        {
            static const char* const kClips[] = { "gcwinall1", "gcwincis1", "gcwinimp1", "gcwinrep1" };
            static const unsigned kScenes[] = {
                0xbac76daau, 0xf1c1532cu, 0xc00a9f2du, 0xee3ec9f9u, 0xafefaf99u, 0x02950238u, 0x4f3a1981u, 0x55ab8611u,
                0x20579dcbu, 0xd9503729u, 0x839573d5u, 0x36f9d9ceu, 0xe8b7dcc7u, 0xa62393d8u, 0xb7b223fdu, 0x6d770b22u,
                0xeb3f9b96u };
            for (const char* c : kClips) R0ListAdd(l, c);
            for (unsigned h : kScenes) { char t[16]; snprintf(t, sizeof(t), "#%08x", h); R0ListAdd(l, t); }
        }
        else
        {

            l.file = "movies\\ingame.mvs";
            static const char* const kMaps[] = { "cor", "dea", "fel", "geo", "hot", "kam", "kas", "mus", "myg",
                                                 "nab", "pol", "sb1", "sb2", "sb3", "sb4", "tan", "uta", "yav" };
            for (const char* m : kMaps)
                for (int k = 1; k <= 2; ++k) { char t[16]; snprintf(t, sizeof(t), "%smon0%d", m, k); R0ListAdd(l, t); }
        }
        srand((unsigned)Stage2NowMs());
        R0ListShuffle(l);
        Stage2Log("R0MENUBG PC list: %s, %d clips", l.file, l.n);
    }
    return l;
}
static const char* R0BgNextClip(char* pszPath, size_t uiSize)
{
    R0BgList& l = R0BgCurrentList();
    if (!l.n) return 0;
    if (l.pos >= l.n) R0ListShuffle(l);
    const char* pszClip = l.clip[l.pos++];
    if (l.file)
    {
        char szFull[260];
        LoadUtil::MakeFullName(l.file, LoadUtil::FILE_TYPE_NONE, szFull, 128, false);
        snprintf(pszPath, uiSize, "%s", szFull);
    }
    else snprintf(pszPath, uiSize, R0_CONSOLE_DIR "%s.bik", pszClip);
    return pszClip;
}
static R0BgList* s_r0BgOn = 0;
static R0BgList* s_r0BgPrepFrom = 0;
static bool R0BgOpenNext()
{
    char szPath[300];
    s_r0BgPrep = false;
    for (int tries = R0BgCurrentList().n; tries > 0; --tries)
    {
        const char* pszClip = R0BgNextClip(szPath, sizeof(szPath));
        if (pszClip && R0MovieOpenBg(szPath, pszClip)) { s_r0BgOn = &R0BgCurrentList(); return true; }
        Stage2Log("R0MENUBG clip %s failed to open", pszClip ? pszClip : "?");
    }
    return false;
}
static void R0BgStop(const char* why)
{
    if (!s_r0Bg) return;
    Stage2Log("R0MENUBG stop (%s) clips=%u secs=%.1f", why, s_r0BgClips, (Stage2NowMs() - s_r0BgStartMs) / 1000.0);
    s_r0Bg = s_r0BgSeen = false;
    g_r0MovieBg = 0;
    if (s_r0Ig) R0MovieClose();
    s_r0Ig = false;
}
static void R0ConsolePicturesPrepare();
static void R0BgStart()
{
    if (s_r0ShellOpen) R0ConsolePicturesPrepare();
    if (s_r0Bg || s_r0Crawl || s_r0Ig || g_InGameMoviePlayerUpdateEnable || g_InGameMoviePlayerState != 0) return;
    if (GameMovie::sUseMovies || !R0IgMovieOn() || !s_r0ShellOpen || !s_r0BgWant[0] || R0MenuBgGet() == R0_BG_STILL) return;
    R0CallTraceStop();
    s_r0BgSeen = s_r0BgHold = false;
    s_r0BgWarm = 0;
    s_r0BgClips = 1;
    s_r0BgWarmMs = s_r0BgStartMs = Stage2NowMs();
    s_r0Ig = s_r0Bg = R0BgOpenNext();
    g_r0MovieBg = s_r0Bg ? 1 : 0;
    if (s_r0Bg)
    {
        ++g_r0MovieSerial;
        g_r0MovieFill = 1;
    }
    Stage2Log("R0MENUBG start mode=%d menu=%s -> %d", R0MenuBgGet(), s_r0BgWant, (int)s_r0Bg);
}
extern "C" void R0MenuBgSet(int iMode)
{
    if (iMode < R0_BG_STILL || iMode > R0_BG_CONSOLE || (iMode == R0_BG_CONSOLE && !R0ConsoleHere())) iMode = R0_BG_STILL;
    if (iMode == R0MenuBgGet() && iMode == s_r0BgMode) return;
    s_r0BgMode = iMode;
    int ok = 0;
    if (FILE* f = fopen(R0_MENUBG_FILE, "w"))
    {
        ok = fprintf(f, "menubg %d\n", iMode) > 0;
        if (fclose(f) != 0) ok = 0;
    }
    Stage2Log("R0MENUBG set %d saved=%d", iMode, ok);
    R0BgStop("setting changed");
    s_r0BgHold = false;
    if (!s_r0BgWant[0]) strcpy(s_r0BgWant, "shell_sub_left");
    R0BgStart();
}

struct R0Fit
{
    const unsigned char* px; int w, h;
    void At(float x, float y, float* o) const
    {
        x = x * w / 960.0f - 0.5f; y = y * h / 544.0f - 0.5f;
        x = x < 0.0f ? 0.0f : x > w - 1.001f ? w - 1.001f : x;
        y = y < 0.0f ? 0.0f : y > h - 1.001f ? h - 1.001f : y;
        const int a = (int)x, b = (int)y;
        const float s = x - a, t = y - b;
        const unsigned char* p = px + (b * w + a) * 4;
        const unsigned char* q = p + w * 4;
        for (int c = 0; c < 3; ++c) o[c] = (p[c] * (1 - s) + p[c + 4] * s) * (1 - t) + (q[c] * (1 - s) + q[c + 4] * s) * t;
    }
};
static float R0FitLine(float v, const float* to, const float* from, int n)
{
    if (v <= to[0]) return from[0] + (v - to[0]);
    for (int i = 0; i < n - 1; ++i)
        if (v < to[i + 1]) return from[i] + (v - to[i]) * (from[i + 1] - from[i]) / (to[i + 1] - to[i]);
    return from[n - 1] + (v - to[n - 1]);
}
static float R0FitRamp(float f) { return f <= 0.0f ? 0.0f : f >= 1.0f ? 1.0f : f * f * (3.0f - 2.0f * f); }
static float R0FitMin(float a, float b) { return a < b ? a : b; }
static void R0FitMix(float* o, const float* c, float a) { for (int i = 0; i < 3; ++i) o[i] += (c[i] - o[i]) * a; }

static void R0InstantFit(unsigned char* px, int w, int h)
{
    unsigned char* old = (unsigned char*)malloc(w * h * 4);
    if (!old) return;
    memcpy(old, px, w * h * 4);
    const R0Fit f = { old, w, h };
    static const float s_xTo[] = { 40, 208 }, s_xFrom[] = { 170, 287 };
    static const float s_yTo[] = { 73, 104, 112, 386 }, s_yFrom[] = { 28, 69, 81, 376 };
    static const float s_bTo[] = { 40, 916 }, s_bFrom[] = { 170, 786 };
    static const float s_cTo[] = { 386, 468 }, s_cFrom[] = { 376, 515 };
    static const float s_keep[4][4] = { { 415, 77, 547, 116 }, { 406, 123, 553, 331 }, { 405, 344, 426, 374 }, { 535, 344, 555, 374 } };
    const float m = 10.0f;
    for (int j = 0; j < h; ++j)
    {
        for (int i = 0; i < w; ++i)
        {
            const float x = (i + 0.5f) * 960.0f / w, y = (j + 0.5f) * 544.0f / h;
            float o[3], c[3];

            float u = fmodf(x, 300.0f);
            f.At(u < 150.0f ? u : 300.0f - u, y, o);
            u = fmodf(960.0f - x, 300.0f);
            f.At(960.0f - (u < 150.0f ? u : 300.0f - u), y, c);
            R0FitMix(o, c, R0FitRamp((x - 420.0f) / 120.0f));
            if (y < 386.0f)
            {
                const bool bRight = x > 478.0f;
                float d = bRight ? 956.0f - x : x;
                if (d > 208.0f) d = 416.0f - d;
                const float a = R0FitMin((d - 40.0f + m) / m, (y - 73.0f + m) / m);
                if (a > 0.0f)
                {
                    const float sx = R0FitLine(d, s_xTo, s_xFrom, 2);
                    f.At(bRight ? 956.0f - sx : sx, R0FitLine(y, s_yTo, s_yFrom, 4), c);
                    R0FitMix(o, c, R0FitRamp(a));
                }
                for (int k = 0; k < 4; ++k)
                {
                    const float* r = s_keep[k];
                    const float b = R0FitMin(R0FitMin(x - r[0], r[2] - x), R0FitMin(y - r[1], r[3] - y)) / 2.0f;
                    if (b <= 0.0f) continue;
                    f.At(x, y, c);

                    R0FitMix(o, c, R0FitRamp(b) * (k < 2 ? 1.0f : R0FitRamp((c[2] - c[0] - 12.0f) / 30.0f)));
                }
            }
            else
            {
                const float a = R0FitMin(R0FitMin((x - 40.0f + m) / m, (916.0f + m - x) / m), (468.0f + m - y) / m);
                if (a > 0.0f)
                {
                    f.At(R0FitLine(x, s_bTo, s_bFrom, 2), R0FitLine(y, s_cTo, s_cFrom, 2), c);
                    R0FitMix(o, c, R0FitRamp(a));
                }
            }
            for (int k = 0; k < 3; ++k) px[(j * w + i) * 4 + k] = (unsigned char)(o[k] + 0.5f);
        }
    }
    free(old);
}
// Pictures of the console menus, from console_files. A background job loads them when the menu opens; the first
// screen that needs one waits for the job and makes the texture. They go when the menu closes.
struct R0ConsolePicture
{
    const char* pszTexture;
    const char* pszFile;
    unsigned char* pPixels;
    int iWidth, iHeight;
    float fMs;
    bool bAhead;  // given to the background job, pixels not used yet
    bool bTried;  // no second try until the menu opens again
    bool bReady;
};
static R0ConsolePicture s_r0Instant = { "iface_instant_action" };
// The PC shell.lvl has another picture with this file's name, so the texture gets its own.
static R0ConsolePicture s_r0Online = { "r0_online_bg", R0_CONSOLE_DIR "iface_bgmeta_space.tga" };

static void R0PictureLoad(R0ConsolePicture& pic)
{
    const double fStart = Stage2NowMs();
    pic.pPixels = R0TgaLoadSmall(pic.pszFile, 1024, 512, &pic.iWidth, &pic.iHeight);
    if (pic.pPixels && strstr(pic.pszFile, "_wide")) R0InstantFit(pic.pPixels, pic.iWidth, pic.iHeight);
    pic.fMs = (float)(Stage2NowMs() - fStart);
}
static void R0PicturesJob()
{
    if (s_r0Instant.bAhead) R0PictureLoad(s_r0Instant);
    if (s_r0Online.bAhead) R0PictureLoad(s_r0Online);
}
static void R0ConsolePicturesPrepare()
{
    if (R0MenuBgGet() != R0_BG_CONSOLE || s_r0Instant.bAhead || s_r0Online.bAhead) return;
    s_r0Instant.pszFile = R0ConsoleInstantFile();
    s_r0Instant.bAhead = !s_r0Instant.bTried && s_r0Instant.pszFile;
    s_r0Online.bAhead = !s_r0Online.bTried;
    if ((s_r0Instant.bAhead || s_r0Online.bAhead) && !R0BgJobStart(R0PicturesJob)) s_r0Instant.bAhead = s_r0Online.bAhead = false;
}
static bool R0PictureTexture(const R0ConsolePicture& pic)
{
    const int iOldHeap = RedSetCurrentHeap(GameMemory::RunTimeHeap);
    RedTexture* pTex = new RedTexture(pic.iWidth, pic.iHeight, D3DFMT_A8R8G8B8, 1, 0, D3DPOOL_MANAGED, PblHash(pic.pszTexture));
    RedSetCurrentHeap(iOldHeap);
    IDirect3DTexture9* pD3d = pTex ? (IDirect3DTexture9*)pTex->m_pTexture : 0;
    D3DLOCKED_RECT lr;
    if (!pD3d || pD3d->LockRect(0, &lr, 0, 0) != D3D_OK)
    {
        delete pTex;
        return false;
    }
    const int iRow = pic.iWidth * 4;
    for (int y = 0; y < pic.iHeight; ++y) memcpy((unsigned char*)lr.pBits + y * lr.Pitch, pic.pPixels + y * iRow, iRow);
    pD3d->UnlockRect(0);
    return true;
}
static bool R0PictureReady(R0ConsolePicture& pic)
{
    if (R0MenuBgGet() != R0_BG_CONSOLE) return false;
    if (pic.bTried) return pic.bReady;
    pic.bTried = true;
    const double fStart = Stage2NowMs();
    const bool bAhead = pic.bAhead;
    R0BgJobWait();
    pic.bAhead = false;
    if (!bAhead && pic.pszFile) R0PictureLoad(pic);
    if (!pic.pPixels) return false;
    pic.bReady = R0PictureTexture(pic);
    free(pic.pPixels);
    pic.pPixels = 0;
    Stage2Log("R0MENUBG picture %s %s %dx%d: made %s in %.0f ms, the menu waited %.0f ms", pic.pszTexture, pic.bReady ? "ready" : "FAILED",
              pic.iWidth, pic.iHeight, bAhead ? "ahead" : "now", pic.fMs, Stage2NowMs() - fStart);
    return pic.bReady;
}
bool R0ConsoleInstantReady()
{
    if (!s_r0Instant.pszFile) s_r0Instant.pszFile = R0ConsoleInstantFile();
    return R0PictureReady(s_r0Instant);
}
bool R0ConsoleOnlineReady() { return R0PictureReady(s_r0Online); }
static void R0PictureFree(R0ConsolePicture& pic)
{
    free(pic.pPixels);
    pic.pPixels = 0;
    if (pic.bReady) RedTexture::Remove(PblHash(pic.pszTexture));
    pic.bAhead = pic.bTried = pic.bReady = false;
}
static void R0ConsolePicturesFree()
{
    R0BgJobWait();
    R0PictureFree(s_r0Instant);
    R0PictureFree(s_r0Online);
}

bool R0MenuBgActive() { return s_r0Bg || s_r0BgHold; }
bool R0MenuBgHeld() { return s_r0BgHold; }

bool R0MenuBgVisible() { return s_r0Bg || s_r0BgHold; }
static void R0BgRender()
{
    if (s_r0BgHold) { R0MovieDraw(); return; }
    const double now = Stage2NowMs();
    if (!s_r0BgSeen && s_r0BgWarm < 15)
    {

        s_r0BgWarm = now - s_r0BgLastMs < 45.0 ? s_r0BgWarm + 1 : 0;
        s_r0BgLastMs = now;
        if (s_r0BgWarm < 15 && now - s_r0BgWarmMs < 8000.0) return;
        s_r0BgWarm = 15;
        Stage2Log("R0MENUBG menu steady after %.1f s, movie starts", (now - s_r0BgWarmMs) / 1000.0);
    }

    R0BgList* pWant = &R0BgCurrentList();
    const bool bChange = s_r0BgSeen && pWant->n && pWant != s_r0BgOn;
    const bool bOpen = s_r0BgSeen && (bChange || R0MovieRemaining() < 4.0);
    if (bOpen && s_r0BgPrep && s_r0BgPrepFrom != pWant) s_r0BgPrep = false;
    if (!s_r0BgPrep && bOpen)
    {

        char szPath[300];
        const char* pszClip = R0BgNextClip(szPath, sizeof(szPath));
        if (pszClip) R0MoviePrepare(szPath, pszClip, bChange);
        s_r0BgPrep = pszClip != 0;
        s_r0BgPrepFrom = pWant;
        if (bChange) Stage2Log("R0MENUBG menu %s: changing to %s", s_r0BgWant, pszClip ? pszClip : "?");
    }
    if (bChange || !R0MovieIsPlaying())
    {
        const int iTaken = s_r0BgPrep ? R0MovieTakeNext() : -1;
        if (iTaken == 0) { R0MovieDraw(); return; }
        s_r0BgPrep = false;
        if (iTaken > 0) s_r0BgOn = s_r0BgPrepFrom;
        if (iTaken < 0 && !R0BgOpenNext()) { R0BgStop("no clip opens"); return; }
        ++s_r0BgClips;
    }
    if (!s_r0BgSeen && R0MovieShown() > 0) s_r0BgSeen = true;
    R0MovieDraw();
}

static RedScreenGroupElement* s_r0SubGroup = 0;
static RedTextElement* s_r0SubText = 0;
static const RedMovie::SegmentSubtitles* s_r0SubList = 0;
static const RedMovie::Subtitle* s_r0SubCur = 0;
static unsigned s_r0SubShown = 0;

bool GameMovie::R0SubtitlesOn()
{
    static int s_on = -1;
    if (s_on < 0)
    {
        FILE* f = fopen("ux0:data/swbf2/moviesubsold.txt", "rb");
        if (f) fclose(f);
        s_on = f ? 0 : 1;
        Stage2Log("R0SUBT movie subtitles in the port movie player: %s", s_on ? "on" : "OFF (moviesubsold.txt)");
    }
    return s_on != 0;
}

static void R0SubEnd()
{
    if (s_r0SubGroup)
    {
        Stage2Log("R0SUBT end: %u lines shown", s_r0SubShown);
        s_r0SubGroup->Enable(false);
        const int iOldHeap = RedSetCurrentHeap(GameMemory::RunTimeHeap);
        delete s_r0SubText;
        delete s_r0SubGroup;
        RedSetCurrentHeap(iOldHeap);
    }
    s_r0SubText = 0;
    s_r0SubGroup = 0;
    s_r0SubList = 0;
    s_r0SubCur = 0;
    s_r0SubShown = 0;
}

int g_r0SubTest = 0;
static void R0SubBegin(const char* pszName)
{
    R0SubEnd();
    if (g_r0SubTest) RedMovie::sSubtitlesEnabled = true;
    if (!GameMovie::R0SubtitlesOn()) return;
    s_r0SubList = RedMovie::SegmentSubtitles::FindBySegmentID(PblHash(pszName));
    Stage2Log("R0SUBT clip=%s lines=%u option=%d language=%s", pszName, s_r0SubList ? s_r0SubList->mNumSubtitles : 0,
              (int)RedMovie::sSubtitlesEnabled, RedLocalizeDB::GetLanguageStr());
    if (!s_r0SubList || !RedMovie::sSubtitlesEnabled)
    {
        s_r0SubList = 0;
        return;
    }

    const int iOldHeap = RedSetCurrentHeap(GameMemory::RunTimeHeap);
    s_r0SubGroup = new RedScreenGroupElement;
    s_r0SubText = new RedTextElement;
    RedSetCurrentHeap(iOldHeap);
    if (!s_r0SubGroup || !s_r0SubText)
    {
        R0SubEnd();
        return;
    }

    s_r0SubGroup->SetScreenRelativePos(RedInterfaceScreen::LEFT, RedInterfaceScreen::TOP);
    s_r0SubGroup->SetUseSafezone(false);
    RedInterfaceScreen::s_screenFull.AddElement(s_r0SubGroup);
    s_r0SubGroup->AddElement(s_r0SubText);

    s_r0SubGroup->SetUsePerspectiveHack(false);
    const RedFont* pFont = RedFont::Find(s_r0SubList->GetFontID());
    if (!pFont) pFont = RedFont::Find(RedFont::GAMEFONT_TINY);
    float fScale = 1.0f;
    FILE* fSmall = fopen("ux0:data/swbf2/moviesubsizeold.txt", "rb");
    if (fSmall) fclose(fSmall);
    if (!fSmall && pFont && pFont->m_uiHeight)
    {

        const float fHeight = pFont->m_uiHeight * 1.4f;
        const RedFont* pMedium = RedFont::Find("gamefont_medium");
        if (pMedium && pMedium->m_uiHeight) pFont = pMedium;
        fScale = fHeight / pFont->m_uiHeight;
        Stage2Log("R0SUBT text height %.1f, font height %u, scale %.2f", fHeight, (unsigned)pFont->m_uiHeight, fScale);
    }
    s_r0SubText->SetFont(pFont);
    s_r0SubText->SetTextScale(fScale, fScale);
    s_r0SubText->SetColor(s_r0SubList->GetColor());
    float fLeft, fTop, fRight, fBottom;
    RedInterfaceScreen::s_screenFull.GetSafeArea(fLeft, fTop, fRight, fBottom);
    s_r0SubText->SetPosition(fLeft > 0.0f ? fLeft : 0.0f, fTop > 0.0f ? fTop : 0.0f);
    s_r0SubText->SetTextAlign(RedTextElement::TEXT_HALIGN_CENTER, RedTextElement::TEXT_VALIGN_BOTTOM);
    s_r0SubText->SetTextBox((unsigned int)(fRight - fLeft), (unsigned int)(fBottom - fTop));
    s_r0SubText->Enable(true);
    s_r0SubGroup->Enable(false);
}

static void R0SubUpdate()
{
    if (!s_r0SubGroup) return;
    const float fTime = R0MovieTime();
    const RedMovie::Subtitle* pSub = fTime >= 0.0f ? s_r0SubList->GetSubtitle(fTime) : 0;
    if (pSub == s_r0SubCur) return;
    s_r0SubCur = pSub;
    const unsigned short* pText = pSub ? RedLocalizeDB::Find(pSub->mStringID, true) : 0;
    if (pText)
    {
        s_r0SubText->SetText(pText, true);
        ++s_r0SubShown;
        float fX0, fY0, fX1, fY1;
        fX0 = fY0 = fX1 = fY1 = 0.0f;
        if (s_r0SubText->GetFont()) s_r0SubText->GetRect(fX0, fY0, fX1, fY1);
        Stage2Log("R0SUBT t=%.2f line %08x at %.0f,%.0f-%.0f,%.0f in its box, screen %ux%u", fTime, pSub->mStringID, fX0, fY0, fX1, fY1,
                  RedInterfaceScreen::GetScreenWidth(), RedInterfaceScreen::GetScreenHeight());
    }
    else if (pSub)
    {
        Stage2Log("R0SUBT t=%.2f no text for %08x", fTime, pSub->mStringID);
    }
    s_r0SubGroup->Enable(pText != 0);
}

unsigned __int64 g_InGameMovieStartTime;

extern bool g_InGameMoviePlayerUpdateEnable;

RedMovie* GameMovie::sRedMovie;

bool GameMovie::sMemoryReserved;

int GameMovie::sDefaultHeap = -1;

int GameMovie::sDataHeap = -1;

int GameMovie::sTextureHeap = -1;

char* GameMovie::sFilename;

unsigned int gMovieOpenFailures;

void GameMovie::Create(const int defaultHeap)
{
    if (GameMovie::sUseMovies)
    {

        sDefaultHeap = defaultHeap == -1 ? GameMemory::RunTimeHeap : defaultHeap;
        const int iOldHeap = RedSetCurrentHeap(sDefaultHeap);

        sRedMovie = new RedMovie;

        RedSetCurrentHeap(iOldHeap);

        if (GameState::GetState() != 0x11E1FC01  )
        {

            Snd::Bus* pBus = Snd::Bus::FindByHashID(0xF4EB2B40  );
            if (!pBus)
            {
                pBus = &Snd::Bus::smRootBus;
            }

            sRedMovie->SetAudioBus(pBus);
        }

        sMemoryReserved = (sRedMovie != 0);
    }
}

void GameMovie::Destroy(bool bDestroyAll)
{
    R0BgStop("movie system destroyed");
    R0ConsolePicturesFree();
    s_r0BgHold = false;
    if (bDestroyAll)
    {
        RedMovie::DestroyAll();
    }

    R0SubEnd();

    if (sRedMovie)
    {
        if (sRedMovie->IsOpen())
        {
            Close();
        }

        sFilename = 0;
        int iOldHeap = RedSetCurrentHeap(sDefaultHeap);
        delete sRedMovie;
        RedSetCurrentHeap(iOldHeap);

        sMemoryReserved = false;
        sDefaultHeap = -1;
        sRedMovie = 0;
    }
}

void GameMovie::DestroyKeepProperty()
{
    Destroy(false);
}

void GameMovie::Open()
{
    if (GameMovie::sUseMovies)
    {
        Open(sFilename, sFilename + strlen(sFilename), GameMovie::sDataHeap, GameMovie::sTextureHeap);
    }
}

void GameMovie::Open(const char* const pszFile, const char* const pszName, const int iHeap1,
                     const int iHeap2, const bool, const unsigned int uiReadBufferSize,
                     const unsigned int uiReadSize)
{
    if (g_InGameMoviePlayerUpdateEnable && R0IgMovieOn() && pszFile && pszName)
    {
        const char* pszPath = pszFile;
        const bool bDiscPrefix = _strnicmp(pszPath, "dc:", 3) == 0;
        if (bDiscPrefix)
        {
            pszPath += 3;
        }
        char szFullName[260];
        LoadUtil::MakeFullName(pszPath, LoadUtil::FILE_TYPE_NONE, szFullName, 128, bDiscPrefix);
        R0BgStop("in-game movie");
        s_r0BgHold = false;
        g_r0MovieBg = 0;
        if (s_r0Ig)
        {
            R0MovieClose();
        }
        s_r0Ig = R0MovieOpen(szFullName, pszName) != 0;
        ++g_r0MovieSerial;
        g_r0MovieFill = 0;
        Stage2Log("IGMOVIE platform open %s %s -> %d", szFullName, pszName, (int)s_r0Ig);
        if (s_r0Ig) R0SubBegin(pszName);
        else R0SubEnd();
        return;
    }
    if (!GameMovie::sUseMovies)
    {
        s_r0ShellOpen = pszFile && !R0IsCrawlFile(pszFile) && strstr(pszFile, "shell") != 0;
        if (!g_InGameMoviePlayerUpdateEnable && pszFile && R0IgMovieOn() &&
            ((R0IsCrawlFile(pszFile) && !R0CrawlOld()) || (R0IsShellClipFile(pszFile) && !R0ShellClipsOld())))
        {
            const bool bNew = strncmp(s_r0CrawlFile, pszFile, sizeof(s_r0CrawlFile) - 1) != 0;
            strncpy(s_r0CrawlFile, pszFile, sizeof(s_r0CrawlFile) - 1);
            s_r0CrawlFile[sizeof(s_r0CrawlFile) - 1] = 0;
            if (bNew) Stage2Log("R0CRAWL shell opened %s (kept for the port player)", s_r0CrawlFile);
        }
        return;
    }
    Stage2Log("BOOT t=%.0f MOVIE open %s", Stage2NowMs(), pszName ? pszName : "?");

    if (sFilename != pszFile)
    {
        const char* pszPath = pszFile;
        bool bDiscPrefix = _strnicmp(pszPath, "dc:", 3) == 0;
        if (bDiscPrefix)
        {
            pszPath += 3;
        }

        char szFullName[260];
        LoadUtil::MakeFullName(pszPath, LoadUtil::FILE_TYPE_NONE, szFullName, 128, bDiscPrefix);

        if (sFilename)
        {
            RedFreeToHeap(sDefaultHeap, sFilename, 0);
            sFilename = 0;
        }

        sFilename = (char*)RedAllocFromHeap(sDefaultHeap, strlen(szFullName) + strlen(pszName) + 2, 0);
        strlcpy(sFilename, szFullName, strlen(szFullName) + 1);
        strlcpy(sFilename + strlen(szFullName) + 1, pszName, strlen(pszName) + 1);
    }

    GameMovie::sDataHeap = iHeap1 == -1 ? sDefaultHeap : iHeap1;
    GameMovie::sTextureHeap = iHeap2 == -1 ? sDefaultHeap : iHeap2;

    if (sRedMovie && !GameMemory::TempLoadHeap)
    {
        Stage2Log("BOOT t=%.0f MOVIE start %s", Stage2NowMs(), pszName ? pszName : "?");
        if (!sRedMovie->Open(sFilename, GameMovie::sDataHeap, GameMovie::sTextureHeap, PblHash(pszName), uiReadBufferSize,
                             uiReadSize, 3))
        {
            ++gMovieOpenFailures;
            Stage2Log("BOOT t=%.0f MOVIE FAILED %s (failures %u)", Stage2NowMs(), pszName ? pszName : "?",
                      gMovieOpenFailures);
        }
        else
        {
            Stage2Log("BOOT t=%.0f MOVIE playing %s", Stage2NowMs(), pszName ? pszName : "?");
        }
    }
}

static void R0CrawlEnd(const char* why)
{
    if (!s_r0Crawl) return;
    Stage2Log("R0CRAWL end (%s) frames=%u secs=%.1f", why, s_r0CrawlFrames, (Stage2NowMs() - s_r0CrawlStartMs) / 1000.0);
    s_r0Crawl = false;
    s_r0CrawlFile[0] = 0;
    g_InGameMoviePlayerState = 0;
    g_InGameMoviePlayerFrame = 0;
    g_InGameMoviePlayerUpdateEnable = false;
}

void GameMovie::Close()
{
    R0SubEnd();
    R0BgStop("closed by the shell");
    R0ConsolePicturesFree();
    s_r0BgHold = s_r0ShellOpen = false;
    s_r0BgWant[0] = 0;
    if (s_r0Crawl)
    {
        if (s_r0Ig) R0MovieClose();
        s_r0Ig = false;
        R0CrawlEnd("closed by the shell");
        return;
    }
    if (!s_r0Ig && s_r0CrawlFile[0] && !GameMovie::sUseMovies)
    {
        s_r0CrawlFile[0] = 0;
    }
    if (s_r0Ig)
    {
        R0MovieClose();
        s_r0Ig = false;
        return;
    }
    if (GameMovie::sUseMovies)
    {
        if (sRedMovie && sRedMovie->IsOpen())
        {
            sRedMovie->Close();
        }

        if (sFilename)
        {
            RedFreeToHeap(sDefaultHeap, sFilename, 0);
            sFilename = 0;
        }
    }
}

void GameMovie::Render()
{
    if (R0MenuBgActive())
    {
        R0BgRender();
        return;
    }
    if (s_r0Ig)
    {
        R0MovieDraw();
        R0SubUpdate();
        if (s_r0Crawl) ++s_r0CrawlFrames;
        return;
    }
    if (GameMovie::sUseMovies && sRedMovie && sRedMovie->IsOpen() && sRedMovie->IsPlaying())
    {
        sRedMovie->Render();
    }
}

void GameMovie::EndFrame()
{
    if (GameMovie::sUseMovies && sRedMovie && sRedMovie->IsOpen() && sRedMovie->IsPlaying())
    {
        sRedMovie->EndFrame();
    }
}

void GameMovie::Stop()
{
    if (s_r0Bg)
    {
        const bool bHold = s_r0BgSeen;
        R0BgStop("stopped by the shell");
        s_r0BgHold = bHold;
        g_r0MovieBg = bHold ? 1 : 0;
        s_r0BgWant[0] = 0;
        FLRenderer::EnableCursor(true);
        return;
    }
    s_r0BgWant[0] = 0;
    if (s_r0Crawl)
    {

        Close();
        return;
    }
    if (GameMovie::sUseMovies && sRedMovie && sRedMovie->IsOpen() && sRedMovie->IsPlaying())
    {
        sRedMovie->Stop(true);
        FLRenderer::EnableCursor(true);
    }
}

bool GameMovie::IsOpen()
{
    if (s_r0Ig)
    {
        return true;
    }
    if (GameMovie::sUseMovies && GameMovie::sRedMovie)
    {
        return GameMovie::sRedMovie->IsOpen();
    }
    return false;
}

extern int g_InGameMoviePlayerFrame;

bool g_InGameMovieSpawnDisplayActive[1];

extern char ingame_movie_idname[256];
extern char g_InGameMovieFilename[256];
extern Snd::Queue<unsigned int, 12> g_InGameMovieQueue;

extern int g_InGameMoviePlayerState;

void EnableSceneAndInterface(bool bEnable)
{
    for (unsigned int i = 0; i < CameraManager::sInstance->m_iNumCam; ++i)
    {
        unsigned int iView = CameraManager::sInstance->m_hView[i];
        FLRenderer::SetSceneEnable(iView, bEnable);
        FLRenderer::SetInterfaceEnable(iView, bEnable);
    }
    HUD::gScreenGroup->Enable(bEnable);

    SpawnDisplay* pSpawnDisplay = SpawnDisplay::Instance(0);
    if (!pSpawnDisplay)
    {
        return;
    }
    const unsigned int numCameras = CameraManager::sInstance->m_iNumCam;
    for (unsigned int i = 0; i < numCameras; ++i)
    {
        if (bEnable)
        {
            if (g_InGameMovieSpawnDisplayActive[i])
            {
                Character* pCharacter = Character::FindPlayer(i);
                SpawnDisplay::Instance(0)->Show(pCharacter);
                g_InGameMovieSpawnDisplayActive[i] = false;
            }
        }
        else
        {
            SpawnDisplay* pDisplay = SpawnDisplay::Instance(0);
            Character* pCharacter = Character::FindPlayer(i);
            g_InGameMovieSpawnDisplayActive[i] = pDisplay->mMode == SpawnDisplay::eCHANGECLASS;
            pDisplay->Hide(pCharacter);
        }
    }
}

void UpdatInGameMovie()
{
    if (g_InGameMoviePlayerState == 0)
    {
        if (GameMovie::IsOpen())
        {
            StopInGameMoviePlay();
        }
    }
    else if (g_InGameMoviePlayerState == 1)
    {
        if (g_InGameMoviePlayerFrame == 0)
        {
            GameSoundEngine::StopAll();
            GameMovie::Create(GameMemory::RunTimeHeap);
            GameMovie::Open(g_InGameMovieFilename, ingame_movie_idname,
                            GameMemory::RunTimeHeap, GameMemory::RunTimeHeap);
            g_InGameMoviePlayerState = 2;
            EnableSceneAndInterface(false);
        }
        ++g_InGameMoviePlayerFrame;
    }
    else if (g_InGameMoviePlayerState == 2)
    {
        if (g_InGameMoviePlayerFrame == 4)
        {
            GameMovie::Play(ingame_movie_idname, "", 0, 0,
                            RedInterfaceScreen::GetScreenWidth(),
                            RedInterfaceScreen::GetScreenHeight(), false);
            RedMovie* const pMovie = GameMovie::sRedMovie;
            while (!g_InGameMovieQueue.IsEmpty())
            {
                const unsigned int* pName = g_InGameMovieQueue.IsEmpty()
                    ? 0
                    : (const unsigned int*)(g_InGameMovieQueue.QueueBase::Get(
                        sizeof(unsigned int), g_InGameMovieQueue.mElements, 12));
                const RedMovie::Properties* pProperty = RedMovie::Properties::FindByHashID(*pName);
                if (pProperty)
                {
                    pMovie->Play(pProperty, true);
                }
            }
            g_InGameMoviePlayerState = 3;
        }
        ++g_InGameMoviePlayerFrame;
    }
    else if (g_InGameMoviePlayerState == 3)
    {
        if (GameMovie::IsOpen())
        {
            GameMovie::Update(1.0f);
        }
        ++g_InGameMoviePlayerFrame;
        if (s_r0Crawl)
        {
            if (!GameMovie::IsPlaying())
            {
                R0SubEnd();
                R0MovieClose();
                s_r0Ig = false;
                R0CrawlEnd("finished");
            }
            return;
        }
        if (!GameMovie::IsPlaying())
        {
            StopInGameMoviePlay();
        }
    }
}

void GameMovie::Play(const char* const pcProperties, const char* const pcPropertiesAtEnd,
                     unsigned int uiY, unsigned int uiX, unsigned int uiWidth,
                     unsigned int uiHeight, bool bLoop)
{
    const char* const pszClip = !GameMovie::sUseMovies && s_r0CrawlFile[0] ? R0ShellClip(pcProperties) : 0;
    if (pszClip &&
        !g_InGameMoviePlayerUpdateEnable && g_InGameMoviePlayerState == 0)
    {
        const char* pszPath = s_r0CrawlFile;
        const bool bDiscPrefix = _strnicmp(pszPath, "dc:", 3) == 0;
        if (bDiscPrefix) pszPath += 3;
        char szFullName[260];
        LoadUtil::MakeFullName(pszPath, LoadUtil::FILE_TYPE_NONE, szFullName, 128, bDiscPrefix);
        R0BgStop("full screen movie");
        s_r0BgHold = false;
        g_r0MovieBg = 0;
        if (s_r0Ig) R0MovieClose();
        s_r0Ig = R0MovieOpen(szFullName, pszClip) != 0;
        const size_t uiLen = strlen(szFullName);
        if (!s_r0Ig && uiLen > 9 && uiLen + 2 < sizeof(szFullName) && _stricmp(szFullName + uiLen - 9, "shell.mvs") == 0)
        {

            strcpy(szFullName + uiLen - 4, "uk.mvs");
            s_r0Ig = R0MovieOpen(szFullName, pszClip) != 0;
        }
        ++g_r0MovieSerial;

        g_r0MovieFill = _stricmp(pszClip, "training1") == 0;
        Stage2Log("R0CRAWL play %s clip=%s -> %d", szFullName, pszClip, (int)s_r0Ig);
        if (s_r0Ig)
        {
            R0SubBegin(pszClip);

            s_r0Crawl = true;
            s_r0CrawlFrames = 0;
            s_r0CrawlStartMs = Stage2NowMs();
            g_InGameMoviePlayerUpdateEnable = true;
            g_InGameMoviePlayerState = 3;
            g_InGameMoviePlayerFrame = 0;
            g_InGameMovieStartTime = PblTime::GetTickCount();
        }
        return;
    }
    if (!GameMovie::sUseMovies && pcProperties && _strnicmp(pcProperties, "shell_", 6) == 0)
    {

        snprintf(s_r0BgWant, sizeof(s_r0BgWant), "%s", pcProperties);
        R0BgStart();
        return;
    }
    if (GameMovie::sUseMovies && sRedMovie && sRedMovie->IsOpen())
    {
        const RedMovie::Properties* pProperties =
            RedMovie::Properties::FindByHashID(PblHash(pcProperties));
        const RedMovie::Properties* pPropertiesAtEnd =
            (pcPropertiesAtEnd && strlen(pcPropertiesAtEnd))
                ? RedMovie::Properties::FindByHashID(PblHash(pcPropertiesAtEnd))
                : 0;

        if (pProperties)
        {
            FLRenderer::EnableCursor(false);
            sRedMovie->SetDimensions(uiX, uiY, uiWidth, uiHeight, true);
            sRedMovie->Play(pProperties, false);
            sRedMovie->SetLooping(bLoop);
            if (pPropertiesAtEnd)
            {
                sRedMovie->Play(pPropertiesAtEnd, true);
            }
        }
    }
}

bool GameMovie::IsPlaying()
{
    if (g_InGameMoviePlayerState == 1 || g_InGameMoviePlayerState == 2)
    {
        return true;
    }
    if (s_r0Bg)
    {
        return true;
    }

    if (s_r0Ig)
    {
        return R0MovieIsPlaying() != 0;
    }

    if (GameMovie::sUseMovies && sRedMovie && sRedMovie->IsOpen())
    {
        return sRedMovie->IsPlaying();
    }

    return false;
}

bool GameMovie::PropertiesPlaying(const char* const pcProperties, bool bCurrent)
{
    if (s_r0Bg && pcProperties) return _stricmp(s_r0BgWant, pcProperties) == 0;
    if (!GameMovie::sUseMovies || !sRedMovie || !sRedMovie->IsOpen())
    {
        return false;
    }

    if (bCurrent)
    {
        const RedMovie::Properties* pCurrent = sRedMovie->GetProperties();
        return pCurrent ? pCurrent->GetHashID() == PblHash(pcProperties) : false;
    }

    const RedMovie::Properties* pProperties =
        RedMovie::Properties::FindByHashID(PblHash(pcProperties));
    if (pProperties)
    {
        return sRedMovie->GetPropertiesScheduled(pProperties);
    }
    return false;
}

void GameMovie::SetAudioBus(const char* const pcBusName)
{
    if (GameMovie::sUseMovies && sRedMovie)
    {
        sRedMovie->SetAudioBus(Snd::Bus::FindByHashID(PblHash(pcBusName)));
    }
}

void GameMovie::Update(float fDeltaTime)
{
    if (GameMovie::sUseMovies && sRedMovie && sRedMovie->IsOpen())
    {
        sRedMovie->Update(fDeltaTime);
    }
}

void StopInGameMoviePlay()
{
    if (g_InGameMoviePlayerState)
    {
        const float fElapsed = (float)(PblTime::GetTickCount() - g_InGameMovieStartTime);
        if (fElapsed / (float)PblTime::ticksPerSecond > g_MovieStopDelayTime)
        {
            g_InGameMoviePlayerState = 0;
            g_InGameMoviePlayerFrame = 0;
            g_InGameMoviePlayerUpdateEnable = false;
            EnableSceneAndInterface(true);
            GameMovie::Stop();
            GameMovie::Close();
            GameMovie::DestroyKeepProperty();
        }
    }
}

int g_InGameMoviePlayerState;

int g_InGameMoviePlayerFrame;

Snd::Queue<unsigned int, 12> g_InGameMovieQueue;
