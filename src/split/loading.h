
#include <psp2/display.h>
static const char* g_msaaName = "2X";
static int g_msaaActive = 2, g_msaaChosen = 2;
static const char* MsaaLabel(int v) { return v == 0 ? "Off" : v == 4 ? "4X" : "2X"; }
#ifdef SWBF2_HEADLESS
static bool g_fpsCap30 = false;
#else
static bool g_fpsCap30 = true;
#endif
static uint64_t g_capVblankUs = 0;
static std::string AaLabel()
{
    std::string d = g_msaaChosen == 0 ? (g_fxaaOn ? "FXAA" : "Off") : std::string("MSAA ") + MsaaLabel(g_msaaChosen) + (g_fxaaOn ? " + FXAA" : "");
    if (g_msaaChosen != g_msaaActive) d += " (MSAA on restart)";
    return d;
}
static std::string OptionsPath() { return ProfileFile("options.txt", "ux0:data/swbf2/options.txt"); }
static void SaveDebugOptions()
{
    if (const ProfileEntry* pe = ProfileCurrent())
        if (pe->difficulty != AiDifficultyLevel()) { g_prof.list[(size_t)g_prof.current].difficulty = AiDifficultyLevel(); ProfilesSave(); }
    const std::string path = OptionsPath();
    sceIoRemove(path.c_str());
    if (FILE* f = fopen(path.c_str(), "wb"))
    {
        fprintf(f, "fpscap %d\nfxaa %d\nlighting %d\nunitshadow %d\nshowfps %d\nheroes %d\nmenus %d\nrote %d\nmist %d\n", (int)g_fpsCap30, (int)g_fxaaOn, (int)g_ps2Lighting, g_unitShadowMode, (int)g_showFps, (int)g_heroesEnabled, (int)g_optRetailMenus, (int)g_roteEnabled, (int)g_mistPs2);
        for (int m = 0; m < CTRL_MODE_COUNT; ++m)
            fprintf(f, "lookx%d %d\nlooky%d %d\nflipy%d %d\n", m, g_optLookScaleX[m], m, g_optLookScaleY[m], m, (int)g_optFlipY[m]);
        fprintf(f, "gyromode %d\ngyroscale %d\naimassist %d\nautoaim %d\nsticky %d\n", g_optGyroMode, g_optGyroScale,
                (int)g_optAimAssist, (int)g_optAutoAim, (int)g_optStickyReticule);
        fprintf(f, "airules %d\ndifficulty %d\nsoldierlod %d\n", AiRulesMode(), AiDifficultyLevel(),
                !g_soldierLodOn ? 1 : (g_soldierLodAll ? 2 : 0));
        fclose(f);
    }
}
static void LoadDebugOptions()
{
#ifndef SWBF2_HEADLESS
    const std::string path = OptionsPath();
    FILE* f = fopen(path.c_str(), "rb");
    if (f == nullptr) f = fopen("ux0:data/swbf2/options.txt", "rb");
    if (f == nullptr) return;
    char key[32]; int v = 0;
    while (fscanf(f, "%31s %d", key, &v) == 2)
    {
        if (strcmp(key, "fpscap") == 0) g_fpsCap30 = v != 0;
        else if (strcmp(key, "fxaa") == 0) g_fxaaOn = v != 0;
        else if (strcmp(key, "lighting") == 0) { g_ps2Lighting = v != 0; g_terrainPs2Light = g_ps2Lighting; }
        else if (strcmp(key, "unitshadow") == 0) g_unitShadowMode = (v == 1) ? 1 : 0;
        else if (strcmp(key, "showfps") == 0) g_showFps = v != 0;
        else if (strcmp(key, "rote") == 0) g_roteEnabled = v != 0;
        else if (strcmp(key, "mist") == 0) g_mistPs2 = v != 0;
        else if (strcmp(key, "heroes") == 0) g_heroesEnabled = v != 0;
        else if (strcmp(key, "menus") == 0) { (void)v; g_optRetailMenus = false; }
        else if (strcmp(key, "gyromode") == 0) g_optGyroMode = (v >= 0 && v <= 2) ? v : 1;
        else if (strcmp(key, "gyroscale") == 0) g_optGyroScale = (v >= 1 && v <= 10) ? v : 5;
        else if (strcmp(key, "aimassist") == 0) g_optAimAssist = v != 0;
        else if (strcmp(key, "autoaim") == 0) g_optAutoAim = v != 0;
        else if (strcmp(key, "sticky") == 0) g_optStickyReticule = v != 0;
        else if (strcmp(key, "airules") == 0) AiRulesMode() = (v == AI_RULES_PC) ? AI_RULES_PC : AI_RULES_PS2;
        else if (strcmp(key, "difficulty") == 0) AiDifficultyLevel() = (v == 3) ? 3 : 2;
        else if (strcmp(key, "soldierlod") == 0) { g_soldierLodOn = (v != 1); g_soldierLodAll = (v == 2); }
        else if ((strncmp(key, "lookx", 5) == 0 || strncmp(key, "looky", 5) == 0 || strncmp(key, "flipy", 5) == 0)
                 && key[5] >= '0' && key[5] < '0' + CTRL_MODE_COUNT && key[6] == 0)
        {
            const int m = key[5] - '0';
            if (key[0] == 'f') g_optFlipY[m] = v != 0;
            else (key[4] == 'x' ? g_optLookScaleX : g_optLookScaleY)[m] = (v >= 1 && v <= 10) ? v : 4;
        }
    }
    fclose(f);
    checkpointf("PROFOPTS options from %s: difficulty %d, profile \"%s\"", path.c_str(), AiDifficultyLevel(), ProfileName().c_str());
    checkpointf("OPTSAVE options.txt: fps cap %d, FXAA %d, lighting %s, unit shadows %s, FPS text %s, heroes %s", (int)g_fpsCap30, (int)g_fxaaOn,
                g_ps2Lighting ? "baked" : "port", g_unitShadowMode == 0 ? "blob" : "map", g_showFps ? "on" : "off", g_heroesEnabled ? "on" : "off");
    checkpointf("MENUSHOW options.txt: menus %s", g_optRetailMenus ? "Retail (preview)" : "Port");
    checkpointf("AIMPS2 options.txt: soldier look %d/%d invert %d, gyro %s x%d, assist %d auto %d sticky %d", g_optLookScaleX[0], g_optLookScaleY[0],
                (int)g_optFlipY[0], kGyroModeName[g_optGyroMode], g_optGyroScale, (int)g_optAimAssist, (int)g_optAutoAim, (int)g_optStickyReticule);
#endif
}
static SceGxmMultisampleMode ReadMsaaMode()
{
    int v = 2;
    if (FILE* f = fopen("ux0:data/swbf2/msaa.txt", "rb"))
    {
        char buf[16] = { 0 };
        if (fread(buf, 1, sizeof(buf) - 1, f) > 0) { const int r = atoi(buf); v = (r == 0 || r == 4) ? r : 2; }
        fclose(f);
    }
    g_msaaActive = g_msaaChosen = v;
    return v == 0 ? SCE_GXM_MULTISAMPLE_NONE : v == 4 ? SCE_GXM_MULTISAMPLE_4X : SCE_GXM_MULTISAMPLE_2X;
}
static bool g_vglSplashShow = true;
#ifndef SWBF2_HEADLESS
extern "C" void __real_invoke_splashscreen(void);
extern "C" void __wrap_invoke_splashscreen(void)
{
    if (!g_vglSplashShow) return;
    __real_invoke_splashscreen();
}
extern "C" unsigned char is_splashscreen_active;
#endif
static bool g_glReady = false;
#include <psp2/power.h>
static GLboolean InitGraphicsOnce()
{
    if (g_glReady) return GL_FALSE;
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    checkpointf("M484 clocks: ARM %d MHz, bus %d, GPU %d, xbar %d", scePowerGetArmClockFrequency(), scePowerGetBusClockFrequency(),
                scePowerGetGpuClockFrequency(), scePowerGetGpuXbarClockFrequency());
    const SceGxmMultisampleMode msaa = ReadMsaaMode();
    LoadDebugOptions();
    const GLboolean clamped = vglInitExtended(0x800000, SCREEN_W, SCREEN_H, 0x1000000, msaa);
    g_glReady = true;
#ifndef SWBF2_HEADLESS
    checkpointf("VGLLOGO: vitaGL splash thread %s after vglInit (is_splashscreen_active=%d, boot-only %d)",
                is_splashscreen_active ? "RUNNING - it owns the display until our first GL frame" : "not running",
                (int)is_splashscreen_active, (int)g_vglSplashShow);
#endif
    g_msaaName = (msaa == SCE_GXM_MULTISAMPLE_NONE) ? "off" : (msaa == SCE_GXM_MULTISAMPLE_2X) ? "2X" : "4X";
    checkpointf("M534 MSAA: %s", g_msaaName);
    const char* paths[] = { "app0:/sce_module/libshacccg.suprx", "ur0:/data/libshacccg.suprx", "ur0:data/external/libshacccg.suprx" };
    for (const char* sp : paths) if (shark_init(sp) >= 0) { g_sharkReady = true; break; }
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    checkpointf("M483 vitaGL up at app start (shader compiler %s)", g_sharkReady ? "ready" : "NOT loaded");
    return clamped;
}
struct LoadScreenCfg
{
    std::string backdrop = "load\\common";
    std::string tipsPrefix = "level.common.tips";
    std::string boxTex = "loadtipsbox_pieces";
    int piece = 12;
    uint8_t tipsCol[4] = { 155, 171, 207, 210 };
    float tipsTime = 10.0f;
    std::string dotTex = "loading";
    uint8_t dotDim[4] = { 200, 200, 200, 75 }, dotLit[4] = { 200, 200, 255, 200 };
    int dotCount = 12; float dotSize = 20.0f;
};
static uint32_t LsFnv(const char* s)
{
    uint32_t h = 0x811c9dc5u;
    for (; *s; ++s) { char c = *s; if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a'); h = (h ^ (uint8_t)c) * 0x01000193u; }
    return h;
}
struct LsData { uint32_t hash = 0; std::vector<float> f; std::string s; };
static bool LsReadData(const uint8_t* p, uint32_t sz, LsData& out)
{
    if (sz < 5) return false;
    memcpy(&out.hash, p, 4);
    const uint8_t n = p[4];
    out.f.clear(); out.s.clear();
    if (5u + 4u * n > sz) return false;
    for (uint8_t i = 0; i < n; ++i) { float v; memcpy(&v, p + 5 + 4 * i, 4); out.f.push_back(v); }
    const uint32_t t = 5u + 4u * n;
    if (t + 4 <= sz)
    {
        uint32_t len; memcpy(&len, p + t, 4);
        if (len > 0 && t + 4 + len <= sz) { size_t k = 0; while (k < len && p[t + 4 + k] != 0) ++k; out.s.assign((const char*)p + t + 4, k); }
    }
    return true;
}
static bool LoadScreenConfig(const std::string& mission, const std::string& mapCode, LoadScreenCfg& cfg)
{
    FILE* f = fopen((std::string(GAME_DATA_ROOT) + "load/load.lvl").c_str(), "rb");
    if (!f) return false;
    std::vector<uint8_t> d; { uint8_t b[4096]; size_t n; while ((n = fread(b, 1, sizeof(b), f)) > 0) d.insert(d.end(), b, b + n); }
    fclose(f);
    size_t lo = 0, le = 0;
    for (size_t o = 8; o + 8 <= d.size(); )
    {
        uint32_t sz; memcpy(&sz, &d[o + 4], 4);
        if (memcmp(&d[o], "load", 4) == 0) { lo = o + 8; le = o + 8 + sz; break; }
        o = (o + 8 + sz + 3) & ~(size_t)3;
    }
    if (le == 0 || le > d.size()) return false;
    static const uint32_t H_LOADDISPLAY = LsFnv("LoadDisplay"), H_MAP = LsFnv("Map"), H_COLOR = LsFnv("Color"),
        H_BACKDROP = LsFnv("RandomBackdrop"), H_TIPSPREFIX = LsFnv("TipsPrefix"), H_TIPSBOX = LsFnv("TipsBoxTexture"),
        H_TIPSCOLOR = LsFnv("TipsColor"), H_TIPSTIME = LsFnv("TipsTime");
    const uint32_t H_DOTTEX = 0x0925227bu, H_DOTSCOPE = 0xa6fb2870u, H_DOTCOUNT = 0xee4ccfc3u, H_DOTSIZE = 0x836ca5fbu;
    std::string mapBackdrop, missionBackdrop, mapPrefix, missionPrefix;
    uint32_t lastHash = 0; std::string lastName;
    for (size_t o = lo; o + 8 <= le; )
    {
        uint32_t sz; memcpy(&sz, &d[o + 4], 4);
        const uint8_t* body = &d[o + 8];
        if (memcmp(&d[o], "DATA", 4) == 0)
        {
            LsData r; if (LsReadData(body, sz, r)) { lastHash = r.hash; lastName = r.s; }
        }
        else if (memcmp(&d[o], "SCOP", 4) == 0)
        {
            const bool isDisplay = (lastHash == H_LOADDISPLAY);
            const bool isMission = (lastHash == H_MAP && strcasecmp(lastName.c_str(), mission.c_str()) == 0);
            const bool isMap = (lastHash == H_MAP && strcasecmp(lastName.c_str(), mapCode.c_str()) == 0);
            int colorN = 0;
            for (size_t q = 0; q + 8 <= sz; )
            {
                uint32_t qs; memcpy(&qs, body + q + 4, 4);
                const uint8_t* qb = body + q + 8;
                if (memcmp(body + q, "DATA", 4) == 0)
                {
                    LsData r;
                    if (LsReadData(qb, qs, r))
                    {
                        if (r.hash == H_BACKDROP) { if (isDisplay) cfg.backdrop = r.s; if (isMap) mapBackdrop = r.s; if (isMission) missionBackdrop = r.s; }
                        if (r.hash == H_TIPSPREFIX) { if (isDisplay) cfg.tipsPrefix = r.s; if (isMap) mapPrefix = r.s; if (isMission) missionPrefix = r.s; }
                        if (isDisplay)
                        {
                            if (r.hash == H_TIPSBOX && !r.s.empty()) { cfg.boxTex = r.s; if (r.f.size() >= 2) cfg.piece = (int)r.f[1]; }
                            if (r.hash == H_TIPSCOLOR && r.f.size() >= 4) for (int k = 0; k < 4; ++k) cfg.tipsCol[k] = (uint8_t)r.f[k];
                            if (r.hash == H_TIPSTIME && !r.f.empty()) cfg.tipsTime = r.f[0];
                            if (r.hash == H_DOTTEX && !r.s.empty()) cfg.dotTex = r.s;
                            if (r.hash == H_DOTCOUNT && !r.f.empty()) cfg.dotCount = (int)r.f[0];
                            if (r.hash == H_DOTSIZE && !r.f.empty()) cfg.dotSize = r.f[0];
                        }
                    }
                }
                else if (memcmp(body + q, "SCOP", 4) == 0 && isDisplay)
                {
                    for (size_t c = 0; c + 8 <= qs; )
                    {
                        uint32_t cs; memcpy(&cs, qb + c + 4, 4);
                        LsData r;
                        if (memcmp(qb + c, "DATA", 4) == 0 && LsReadData(qb + c + 8, cs, r) && r.hash == H_COLOR && r.f.size() >= 4)
                        {
                            uint8_t* dst = (colorN == 0) ? cfg.dotDim : cfg.dotLit;
                            for (int k = 0; k < 4; ++k) dst[k] = (uint8_t)r.f[k];
                            ++colorN;
                        }
                        c = (c + 8 + cs + 3) & ~(size_t)3;
                    }
                }
                q = (q + 8 + qs + 3) & ~(size_t)3;
            }
            (void)H_DOTSCOPE;
        }
        o = (o + 8 + sz + 3) & ~(size_t)3;
    }
    if (!missionBackdrop.empty()) cfg.backdrop = missionBackdrop; else if (!mapBackdrop.empty()) cfg.backdrop = mapBackdrop;
    if (!missionPrefix.empty()) cfg.tipsPrefix = missionPrefix; else if (!mapPrefix.empty()) cfg.tipsPrefix = mapPrefix;
    return true;
}

static const int LS_W = 960, LS_H = 544;
static const uint32_t LS_FB_BYTES = (uint32_t)LS_W * LS_H * 4;
static void* g_lsMem = nullptr;
static uint8_t* g_lsFb = nullptr;
static volatile bool g_lsRun = false;
static SceUID g_lsThread = -1;
static LoadScreenCfg g_lsCfg;
static std::vector<std::string> g_lsTips;
static std::string g_lsLoadingText = "Loading", g_lsMapName, g_lsModeName;
static std::vector<uint8_t> g_lsBox, g_lsDot; static int g_lsBoxW = 0, g_lsBoxH = 0, g_lsBoxPiece = 12, g_lsDotW = 0, g_lsDotH = 0;
static uint64_t g_lsT0 = 0; static float g_lsExpectSec = 60.0f; static std::string g_lsTimeKey;
static bool g_lsPickOldDbg = false;
static bool g_lsEarlyOldDbg = false;
static bool g_lsGcNameOldDbg = false;
static bool g_lsPickSeqDbg = false;
static std::vector<std::pair<std::string, std::string>> g_lsUsedBackdrops;
static uint64_t g_lsPressUs = 0;
static char g_lsEra = 0;
static bool g_lsEraOldDbg = false;
static bool LsPictureAllowed(const std::string& file, const std::string& name)
{
    if (g_lsEraOldDbg || g_lsEra == 0) return true;
    std::string f = LowerStr(file); for (char& c : f) if (c == '\\') c = '/';
    if (f != "load/spa") return true;
    const size_t u = name.rfind('_');
    if (u == std::string::npos) return true;
    const int idx = atoi(name.c_str() + u + 1);
    if (idx < 1 || idx > 13) return true;
    return (g_lsEra == 'g') ? (idx <= 7) : (idx >= 8);
}
static size_t LsPickBackdrop(const std::vector<std::string>& names, size_t randomPick, const std::string& file)
{
    if (names.empty()) return 0;
    if (g_lsPickOldDbg) return randomPick % names.size();
    auto used = [&](size_t i) { return std::find(g_lsUsedBackdrops.begin(), g_lsUsedBackdrops.end(), std::make_pair(file, names[i])) != g_lsUsedBackdrops.end(); };
    std::vector<size_t> allowed;
    for (size_t i = 0; i < names.size(); ++i) if (LsPictureAllowed(file, names[i])) allowed.push_back(i);
    if (allowed.empty()) for (size_t i = 0; i < names.size(); ++i) allowed.push_back(i);
    std::vector<size_t> free;
    for (size_t i : allowed) if (!used(i)) free.push_back(i);
    if (free.empty())
    {
        g_lsUsedBackdrops.erase(std::remove_if(g_lsUsedBackdrops.begin(), g_lsUsedBackdrops.end(),
                                               [&](const std::pair<std::string, std::string>& p) { return p.first == file; }),
                                g_lsUsedBackdrops.end());
        free = allowed;
    }
    const size_t pick = free[randomPick % free.size()];
    g_lsUsedBackdrops.emplace_back(file, names[pick]);
    return pick;
}

static const int LS_TIP_X = 323, LS_TIP_Y = 85, LS_TIP_W = 418, LS_TIP_H = 279;
static const int LS_DOT_CX0 = 190, LS_DOT_CY = 496, LS_DOT_D = 17;
static const float LS_DOT_PITCH = 23.3f;
static std::vector<uint8_t> g_lsTipBg, g_lsDotBg, g_lsScratch;
static int g_lsDotRx = 0, g_lsDotRy = 0, g_lsDotRw = 0, g_lsDotRh = 0;

struct LsTarget { uint8_t* buf = nullptr; int x = 0, y = 0, w = LS_W, h = LS_H; };
static LsTarget g_lsT;
static inline uint8_t* LsPx(int x, int y)
{
    if (x < g_lsT.x || y < g_lsT.y || x >= g_lsT.x + g_lsT.w || y >= g_lsT.y + g_lsT.h) return nullptr;
    return g_lsT.buf + ((size_t)(y - g_lsT.y) * g_lsT.w + (x - g_lsT.x)) * 4;
}
static inline void LsBlend(uint8_t* px, int r, int g, int b, int a)
{
    if (px == nullptr || a <= 0) return;
    if (a >= 255) { px[0] = (uint8_t)r; px[1] = (uint8_t)g; px[2] = (uint8_t)b; px[3] = 255; return; }
    px[0] = (uint8_t)((px[0] * (255 - a) + r * a) / 255);
    px[1] = (uint8_t)((px[1] * (255 - a) + g * a) / 255);
    px[2] = (uint8_t)((px[2] * (255 - a) + b * a) / 255);
    px[3] = 255;
}
static void LsBlitScaled(const uint8_t* src, int sw, int sh, int sx0, int sy0, int sx1, int sy1,
                         int dx0, int dy0, int dx1, int dy1, const uint8_t tint[4], bool filtered, bool swapRB = false)
{
    if (dx1 <= dx0 || dy1 <= dy0 || sx1 <= sx0 || sy1 <= sy0) return;
    for (int y = std::max(g_lsT.y, dy0); y < std::min(g_lsT.y + g_lsT.h, dy1); ++y)
    {
        const float v = sy0 + ((y - dy0) + 0.5f) * (float)(sy1 - sy0) / (float)(dy1 - dy0) - 0.5f;
        for (int x = std::max(g_lsT.x, dx0); x < std::min(g_lsT.x + g_lsT.w, dx1); ++x)
        {
            const float u = sx0 + ((x - dx0) + 0.5f) * (float)(sx1 - sx0) / (float)(dx1 - dx0) - 0.5f;
            int c[4];
            if (filtered)
            {
                const int u0 = std::max(0, std::min(sw - 1, (int)floorf(u))), v0 = std::max(0, std::min(sh - 1, (int)floorf(v)));
                const int u1 = std::min(sw - 1, u0 + 1), v1 = std::min(sh - 1, v0 + 1);
                const float fu = std::max(0.0f, std::min(1.0f, u - u0)), fv = std::max(0.0f, std::min(1.0f, v - v0));
                for (int k = 0; k < 4; ++k)
                {
                    const float a = src[((size_t)v0 * sw + u0) * 4 + k] * (1 - fu) + src[((size_t)v0 * sw + u1) * 4 + k] * fu;
                    const float b = src[((size_t)v1 * sw + u0) * 4 + k] * (1 - fu) + src[((size_t)v1 * sw + u1) * 4 + k] * fu;
                    c[k] = (int)(a * (1 - fv) + b * fv);
                }
            }
            else
            {
                const int uu = std::max(0, std::min(sw - 1, (int)(u + 0.5f))), vv = std::max(0, std::min(sh - 1, (int)(v + 0.5f)));
                for (int k = 0; k < 4; ++k) c[k] = src[((size_t)vv * sw + uu) * 4 + k];
            }
            if (swapRB) std::swap(c[0], c[2]);
            LsBlend(LsPx(x, y), c[0] * tint[0] / 255, c[1] * tint[1] / 255, c[2] * tint[2] / 255, c[3] * tint[3] / 255);
        }
    }
}
static void LsDrawNineSlice(int x, int y, int w, int h)
{
    if (g_lsBox.empty()) return;
    const int P = g_lsBoxPiece, sw = g_lsBoxW, sh = g_lsBoxH, D = (int)(P * 1.25f);
    static const uint8_t white[4] = { 255, 255, 255, 255 };
    const int sx[4] = { 0, P, sw - P, sw }, sy[4] = { 0, P, sh - P, sh };
    const int dx[4] = { x, x + D, x + w - D, x + w }, dy[4] = { y, y + D, y + h - D, y + h };
    for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i)
        LsBlitScaled(g_lsBox.data(), sw, sh, sx[i], sy[j], sx[i + 1], sy[j + 1], dx[i], dy[j], dx[i + 1], dy[j + 1], white, true);
}
static void LsBeginRegion(const std::vector<uint8_t>& bg, int x, int y, int w, int h)
{
    g_lsScratch.assign(bg.begin(), bg.end());
    g_lsT.buf = g_lsScratch.data(); g_lsT.x = x; g_lsT.y = y; g_lsT.w = w; g_lsT.h = h;
}
static void LsEndRegion()
{
    for (int r = 0; r < g_lsT.h; ++r)
        memcpy(g_lsFb + ((size_t)(g_lsT.y + r) * LS_W + g_lsT.x) * 4, g_lsScratch.data() + (size_t)r * g_lsT.w * 4, (size_t)g_lsT.w * 4);
    g_lsT = LsTarget(); g_lsT.buf = g_lsFb;
}
static void LsSaveRegion(std::vector<uint8_t>& out, int x, int y, int w, int h)
{
    out.resize((size_t)w * h * 4);
    for (int r = 0; r < h; ++r) memcpy(out.data() + (size_t)r * w * 4, g_lsFb + ((size_t)(y + r) * LS_W + x) * 4, (size_t)w * 4);
}

