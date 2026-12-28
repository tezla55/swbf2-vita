
#include <string.h>
#include <ctype.h>
#include <math.h>

extern "C" void Stage4Log(const char* fmt, ...);

static int g_consoleSky = 0;
static char s_lvl[48];
static int s_capN[4];
static float s_capV[4][5];

extern "C" int R0ConsoleSkyOn(void) { return g_consoleSky; }
extern "C" void R0SetConsoleSky(int v) { g_consoleSky = v; }

extern "C" void R0NoteLvl(const char* name)
{
    if (!name) return;
    const char* b = name;
    for (const char* p = name; *p; ++p) if (*p == '\\' || *p == '/' || *p == ':') b = p + 1;
    size_t i = 0;
    for (; b[i] && b[i] != '.' && i + 1 < sizeof(s_lvl); ++i) s_lvl[i] = (char)tolower((unsigned char)b[i]);
    s_lvl[i] = 0;
}

extern "C" void R0SkyCapture(int k, int n, const float* v)
{
    if (k < 0 || k > 3) return;
    s_capN[k] = n;
    for (int i = 0; i < 5; ++i) s_capV[k][i] = i < n ? v[i] : 0.0f;
}

namespace {
struct ConsoleSky
{
    const char* map;
    int pcNearN; float pcNear[5]; int pcFarN; float pcFar[2];
    float near_[3]; float far_; int hasFog; float fog[2]; int hasCol; float col[3];
};

const ConsoleSky kSky[] = {

    { "end1", 4, { 40.0f, 120.0f, 50.0f, 150.0f }, 2, { 160.0f, 400.0f }, { 0.7f, 90.0f, 150.0f }, 0.0f, 1, { 90.0f, 350.0f }, 1, { 144.0f, 153.0f, 156.0f } },
    { "yav1", 4, { 60.0f, 150.0f, 90.0f, 200.0f }, 2, { 0.0f, 0.0f }, { 0.7f, 50.0f, 100.0f }, 0.0f, 1, { 90.0f, 350.0f }, 1, { 144.0f, 153.0f, 156.0f } },
    { "fel1", 4, { 40.0f, 65.0f, 55.0f, 85.0f }, 2, { 10.0f, 20.0f }, { 0.1f, 28.0f, 52.0f }, 0.0f, 1, { -10.0f, 62.0f }, 1, { 80.0f, 100.0f, 80.0f } },

    { "kas2", 4, { 30.0f, 160.0f, 40.0f, 200.0f }, 1, { 5000.0f, 0.0f }, { 0.5f, 85.0f, 100.0f }, 5000.0f, 1, { 0.0f, 0.0f }, 1, { 104.0f, 106.0f, 108.0f } },
};
bool Near(float a, float b) { return fabsf(a - b) < 0.01f; }
}

static char s_mapLvl[48];
extern "C" const char* R0LvlName(void) { return s_mapLvl; }
extern "C" int R0ConsoleSkyPick(float* out)
{
    memcpy(s_mapLvl, s_lvl, sizeof(s_mapLvl));
    Stage4Log("R0SKY lvl=%s PC near(%d)=%.2f %.2f %.2f %.2f %.2f far(%d)=%.2f %.2f fog(%d)=%.2f %.2f col(%d)=%.0f %.0f %.0f on=%d",
              s_lvl, s_capN[0], s_capV[0][0], s_capV[0][1], s_capV[0][2], s_capV[0][3], s_capV[0][4],
              s_capN[1], s_capV[1][0], s_capV[1][1], s_capN[2], s_capV[2][0], s_capV[2][1],
              s_capN[3], s_capV[3][0], s_capV[3][1], s_capV[3][2], g_consoleSky);
    int mask = 0;
    for (size_t e = 0; e < sizeof(kSky) / sizeof(kSky[0]); ++e)
    {
        const ConsoleSky& s = kSky[e];
        if (strcmp(s.map, s_lvl) != 0) continue;

        if (g_consoleSky < 0 || (!g_consoleSky && strcmp(s.map, "fel1") != 0)) continue;
        bool match = s.pcNearN > 0 && s.pcNearN == s_capN[0] && s.pcFarN == s_capN[1];
        for (int i = 0; match && i < s.pcNearN; ++i) match = Near(s.pcNear[i], s_capV[0][i]);
        for (int i = 0; match && i < s.pcFarN; ++i) match = Near(s.pcFar[i], s_capV[1][i]);
        if (!match) { Stage4Log("R0SKY %s: PC values are not stock fingerprint %u", s_lvl, (unsigned)e); continue; }
        out[0] = s.near_[0]; out[1] = s.near_[1]; out[2] = s.near_[2]; out[3] = s.far_;
        out[4] = s.fog[0]; out[5] = s.fog[1]; out[6] = s.col[0]; out[7] = s.col[1]; out[8] = s.col[2]; out[9] = 0;
        mask = 1 | 2 | (s.hasFog ? 4 : 0) | (s.hasCol ? 8 : 0);
        Stage4Log("R0SKY %s: console SkyInfo applied - near scene %.0f..%.0f, far %.0f, mask %d", s_lvl, s.near_[1], s.near_[2], s.far_, mask);
        break;
    }
    for (int k = 0; k < 4; ++k) s_capN[k] = 0;
    return mask;
}