static FT_Library g_lsFt = nullptr; static FT_Face g_lsFace = nullptr;
static int LsTextWidth(const std::string& s)
{
    int w = 0;
    for (char ch : s) if (FT_Load_Char(g_lsFace, (FT_ULong)(uint8_t)ch, FT_LOAD_DEFAULT) == 0) w += (int)(g_lsFace->glyph->advance.x >> 6);
    return w;
}
static void LsDrawText(const std::string& s, int x, int baseline, const uint8_t col[4])
{
    for (char ch : s)
    {
        if (FT_Load_Char(g_lsFace, (FT_ULong)(uint8_t)ch, FT_LOAD_RENDER) != 0) continue;
        const FT_GlyphSlot g = g_lsFace->glyph;
        for (int r = 0; r < (int)g->bitmap.rows; ++r)
            for (int c = 0; c < (int)g->bitmap.width; ++c)
            {
                const int a = g->bitmap.buffer[r * g->bitmap.pitch + c] * col[3] / 255;
                LsBlend(LsPx(x + g->bitmap_left + c, baseline - g->bitmap_top + r), col[0], col[1], col[2], a);
            }
        x += (int)(g->advance.x >> 6);
    }
}
static std::vector<std::string> LsWrap(const std::string& text, int maxW)
{
    std::vector<std::string> lines; std::string line, word;
    auto flushWord = [&]() {
        if (word.empty()) return;
        const std::string trial = line.empty() ? word : line + " " + word;
        if (!line.empty() && LsTextWidth(trial) > maxW) { lines.push_back(line); line = word; } else line = trial;
        word.clear();
    };
    for (size_t i = 0; i < text.size(); ++i)
    {
        const char ch = text[i];
        if (ch == '\r') continue;
        if (ch == '\n') { flushWord(); lines.push_back(line); line.clear(); continue; }
        if (ch == ' ') { flushWord(); continue; }
        word += ch;
    }
    flushWord(); if (!line.empty()) lines.push_back(line);
    while (!lines.empty() && lines.back().empty()) lines.pop_back();
    return lines;
}
static const int LS_TEXT_BIG = 24, LS_TEXT_TIP = 19;
static void LsDrawTip(size_t idx)
{
    if (g_lsTips.empty()) return;
    LsBeginRegion(g_lsTipBg, LS_TIP_X, LS_TIP_Y, LS_TIP_W, LS_TIP_H);
    LsDrawNineSlice(LS_TIP_X, LS_TIP_Y, LS_TIP_W, LS_TIP_H);
    if (!g_lsTips.empty() && g_lsFace)
    {
        FT_Set_Pixel_Sizes(g_lsFace, 0, LS_TEXT_TIP);
        const int inset = 26, lh = (int)(g_lsFace->size->metrics.height >> 6);
        const std::vector<std::string> lines = LsWrap(g_lsTips[idx % g_lsTips.size()], LS_TIP_W - 2 * inset);
        int y = LS_TIP_Y + 42;
        for (const std::string& l : lines) { if (y > LS_TIP_Y + LS_TIP_H - 14) break; LsDrawText(l, LS_TIP_X + inset, y, g_lsCfg.tipsCol); y += lh; }
    }
    LsEndRegion();
}
static void LsDrawDots(float progress)
{
    if (g_lsDot.empty()) return;
    LsBeginRegion(g_lsDotBg, g_lsDotRx, g_lsDotRy, g_lsDotRw, g_lsDotRh);
    const int n = std::max(1, g_lsCfg.dotCount);
    for (int i = 0; i < n; ++i)
    {
        const float w = std::max(0.0f, std::min(1.0f, progress * n - i));
        uint8_t col[4];
        for (int c = 0; c < 4; ++c) col[c] = (uint8_t)(g_lsCfg.dotDim[c] + (g_lsCfg.dotLit[c] - g_lsCfg.dotDim[c]) * w);
        const int cx = LS_DOT_CX0 + (int)(i * LS_DOT_PITCH + 0.5f), x = cx - LS_DOT_D / 2, y = LS_DOT_CY - LS_DOT_D / 2;
        LsBlitScaled(g_lsDot.data(), g_lsDotW, g_lsDotH, 0, 0, g_lsDotW, g_lsDotH, x, y, x + LS_DOT_D, y + LS_DOT_D, col, true, true);
    }
    LsEndRegion();
}
static float LsProgress()
{
    const float t = (sceKernelGetProcessTimeWide() - g_lsT0) / 1e6f;
    return std::min(0.97f, t / std::max(1.0f, g_lsExpectSec));
}
static std::map<std::string, float> LsReadLoadTimes()
{
    std::map<std::string, float> m;
    if (FILE* f = fopen("ux0:data/swbf2/cache/loadtime.txt", "r"))
    {
        char k[128]; float v;
        while (fscanf(f, "%127s %f", k, &v) == 2) m[k] = v;
        fclose(f);
    }
    return m;
}
static void LsPresent()
{
    SceDisplayFrameBuf fb; memset(&fb, 0, sizeof(fb));
    fb.size = sizeof(fb); fb.base = g_lsFb; fb.pitch = LS_W; fb.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
    fb.width = LS_W; fb.height = LS_H;
    sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
}
static bool g_lsShots = false;
static void LsNoteStage(const char* stage)
{
    if (!g_lsPressUs) return;
    checkpointf("GCLOADSCR: press -> %s +%.1f ms", stage, (PerfRealUs() - g_lsPressUs) / 1e3);
}
static void LsSaveShot(const char* name)
{
    FILE* f = fopen((std::string("ux0:data/swbf2/") + name + ".tga").c_str(), "wb");
    if (!f) return;
    uint8_t hdr[18] = { 0, 0, 2 }; hdr[12] = LS_W & 255; hdr[13] = LS_W >> 8; hdr[14] = LS_H & 255; hdr[15] = LS_H >> 8; hdr[16] = 32; hdr[17] = 0x28;
    fwrite(hdr, 1, 18, f);
    std::vector<uint8_t> row((size_t)LS_W * 4);
    for (int y = 0; y < LS_H; ++y)
    {
        const uint8_t* s = g_lsFb + (size_t)y * LS_W * 4;
        for (int x = 0; x < LS_W; ++x) { row[x * 4] = s[x * 4 + 2]; row[x * 4 + 1] = s[x * 4 + 1]; row[x * 4 + 2] = s[x * 4]; row[x * 4 + 3] = 255; }
        fwrite(row.data(), 1, row.size(), f);
    }
    fclose(f);
}
static int LoadScreenThread(SceSize, void*)
{
    int shotN = 0;
    checkpointf("M482 loading screen thread: running (shots %d)", (int)g_lsShots);
    size_t tip = (size_t)(g_lsT0 / 1000) % std::max<size_t>(1, g_lsTips.size());
    float nextTip = g_lsCfg.tipsTime;
    int lastLit = -1;
    while (g_lsRun)
    {
        const float t = (sceKernelGetProcessTimeWide() - g_lsT0) / 1e6f;
        if (t >= nextTip && g_lsTips.size() > 1) { tip = (tip + 1) % g_lsTips.size(); LsDrawTip(tip); nextTip += g_lsCfg.tipsTime; }
        const float p = LsProgress();
        const int lit = (int)(p * 255.0f * std::max(1, g_lsCfg.dotCount));
        if (lit != lastLit) { LsDrawDots(p); lastLit = lit; }
        if (g_lsShots && shotN < 2 && t >= (shotN == 0 ? 4.0f : 20.0f)) { LsSaveShot(shotN == 0 ? "shot_load0" : "shot_load1"); checkpointf("M482 loading screen: shot %d saved at %.1f s", shotN, t); ++shotN; }
        sceKernelDelayThread(50 * 1000);
    }
    return 0;
}

static bool LsReadTga32(const char* path, std::vector<uint8_t>& out, int& w, int& h)
{
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    uint8_t hd[18];
    bool ok = fread(hd, 1, 18, f) == 18 && hd[2] == 2 && hd[16] == 32;
    if (ok)
    {
        w = hd[12] | (hd[13] << 8); h = hd[14] | (hd[15] << 8);
        fseek(f, 18 + hd[0], SEEK_SET);
        std::vector<uint8_t> raw((size_t)w * h * 4);
        ok = w > 0 && h > 0 && fread(raw.data(), 1, raw.size(), f) == raw.size();
        if (ok)
        {
            out.resize(raw.size());
            const bool topDown = (hd[17] & 0x20) != 0;
            for (int y = 0; y < h; ++y)
            {
                const uint8_t* s = raw.data() + (size_t)(topDown ? y : h - 1 - y) * w * 4;
                uint8_t* d = out.data() + (size_t)y * w * 4;
                for (int x = 0; x < w; ++x) { d[x * 4] = s[x * 4 + 2]; d[x * 4 + 1] = s[x * 4 + 1]; d[x * 4 + 2] = s[x * 4]; d[x * 4 + 3] = s[x * 4 + 3]; }
            }
        }
    }
    fclose(f);
    return ok;
}

static std::map<std::string, std::string> LsStrings(const std::vector<std::string>& keys, const std::string& tipsPrefix, bool& fromCache)
{
    struct stat cst; const bool haveCore = stat(CORE_LVL_PATH.c_str(), &cst) == 0;
    char stamp[96]; snprintf(stamp, sizeof(stamp), "core2 %lld %lld", haveCore ? (long long)cst.st_size : 0LL, haveCore ? (long long)cst.st_mtime : 0LL);
    const std::string cachePath = "ux0:data/swbf2/cache/loadstrings.txt";
    auto esc = [](const std::string& t) { std::string o; for (char ch : t) { if (ch == '\\') o += "\\\\"; else if (ch == '\n') o += "\\n"; else if (ch == '\t') o += ' '; else o += ch; } return o; };
    auto unesc = [](const std::string& e) { std::string o; for (size_t i = 0; i < e.size(); ++i) { if (e[i] == '\\' && i + 1 < e.size()) { o += (e[i + 1] == 'n') ? '\n' : e[i + 1]; ++i; } else o += e[i]; } return o; };
    std::map<std::string, std::string> m;
    if (FILE* cf = fopen(cachePath.c_str(), "rb"))
    {
        std::vector<std::string> lines; std::string cur; int c;
        while ((c = fgetc(cf)) != EOF) { if (c == '\n') { lines.push_back(cur); cur.clear(); } else cur += (char)c; }
        fclose(cf);
        if (!lines.empty() && lines[0] == stamp)
            for (size_t i = 1; i < lines.size(); ++i) { const size_t tab = lines[i].find('\t'); if (tab != std::string::npos) m[lines[i].substr(0, tab)] = unesc(lines[i].substr(tab + 1)); }
    }
    const std::string tipsMark = "#tips " + tipsPrefix;
    bool complete = m.count(tipsMark) > 0;
    for (const std::string& k : keys) if (!m.count(k)) complete = false;
    fromCache = complete;
    if (complete) return m;
    if (Level* cl = Level::FromFile(String(CORE_LVL_PATH.c_str())))
    {
        if (const LibSWBF2::Wrappers::Localization* loc = cl->GetLocalization(String("english")))
        {
            auto wide = [&](const std::string& k, std::string& out) {
                uint16_t* ch = nullptr; uint32_t n = 0;
                if (!loc->GetLocalizedWideString(String(k.c_str()), ch, n) || ch == nullptr) return false;
                out.clear();
                for (uint32_t i = 0; i < n && ch[i]; ++i)
                {
                    const uint16_t cc = ch[i];
                    if (cc == 0xA0) out += ' ';
                    else if (cc == 0x2018 || cc == 0x2019) out += '\'';
                    else if (cc == 0x201C || cc == 0x201D) out += '"';
                    else if (cc == 0x2026) out += "...";
                    else if (cc == 0x2013 || cc == 0x2014) out += '-';
                    else if (cc < 128) out += (char)cc;
                }
                return !out.empty();
            };
            for (const std::string& k : keys) { std::string t; m[k] = wide(k, t) ? t : std::string(); }
            int n = 0;
            for (int i = 1; i <= 200; ++i)
            {
                std::string t;
                if (!wide(tipsPrefix + "." + std::to_string(i), t)) { if (i > 1) break; continue; }
                m[tipsPrefix + "." + std::to_string(i)] = t; ++n;
            }
            m[tipsMark] = std::to_string(n);
        }
        Level::Destroy(cl);
    }
    sceIoMkdir("ux0:data/swbf2/cache", 0777);
    if (FILE* cf = fopen(cachePath.c_str(), "wb"))
    {
        fprintf(cf, "%s\n", stamp);
        for (const auto& kv : m) fprintf(cf, "%s\t%s\n", kv.first.c_str(), esc(kv.second).c_str());
        fclose(cf);
    }
    return m;
}

static bool GcBattleWorldForMission(const std::string& mission, std::string& world)
{
    FILE* f = fopen(GC_BATTLE_PATH, "rb");
    if (f == nullptr) return false;
    std::string rec, planet;
    char line[512];
    while (fgets(line, sizeof(line), f))
    {
        char k[32] = {}, a[128] = {};
        if (sscanf(line, "%31s %127s", k, a) < 1) continue;
        if (strcmp(k, "mission") == 0 && a[0]) rec = a;
        else if (strcmp(k, "planet") == 0) planet = a;
    }
    fclose(f);
    if (rec.empty()) return false;
    std::string m = mission; for (char& c : m) c = (char)tolower((unsigned char)c);
    if (strcasecmp(rec.c_str(), m.c_str()) != 0) return false;
    world = planet;
    return true;
}

static void LoadScreenBegin(const std::string& mission, const std::string& mapCode, const std::string& modeCode)
{
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    g_lsMem = vglAlloc(LS_FB_BYTES + 0x40000, VGL_MEM_VRAM);
    if (g_lsMem == nullptr) { checkpoint("M483 loading screen: no VRAM for the framebuffer - none shown"); return; }
    g_lsT0 = t0;
    g_lsTimeKey = mission.empty() ? std::string("unknown") : mission;
    { const auto times = LsReadLoadTimes(); auto it = times.find(g_lsTimeKey); g_lsExpectSec = (it != times.end()) ? it->second : (mission == "shell" ? 8.0f : 60.0f); }
    glFinish();
    g_lsFb = (uint8_t*)(((uintptr_t)g_lsMem + 0x3ffff) & ~(uintptr_t)0x3ffff);
    g_lsT = LsTarget(); g_lsT.buf = g_lsFb;
    memset(g_lsFb, 0, LS_FB_BYTES);
    for (size_t i = 3; i < LS_FB_BYTES; i += 4) g_lsFb[i] = 255;
    const bool cfgOk = LoadScreenConfig(mission, mapCode, g_lsCfg);
    LsNoteStage("load.lvl config");
    g_lsEra = (mission.size() > 4 && (mission[4] == 'c' || mission[4] == 'g')) ? mission[4] : 0;
    { FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r"); if (af) { char b[256] = {0}; fread(b, 1, sizeof(b) - 1, af); fclose(af); g_lsShots = strstr(b, "loadshot") != nullptr;
        g_lsPickOldDbg = strstr(b, "loaderaold") != nullptr;
        g_lsEraOldDbg = strstr(b, "spaeraold") != nullptr;
        g_lsPickSeqDbg = strstr(b, "loadera") != nullptr && !g_lsPickOldDbg;
        if (strstr(b, "nodxt")) g_modelTexturesDxt = false;
        if (strstr(b, "noshare")) g_texShareByName = false;
        if (strstr(b, "dxtseq")) g_dxtUploadMode = 1; if (strstr(b, "dxt1lv")) g_dxtUploadMode = 2;
        g_lsEarlyOldDbg = strstr(b, "gcloadscrold") != nullptr;
        g_lsGcNameOldDbg = strstr(b, "loadnameold") != nullptr; } }
    if (!g_lsEarlyOldDbg) { LsPresent(); LsNoteStage("blank frame up"); }
    { FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r");
      if (af) { char b[256] = {0}; fread(b, 1, sizeof(b) - 1, af); fclose(af);
        if (strstr(b, "spawndist")) g_spawnDistDbg = true;
        if (strstr(b, "spawnlast")) g_spawnPathLastDbg = true; } }

    std::string bd = g_lsCfg.backdrop; for (char& c : bd) if (c == '\\') c = '/';
    const std::string bdPath = std::string(GAME_DATA_ROOT) + LowerStr(bd) + ".lvl";
    std::string picked = "-";
    const std::string bdKey = std::to_string((unsigned long long)LibSWBF2::FNV::Hash(String(bdPath.c_str())));
    const std::string bdIndex = "ux0:data/swbf2/cache/backdrop_" + bdKey + ".txt";
    SceIoStat bdSt; const long long bdSize = sceIoGetstat(bdPath.c_str(), &bdSt) >= 0 ? (long long)bdSt.st_size : -1;
    std::vector<std::string> bdNames;
    if (FILE* f = fopen(bdIndex.c_str(), "r"))
    {
        long long sz = -2; char line[256];
        if (fscanf(f, "%lld\n", &sz) == 1 && sz == bdSize) while (fgets(line, sizeof(line), f)) { std::string n = line; while (!n.empty() && (n.back() == '\n' || n.back() == '\r')) n.pop_back(); if (!n.empty()) bdNames.push_back(n); }
        fclose(f);
    }
    bool bdDone = false;
    const uint64_t bdSeed = sceKernelGetProcessTimeWide() / 7;
    if (!bdNames.empty())
    {
        const size_t pick = LsPickBackdrop(bdNames, (size_t)bdSeed, bd);
        const std::string raw = "ux0:data/swbf2/cache/backdrop_" + bdKey + "_" + std::to_string(pick) + ".raw";
        SceUID fd = sceIoOpen(raw.c_str(), SCE_O_RDONLY, 0);
        if (fd >= 0) { bdDone = sceIoRead(fd, g_lsFb, LS_FB_BYTES) == (int)LS_FB_BYTES; sceIoClose(fd); if (bdDone) picked = bdNames[pick] + " (cached)"; }
    }
    if (!bdDone)
    if (Level* bl = FileExists(bdPath.c_str()) ? Level::FromFile(String(bdPath.c_str())) : nullptr)
    {
        const List<Texture>& ts = bl->GetTextures();
        if (ts.Size() > 0)
        {
            std::vector<std::string> names;
            for (size_t i = 0; i < ts.Size(); ++i) names.push_back(ts[i].GetName().Buffer());
            const size_t pick = LsPickBackdrop(names, (size_t)bdSeed, bd);
            if (g_lsPickSeqDbg)
            {
                std::string seq = names[pick];
                for (int k = 0; k < (int)names.size() + 1; ++k) seq += " " + names[LsPickBackdrop(names, (size_t)(bdSeed + 7u * k), bd)];
                checkpointf("LOADERA pick: file \"%s\", %u picture(s), %u already used; draw sequence: %s",
                            bd.c_str(), (unsigned)names.size(), (unsigned)(g_lsUsedBackdrops.size() - 1), seq.c_str());
            }
            const uint8_t* px = nullptr; uint16_t w = 0, h = 0;
            picked = ts[pick].GetName().Buffer();
            static const uint8_t white[4] = { 255, 255, 255, 255 };
            if (ts[pick].GetImageData(ETextureFormat::R8_G8_B8_A8, 0, w, h, px) && px && w > 0 && h > 0)
            {
                LsBlitScaled(px, w, h, 0, 0, w, h, 0, 0, LS_W, LS_H, white, true);
                sceIoMkdir("ux0:data/swbf2/cache", 0777);
                if (FILE* f = fopen(bdIndex.c_str(), "w")) { fprintf(f, "%lld\n", bdSize); for (size_t i = 0; i < ts.Size(); ++i) fprintf(f, "%s\n", ts[i].GetName().Buffer()); fclose(f); }
                const std::string raw = "ux0:data/swbf2/cache/backdrop_" + bdKey + "_" + std::to_string(pick) + ".raw";
                SceUID fd = sceIoOpen(raw.c_str(), SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
                if (fd >= 0) { sceIoWrite(fd, g_lsFb, LS_FB_BYTES); sceIoClose(fd); }
            }
        }
        Level::Destroy(bl);
    }
    std::string boxFrom = "BF2_ModTools border_3_pieces";
    if (LsReadTga32("ux0:data/swbf2/BF2_ModTools/data/Common/interface/border_3_pieces.tga", g_lsBox, g_lsBoxW, g_lsBoxH)) g_lsBoxPiece = g_lsBoxW / 4;
    else { g_lsBox.clear(); boxFrom = g_lsCfg.boxTex; }
    logLoadTiming("M532 loadscreen backdrop");
    LsNoteStage("backdrop decoded");
    if (!g_lsEarlyOldDbg) { LsPresent(); LsNoteStage("backdrop up"); }
    if (Level* ll = Level::FromFile(String((std::string(GAME_DATA_ROOT) + "load/load.lvl").c_str())))
    {
        auto grab = [&](const std::string& name, std::vector<uint8_t>& out, int& ow, int& oh) {
            const Texture* t = ll->GetTexture(String(name.c_str()));
            const uint8_t* px = nullptr; uint16_t w = 0, h = 0;
            if (t && t->GetImageData(ETextureFormat::R8_G8_B8_A8, 0, w, h, px) && px) { out.assign(px, px + (size_t)w * h * 4); ow = w; oh = h; }
        };
        if (g_lsBox.empty()) { grab(g_lsCfg.boxTex, g_lsBox, g_lsBoxW, g_lsBoxH); g_lsBoxPiece = g_lsCfg.piece; }
        grab(g_lsCfg.dotTex, g_lsDot, g_lsDotW, g_lsDotH);
        Level::Destroy(ll);
    }
    std::vector<std::string> keys = { "common.loading" };
    std::vector<std::string> mapKeys;
    std::string gcWorld;
    const bool gcSpace = !g_lsGcNameOldDbg && mission.compare(0, 3, "spa") == 0 && GcBattleWorldForMission(mission, gcWorld);
    if (gcSpace) mapKeys.push_back("mapname.name.spa_" + (gcWorld.empty() ? std::string("spa") : gcWorld));
    for (size_t l = mapCode.size(); l >= 2; --l) mapKeys.push_back("mapname.name." + mapCode.substr(0, l));
    for (const std::string& k : mapKeys) keys.push_back(k);
    const std::string modeKey = modeCode.empty() ? std::string() : "modename.name." + modeCode;
    if (!modeKey.empty()) keys.push_back(modeKey);
    bool cached = false;
    const std::map<std::string, std::string> str = LsStrings(keys, g_lsCfg.tipsPrefix, cached);
    auto get = [&](const std::string& k) { auto it = str.find(k); return it != str.end() ? it->second : std::string(); };
    if (!get("common.loading").empty()) g_lsLoadingText = get("common.loading");
    g_lsMapName.clear();
    std::string mapKeyUsed;
    for (const std::string& k : mapKeys) if (!(g_lsMapName = get(k)).empty()) { mapKeyUsed = k; break; }
    if (gcSpace && !g_lsMapName.empty())
        checkpointf("M484 load screen name: \"%s\" from \"%s\" (T1d LoadDisplay::SetLoadState: a GC space battle names its WORLD \"%s\", not the space map \"%s\")",
                    g_lsMapName.c_str(), mapKeyUsed.c_str(), gcWorld.empty() ? "spa (deep space)" : gcWorld.c_str(), mapCode.c_str());
    g_lsModeName = modeKey.empty() ? std::string() : get(modeKey);
    g_lsTips.clear();
    for (int i = 1; i <= 200; ++i) { const std::string t = get(g_lsCfg.tipsPrefix + "." + std::to_string(i)); if (t.empty()) { if (i > 1) break; continue; } g_lsTips.push_back(t); }
    if (mission == "shell") g_lsTips.clear();
    logLoadTiming("M532 loadscreen load.lvl + strings");
    if (FT_Init_FreeType(&g_lsFt) == 0 && FT_New_Face(g_lsFt, "app0:ZeroesThree.ttf", 0, &g_lsFace) == 0)
    {
        FT_Set_Pixel_Sizes(g_lsFace, 0, LS_TEXT_BIG);
        static const uint8_t white[4] = { 255, 255, 255, 255 };
        const uint8_t grey[4] = { 200, 200, 200, 255 };
        if (!g_lsMapName.empty()) LsDrawText(g_lsMapName, 68, 61, white);
        if (!g_lsModeName.empty()) LsDrawText(g_lsModeName, 889 - LsTextWidth(g_lsModeName), 61, white);
        LsDrawText(g_lsLoadingText, 68, 506, grey);
    }
    else g_lsFace = nullptr;
    const int n = std::max(1, g_lsCfg.dotCount);
    g_lsDotRx = LS_DOT_CX0 - LS_DOT_D / 2 - 1; g_lsDotRy = LS_DOT_CY - LS_DOT_D / 2 - 1;
    g_lsDotRw = (int)((n - 1) * LS_DOT_PITCH + 0.5f) + LS_DOT_D + 2; g_lsDotRh = LS_DOT_D + 2;
    LsSaveRegion(g_lsTipBg, LS_TIP_X, LS_TIP_Y, LS_TIP_W, LS_TIP_H);
    LsSaveRegion(g_lsDotBg, g_lsDotRx, g_lsDotRy, g_lsDotRw, g_lsDotRh);
    const size_t firstTip = (size_t)(g_lsT0 / 1000) % std::max<size_t>(1, g_lsTips.size());
    LsDrawTip(firstTip);
    LsDrawDots(LsProgress());
    LsPresent();
    LsNoteStage("load screen up (sceDisplaySetFrameBuf)");
    g_lsRun = true;
    g_lsThread = sceKernelCreateThread("loadscreen", LoadScreenThread, 0x10000100 + 25, 0x10000, 0, SCE_KERNEL_CPU_MASK_USER_1, nullptr);
    if (g_lsThread >= 0) sceKernelStartThread(g_lsThread, 0, nullptr); else g_lsRun = false;
    if (!g_lsRun) checkpointf("M482 loading screen: animation thread NOT started (0x%08X)", (unsigned)g_lsThread);
    checkpointf("M484 loading screen: \"%s\" / \"%s\", %u tip(s) (%s), box %s %dx%d, expecting %.1f s (%s)", g_lsMapName.c_str(), g_lsModeName.c_str(),
                (unsigned)g_lsTips.size(), cached ? "cached" : "read from core.lvl", boxFrom.c_str(), g_lsBoxW, g_lsBoxH, g_lsExpectSec, g_lsTimeKey.c_str());
    checkpointf("M482 loading screen: config %s, backdrop \"%s\" -> %s, %u tip(s) \"%s.N\" every %.0f s, dot \"%s\" %dx%d x%d, %.2f s",
                cfgOk ? "read" : "MISSING (defaults)", g_lsCfg.backdrop.c_str(), picked.c_str(), (unsigned)g_lsTips.size(),
                g_lsCfg.tipsPrefix.c_str(), g_lsCfg.tipsTime, g_lsCfg.dotTex.c_str(), g_lsDotW, g_lsDotH, g_lsCfg.dotCount, (sceKernelGetProcessTimeWide() - t0) / 1e6f);
}
static void LoadScreenStop()
{
    if (g_lsThread >= 0) { g_lsRun = false; sceKernelWaitThreadEnd(g_lsThread, nullptr, nullptr); sceKernelDeleteThread(g_lsThread); g_lsThread = -1; }
    if (g_lsFb && g_lsT0)
    {
        LsDrawDots(1.0f);
        const float took = (sceKernelGetProcessTimeWide() - g_lsT0) / 1e6f;
        g_lsT0 = 0;
        auto times = LsReadLoadTimes(); times[g_lsTimeKey] = took;
        sceIoMkdir("ux0:data/swbf2/cache", 0777);
        if (FILE* f = fopen("ux0:data/swbf2/cache/loadtime.txt", "w")) { for (const auto& kv : times) fprintf(f, "%s %.1f\n", kv.first.c_str(), kv.second); fclose(f); }
        checkpointf("M483 loading screen: %s took %.1f s (expected %.1f)", g_lsTimeKey.c_str(), took, g_lsExpectSec);
    }
    if (g_lsFace) { FT_Done_Face(g_lsFace); g_lsFace = nullptr; }
    if (g_lsFt) { FT_Done_FreeType(g_lsFt); g_lsFt = nullptr; }
    std::vector<uint8_t>().swap(g_lsBox); std::vector<uint8_t>().swap(g_lsDot); std::vector<std::string>().swap(g_lsTips);
    std::vector<uint8_t>().swap(g_lsTipBg); std::vector<uint8_t>().swap(g_lsDotBg); std::vector<uint8_t>().swap(g_lsScratch);
}
static void LoadScreenFree()
{
    LoadScreenStop();
    if (g_lsMem) { sceDisplayWaitVblankStart(); sceDisplayWaitVblankStart(); vglFree(g_lsMem); g_lsMem = nullptr; g_lsFb = nullptr; checkpoint("M482 loading screen: framebuffer freed"); }
}

#ifndef SWBF2_HEADLESS
extern "C" {
#include "libavformat/avformat.h"
#include "libavcodec/avcodec.h"
}
struct MvsEntry { uint32_t nameHash = 0; std::string name; uint64_t offset = 0, length = 0; };
static std::vector<MvsEntry> ReadMvsDirectory(const std::string& path, const std::vector<std::string>& names)
{
    std::vector<MvsEntry> out;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return out;
    uint8_t hdr[0x800];
    const size_t n = fread(hdr, 1, sizeof(hdr), f);
    fclose(f);
    if (n < 0x40 || memcmp(hdr, "ucfb", 4) != 0) return out;
    uint32_t dirSize; memcpy(&dirSize, hdr + 0x1c, 4);
    if (0x20 + dirSize > n) return out;
    std::map<uint32_t, std::string> byHash;
    for (const std::string& s : names) byHash[LsFnv(s.c_str())] = s;
    const uint32_t H_NAME = 0x8d39bde6u, H_LENGTH = 0x83d03615u;
    MvsEntry cur; bool have = false;
    for (uint32_t o = 0x20; o + 8 <= 0x20 + dirSize; o += 8)
    {
        uint32_t k, v; memcpy(&k, hdr + o, 4); memcpy(&v, hdr + o + 4, 4);
        if (k == H_NAME) { if (have && cur.length) out.push_back(cur); cur = MvsEntry(); cur.nameHash = v; have = true;
                           auto it = byHash.find(v); if (it != byHash.end()) cur.name = it->second; }
        else if (k == H_LENGTH && have) cur.length = v;
    }
    if (have && cur.length) out.push_back(cur);
    uint64_t off = 0x800;
    for (MvsEntry& e : out) { e.offset = off; off = (off + e.length + 0x7ff) & ~(uint64_t)0x7ff; }
    return out;
}

struct ShellMovie
{
    std::string path;
    std::vector<MvsEntry> playlist;
    SceUID thread = -1; volatile bool run = false;
    int w = 0, h = 0;
    volatile int queued = 0;
    int head = 0, shown = -1;
    double fps = 29.97; uint64_t clockStart = 0; uint32_t clockFrame = 0; bool clockOn = false; uint32_t stalls = 0; bool inStall = false;
    GLuint prog = 0, tex[64][3] = {}, vbo = 0; GLint uY = -1, uU = -1, uV = -1;
    uint8_t* texMem[64][3] = {};
    bool texW = false; int texWv = 0, texHv = 0;
    uint32_t decoded = 0, uploaded = 0, draws = 0; uint64_t decodeUs = 0, uploadUs = 0;
    std::string nowPlaying;
};
static ShellMovie g_sm;

struct MvIo { FILE* f = nullptr; int64_t base = 0, len = 0, pos = 0; };
static int MvRead(void* op, uint8_t* buf, int size)
{
    MvIo* io = (MvIo*)op;
    const int64_t left = io->len - io->pos;
    if (left <= 0) return AVERROR_EOF;
    const int n = (int)std::min<int64_t>(size, left);
    fseek(io->f, (long)(io->base + io->pos), SEEK_SET);
    const size_t got = fread(buf, 1, (size_t)n, io->f);
    if (got == 0) return AVERROR_EOF;
    io->pos += (int64_t)got;
    return (int)got;
}
static int64_t MvSeek(void* op, int64_t offset, int whence)
{
    MvIo* io = (MvIo*)op;
    if (whence == AVSEEK_SIZE) return io->len;
    whence &= ~AVSEEK_FORCE;
    int64_t p = (whence == SEEK_SET) ? offset : (whence == SEEK_CUR) ? io->pos + offset : (whence == SEEK_END) ? io->len + offset : -1;
    if (p < 0 || p > io->len) return -1;
    io->pos = p; return p;
}
struct MvClip
{
    MvsEntry e; MvIo* io = nullptr; AVIOContext* avio = nullptr; AVFormatContext* fmt = nullptr; AVCodecContext* cc = nullptr;
    AVPacket* pkt = nullptr; AVFrame* fr = nullptr; int vs = -1; double fps = 29.97;
    bool open = false, eof = false;
    bool primed = false; uint32_t primeSkipped = 0;
};
static bool MvClipOpen(MvClip& c, const MvsEntry& e)
{
    c = MvClip(); c.e = e;
    c.io = new MvIo();
    c.io->f = fopen(g_sm.path.c_str(), "rb"); c.io->base = (int64_t)e.offset; c.io->len = (int64_t)e.length;
    if (!c.io->f) return false;
    const int IOBUF = 64 * 1024;
    c.avio = avio_alloc_context((uint8_t*)av_malloc(IOBUF), IOBUF, 0, c.io, MvRead, nullptr, MvSeek);
    c.fmt = avformat_alloc_context();
    c.fmt->pb = c.avio; c.fmt->flags |= AVFMT_FLAG_CUSTOM_IO;
    c.pkt = av_packet_alloc(); c.fr = av_frame_alloc();
    if (avformat_open_input(&c.fmt, nullptr, av_find_input_format("bink"), nullptr) != 0) { c.fmt = nullptr; return false; }
    for (unsigned i = 0; i < c.fmt->nb_streams; ++i) if (c.fmt->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO) { c.vs = (int)i; break; }
    const AVCodec* codec = (c.vs >= 0) ? avcodec_find_decoder(c.fmt->streams[c.vs]->codecpar->codec_id) : nullptr;
    if (!codec || !(c.cc = avcodec_alloc_context3(codec)) || avcodec_parameters_to_context(c.cc, c.fmt->streams[c.vs]->codecpar) < 0
        || avcodec_open2(c.cc, codec, nullptr) != 0) return false;
    const AVRational r = c.fmt->streams[c.vs]->avg_frame_rate.num ? c.fmt->streams[c.vs]->avg_frame_rate : c.fmt->streams[c.vs]->r_frame_rate;
    if (r.num && r.den) c.fps = av_q2d(r);
    c.open = true;
    return true;
}
static void MvClipClose(MvClip& c)
{
    if (c.fr) av_frame_free(&c.fr);
    if (c.pkt) av_packet_free(&c.pkt);
    if (c.cc) avcodec_free_context(&c.cc);
    if (c.fmt) avformat_close_input(&c.fmt);
    if (c.avio) { av_freep(&c.avio->buffer); avio_context_free(&c.avio); }
    if (c.io) { if (c.io->f) fclose(c.io->f); delete c.io; }
    c = MvClip();
}
static bool MvClipNext(MvClip& c)
{
    if (!c.open || c.eof) return false;
    while (true)
    {
        const uint64_t t0 = sceKernelGetProcessTimeWide();
        if (avcodec_receive_frame(c.cc, c.fr) == 0)
        {
            g_sm.decodeUs += sceKernelGetProcessTimeWide() - t0; ++g_sm.decoded;
            if (c.fr->width == g_sm.w && c.fr->height == g_sm.h) return true;
            continue;
        }
        if (av_read_frame(c.fmt, c.pkt) < 0) { c.eof = true; return false; }
        if (c.pkt->stream_index == c.vs) avcodec_send_packet(c.cc, c.pkt);
        av_packet_unref(c.pkt);
    }
}
static bool MvFrameDark(const AVFrame* f)
{
    uint32_t sum = 0, cnt = 0;
    for (int y = 0; y < f->height; y += 16) for (int x = 0; x < f->width; x += 16) { sum += f->data[0][(size_t)y * f->linesize[0] + x]; ++cnt; }
    return cnt && sum / cnt < 30;
}
static void MvClipPrimeStep(MvClip& c)
{
    if (!c.open || c.primed) return;
    if (!MvClipNext(c)) { c.primed = true; return; }
    if (!MvFrameDark(c.fr) || ++c.primeSkipped >= (uint32_t)(8.0 * c.fps)) c.primed = true;
}
static const int MV_SLOTS = 64;
static_assert(MV_SLOTS == sizeof(ShellMovie::tex) / sizeof(ShellMovie::tex[0]), "ShellMovie::tex holds MV_SLOTS sets");
static void MvPack(const AVFrame* f, int slot)
{
    const int W = f->width, H = f->height;
    uint8_t* dy = g_sm.texMem[slot][0]; uint8_t* du = g_sm.texMem[slot][1]; uint8_t* dv = g_sm.texMem[slot][2];
    if (!dy || !du || !dv) return;
    for (int y = 0; y < H; ++y) memcpy(dy + (size_t)y * W, f->data[0] + (size_t)y * f->linesize[0], (size_t)W);
    for (int y = 0; y < H / 2; ++y)
    {
        memcpy(du + (size_t)y * (W / 2), f->data[1] + (size_t)y * f->linesize[1], (size_t)(W / 2));
        memcpy(dv + (size_t)y * (W / 2), f->data[2] + (size_t)y * f->linesize[2], (size_t)(W / 2));
    }
}
static MvClip g_mvNext;
static volatile int g_mvNextState = 0;
static SceUID g_mvPrerollThread = -1;
static int ShellMoviePrerollThread(SceSize, void*)
{
    size_t next = 0;
    while (g_sm.run)
    {
        if (__atomic_load_n(&g_mvNextState, __ATOMIC_ACQUIRE) != 0) { sceKernelDelayThread(5000); continue; }
        g_mvNextState = 1;
        bool ok = false;
        for (size_t tries = 0; tries < g_sm.playlist.size() && g_sm.run && !ok; ++tries)
        {
            const MvsEntry& e = g_sm.playlist[next % g_sm.playlist.size()];
            ++next;
            if (next % g_sm.playlist.size() == 0)
                for (size_t k = g_sm.playlist.size() - 1; k > 0; --k) std::swap(g_sm.playlist[k], g_sm.playlist[(size_t)rand() % (k + 1)]);
            ok = MvClipOpen(g_mvNext, e);
            if (!ok) { checkpointf("M482 shell movie \"%s\" failed to open", e.name.c_str()); MvClipClose(g_mvNext); }
        }
        while (ok && g_sm.run && !g_mvNext.primed) MvClipPrimeStep(g_mvNext);
        __atomic_store_n(&g_mvNextState, ok ? 2 : 3, __ATOMIC_RELEASE);
    }
    return 0;
}
static bool MvTakeNext(MvClip& into, uint32_t& waitedMs)
{
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    int st;
    while (g_sm.run && (st = __atomic_load_n(&g_mvNextState, __ATOMIC_ACQUIRE)) < 2) sceKernelDelayThread(2000);
    waitedMs = (uint32_t)((sceKernelGetProcessTimeWide() - t0) / 1000);
    if (!g_sm.run || g_mvNextState != 2) return false;
    MvClipClose(into);
    std::swap(into, g_mvNext);
    __atomic_store_n(&g_mvNextState, 0, __ATOMIC_RELEASE);
    return into.open;
}
static int ShellMovieThread(SceSize, void*)
{
    if (g_sm.playlist.empty()) return 0;
    g_mvNextState = 0;
    g_mvPrerollThread = sceKernelCreateThread("shell_movie_preroll", ShellMoviePrerollThread, 0x10000100 + 6, 0x40000, 0, SCE_KERNEL_CPU_MASK_USER_1, nullptr);
    if (g_mvPrerollThread >= 0) sceKernelStartThread(g_mvPrerollThread, 0, nullptr);
    MvClip cur;
    uint32_t waited = 0, waitedTotal = 0;
    if (g_mvPrerollThread < 0 || !MvTakeNext(cur, waited)) { MvClipClose(cur); return 0; }
    bool curHasFrame = cur.open && !cur.eof;
    g_sm.nowPlaying = cur.e.name; g_sm.fps = cur.fps;
    int tail = 0;
    uint32_t darkRun = 0, skipped = 0;
    const uint32_t dipFrames = (uint32_t)(0.2 * cur.fps), maxDark = (uint32_t)(8.0 * cur.fps);
    while (g_sm.run)
    {
        const int q = __atomic_load_n(&g_sm.queued, __ATOMIC_ACQUIRE);
        if (q + 2 >= MV_SLOTS) { sceKernelDelayThread(4000); continue; }
        bool endClip = false, cutInDark = false;
        if (!curHasFrame)
        {
            if (cur.open && !cur.eof) curHasFrame = MvClipNext(cur);
            if (!curHasFrame) endClip = true;
        }
        if (!endClip)
        {
            const bool dark = MvFrameDark(cur.fr);
            darkRun = dark ? darkRun + 1 : 0;
            const bool nextReady = __atomic_load_n(&g_mvNextState, __ATOMIC_ACQUIRE) == 2;
            if (dark && darkRun > dipFrames && nextReady && (q <= 3 || darkRun > (uint32_t)(2.5 * cur.fps))) endClip = cutInDark = true;
            else if (dark && darkRun > dipFrames && darkRun < maxDark && (darkRun - dipFrames) % 4 != 0) { ++skipped; curHasFrame = false; continue; }
        }
        if (endClip)
        {
            if (!MvTakeNext(cur, waited)) break;
            waitedTotal += waited;
            curHasFrame = cur.open && !cur.eof;
            checkpointf("M484 shell movie: now \"%s\"%s (%u dark frame(s) dropped so far, %u stall(s), waited %u ms in all, queue %d)",
                        cur.e.name.c_str(), cutInDark ? " - cut in a long black hold" : "", skipped, g_sm.stalls, waitedTotal, q);
            g_sm.nowPlaying = cur.e.name;
            darkRun = 0;
            continue;
        }
        MvPack(cur.fr, tail);
        tail = (tail + 1) % MV_SLOTS;
        __atomic_add_fetch(&g_sm.queued, 1, __ATOMIC_RELEASE);
        curHasFrame = false;
    }
    MvClipClose(cur);
    if (g_mvPrerollThread >= 0) { sceKernelWaitThreadEnd(g_mvPrerollThread, nullptr, nullptr); sceKernelDeleteThread(g_mvPrerollThread); g_mvPrerollThread = -1; }
    MvClipClose(g_mvNext);
    return 0;
}
static const char* kMovieFragCg = R"(
uniform sampler2D Uy : TEXUNIT0;
uniform sampler2D Uu : TEXUNIT1;
uniform sampler2D Uv : TEXUNIT2;
float4 main(float2 vUV : TEXCOORD0) : COLOR
{
    float y = (tex2D(Uy, vUV).r - 0.0625f) * 1.1644f;
    float u = tex2D(Uu, vUV).r - 0.5f;
    float v = tex2D(Uv, vUV).r - 0.5f;
    return float4(saturate(y + 1.5960f * v), saturate(y - 0.3918f * u - 0.8130f * v), saturate(y + 2.0172f * u), 1.0f);
}
)";
static void ShellMovieInit()
{
    g_sm.path = std::string(GAME_DATA_ROOT) + "movies/ingame.mvs";
    static const char* const kMaps[] = { "cor", "dea", "fel", "geo", "hot", "kam", "kas", "mus", "myg", "nab", "pol", "sb1", "sb2", "sb3", "sb4", "tan", "uta", "yav" };
    std::vector<std::string> names;
    for (const char* m : kMaps) for (int k = 1; k <= 2; ++k) names.push_back(std::string(m) + "mon0" + std::to_string(k));
    const std::vector<MvsEntry> dir = ReadMvsDirectory(g_sm.path, names);
    for (const MvsEntry& e : dir) if (!e.name.empty()) g_sm.playlist.push_back(e);
    srand((unsigned)sceKernelGetProcessTimeWide());
    for (size_t k = g_sm.playlist.size(); k > 1; --k) std::swap(g_sm.playlist[k - 1], g_sm.playlist[(size_t)rand() % k]);
    if (g_sm.playlist.empty()) { checkpointf("M482 shell movie: no flyovers in %s (%u directory entries)", g_sm.path.c_str(), (unsigned)dir.size()); return; }
    if (FILE* f = fopen(g_sm.path.c_str(), "rb"))
    {
        uint8_t bh[32] = {}; fseek(f, (long)g_sm.playlist[0].offset, SEEK_SET); fread(bh, 1, sizeof(bh), f); fclose(f);
        uint32_t w = 0, h = 0; memcpy(&w, bh + 20, 4); memcpy(&h, bh + 24, 4);
        if (memcmp(bh, "BIK", 3) == 0 && w > 0 && w <= 1280 && h > 0 && h <= 720) { g_sm.w = (int)w; g_sm.h = (int)h; }
    }
    if (g_sm.w == 0) { checkpoint("M482 shell movie: first movie header unreadable"); return; }
    GLuint vsh = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fsh = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    if (!CompileSkinShader(vsh, kPostVertCg, "movie vertex") || !CompileSkinShader(fsh, kMovieFragCg, "movie fragment")) return;
    g_sm.prog = glCreateProgram();
    glAttachShader(g_sm.prog, vsh); glAttachShader(g_sm.prog, fsh);
    glBindAttribLocation(g_sm.prog, 0, "aPos"); glBindAttribLocation(g_sm.prog, 1, "aUV");
    glLinkProgram(g_sm.prog);
    GLint linked = 0; glGetProgramiv(g_sm.prog, GL_LINK_STATUS, &linked);
    if (!linked) { checkpoint("M482 shell movie: program failed to link"); g_sm.prog = 0; return; }
    g_sm.uY = glGetUniformLocation(g_sm.prog, "Uy"); g_sm.uU = glGetUniformLocation(g_sm.prog, "Uu"); g_sm.uV = glGetUniformLocation(g_sm.prog, "Uv");
    const int pw[3] = { g_sm.w, g_sm.w / 2, g_sm.w / 2 }, ph[3] = { g_sm.h, g_sm.h / 2, g_sm.h / 2 };
    if ((g_sm.w % 16) != 0 || (g_sm.h % 2) != 0) { checkpointf("M482 shell movie: %dx%d not 16-aligned - no direct texture writes", g_sm.w, g_sm.h); return; }
    for (int k = 0; k < MV_SLOTS * 3; ++k)
    {
        const int i = k % 3; GLuint& t = g_sm.tex[k / 3][i];
        glGenTextures(1, &t);
        glBindTexture(GL_TEXTURE_2D, t);
        std::vector<uint8_t> grey((size_t)pw[i] * ph[i], i == 0 ? 0 : 128);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, pw[i], ph[i], 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, grey.data());
        g_sm.texMem[k / 3][i] = (uint8_t*)vglGetTexDataPointer(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    const float cover = std::max((float)SCREEN_W / g_sm.w, (float)SCREEN_H / g_sm.h);
    const float vis = (float)SCREEN_H / (g_sm.h * cover), visU = (float)SCREEN_W / (g_sm.w * cover);
    const float v0 = 0.5f - vis * 0.5f, v1 = 0.5f + vis * 0.5f, u0 = 0.5f - visU * 0.5f, u1 = 0.5f + visU * 0.5f;
    const float quad[16] = { -1.0f, -1.0f, u0, v1,   1.0f, -1.0f, u1, v1,   -1.0f, 1.0f, u0, v0,   1.0f, 1.0f, u1, v0 };
    glGenBuffers(1, &g_sm.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, g_sm.vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    g_sm.run = true;
    g_sm.thread = sceKernelCreateThread("shell_movie", ShellMovieThread, 0x10000100 + 5, 0x40000, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr);
    if (g_sm.thread >= 0) sceKernelStartThread(g_sm.thread, 0, nullptr); else g_sm.run = false;
    checkpointf("M482 shell movie: %u flyover(s) from %s, %dx%d, first \"%s\" @0x%llx (%llu bytes)", (unsigned)g_sm.playlist.size(),
                g_sm.path.c_str(), g_sm.w, g_sm.h, g_sm.playlist[0].name.c_str(), (unsigned long long)g_sm.playlist[0].offset,
                (unsigned long long)g_sm.playlist[0].length);
}
static void ShellMovieDraw()
{
    if (g_sm.prog == 0) return;
    ++g_sm.draws;
    {
        const uint64_t now = sceKernelGetProcessTimeWide();
        const int q = __atomic_load_n(&g_sm.queued, __ATOMIC_ACQUIRE);
        const uint64_t due = g_sm.clockStart + (uint64_t)(g_sm.clockFrame * 1e6 / g_sm.fps);
        if (q > 0 && (g_sm.clockOn ? now >= due : q >= 16))
        {
            if (!g_sm.clockOn || now > due + 100000) { g_sm.clockStart = now; g_sm.clockFrame = 0; g_sm.clockOn = true; }
            g_sm.shown = g_sm.head; g_sm.head = (g_sm.head + 1) % MV_SLOTS; ++g_sm.clockFrame; ++g_sm.uploaded; g_sm.inStall = false;
            __atomic_sub_fetch(&g_sm.queued, 1, __ATOMIC_RELEASE);
        }
        else if (q == 0 && g_sm.clockOn && now > due + 20000 && !g_sm.inStall) { ++g_sm.stalls; g_sm.inStall = true; }
    }
    {
        static uint64_t s_last = 0; static uint32_t s_dec0 = 0, s_up0 = 0, s_dr0 = 0; static uint64_t s_us0 = 0, s_uu0 = 0;
        const uint64_t now = sceKernelGetProcessTimeWide();
        if (s_last == 0) s_last = now;
        if (now - s_last >= 5000000)
        {
            const float sec = (now - s_last) / 1e6f; const uint32_t dn = g_sm.decoded - s_dec0;
            const uint32_t un = g_sm.uploaded - s_up0;
            checkpointf("M482 shell movie \"%s\": decoded %.1f fps (%.1f ms each), shown %.1f fps, menu %.1f fps",
                        g_sm.nowPlaying.c_str(), dn / sec, dn ? (g_sm.decodeUs - s_us0) / 1000.0f / dn : 0.0f, un / sec,
                        (g_sm.draws - s_dr0) / sec);
            s_last = now; s_dec0 = g_sm.decoded; s_up0 = g_sm.uploaded; s_us0 = g_sm.decodeUs; s_dr0 = g_sm.draws; s_uu0 = g_sm.uploadUs;
        }
    }
    if (g_sm.shown < 0) return;
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
    glUseProgram(g_sm.prog);
    for (int i = 0; i < 3; ++i) { glActiveTexture(GL_TEXTURE0 + i); glBindTexture(GL_TEXTURE_2D, g_sm.tex[g_sm.shown][i]); }
    glUniform1i(g_sm.uY, 0); glUniform1i(g_sm.uU, 1); glUniform1i(g_sm.uV, 2);
    glBindBuffer(GL_ARRAY_BUFFER, g_sm.vbo);
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, (const void*)0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, (const void*)8);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableVertexAttribArray(0); glDisableVertexAttribArray(1);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    for (int i = 2; i >= 0; --i) { glActiveTexture(GL_TEXTURE0 + i); glBindTexture(GL_TEXTURE_2D, 0); }
    glUseProgram(0);
}
static void ShellMovieStop()
{
    if (g_sm.thread >= 0) { g_sm.run = false; sceKernelWaitThreadEnd(g_sm.thread, nullptr, nullptr); sceKernelDeleteThread(g_sm.thread); g_sm.thread = -1; }
}
#else
static void ShellMovieInit() {}
static void ShellMovieDraw() {}
static void ShellMovieStop() {}
#endif

